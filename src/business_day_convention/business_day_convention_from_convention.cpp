/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@date.co.uk
 * Website: https://www.date.co.uk
 */

#include "business_day_convention/business_day_convention_from_convention.h"

#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "date.h"

#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace datetime
{
namespace
{
// Calendar registered under an FpML business-centre code. When the code is not
// registered, fall back to Saturday/Sunday weekends, as Strata's
// StandardRollConventions does, so an IMM rule never fails for missing data.
ptr_const<calendar> business_centre(const std::string& code)
{
    if (calendar_registry::is_registered(code))
    {
        return calendar_registry::from_string(code);
    }
    return util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
}

// from + step for a roll frequency (D, W, M or Y), range-checked before the
// arithmetic so that neither the month index nor the day count can overflow.
date shift_by(const date& from, const tenor& step)
{
    const auto count = static_cast<std::int64_t>(step.n());
    date       target;
    if (step.is_month_based_interval())
    {
        const auto months = count * (step.unit() == tenor_unit_enum::YEAR ? 12 : 1);
        const auto month_index =
            static_cast<std::int64_t>(from.year()) * 12 + from.month() - 1 + months;
        if (month_index < -32767LL * 12 || month_index > 32767LL * 12 + 11)
        {
            throw std::invalid_argument("Roll advance exceeds the supported year range");
        }
        target = from.add_months(static_cast<int>(months));
    }
    else
    {
        if (step.unit() != tenor_unit_enum::DAY && step.unit() != tenor_unit_enum::WEEK)
        {
            throw std::invalid_argument("Roll advance step must use D, W, M or Y");
        }
        const auto days = count * (step.unit() == tenor_unit_enum::WEEK ? 7 : 1);
        if (days < (date(-32767, 1, 1) - from).count() ||
            days > (date(32767, 12, 31) - from).count())
        {
            throw std::invalid_argument("Roll advance exceeds the supported date range");
        }
        target = from + date::days{days};
    }
    if (!target.ymd().ok())
    {
        throw std::invalid_argument("Roll advance exceeds the supported date range");
    }
    return target;
}

bool moves(const date& from, const date& to, bool forward)
{
    return forward ? to > from : to < from;
}
}  // namespace

//-----------------------------------------------------------------------------
business_day_convention_from_convention::~business_day_convention_from_convention() = default;

//-----------------------------------------------------------------------------
business_day_convention_from_convention::business_day_convention_from_convention(
    business_day_convention_enum convention, const ptr_const<calendar>& holidays)
    : business_day_convention(holidays), convention_(convention)
{
    initialize();
}

//-----------------------------------------------------------------------------
date business_day_convention_from_convention::adjust(const date& d) const
{
    switch (convention_)
    {
    case business_day_convention_enum::UNADJUSTED:
        // No adjustment - return the date unchanged
        return d;

    case business_day_convention_enum::FOLLOWING:
        DATETIME_CHECK_DEBUG(holidays_ != nullptr,
            "Calendar required for FOLLOWING convention but was not provided");
        return holidays_->next_business_day(d);

    case business_day_convention_enum::MODIFIED_FOLLOWING:
    case business_day_convention_enum::FRN:
    {
        DATETIME_CHECK_DEBUG(holidays_ != nullptr,
            "Calendar required for MODIFIED_FOLLOWING/FRN convention but was not provided");

        auto adjusted = holidays_->next_business_day(d);

        // If adjustment moved to next month, use preceding instead to stay in same month
        if (!adjusted.same_month(d))
        {
            adjusted = holidays_->previous_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::MODIFIED_FOLLOWING_BI_MONTHLY:
    {
        auto       adjusted          = holidays_->next_business_day(d);
        const bool crosses_mid_month = d.day() <= 15 && adjusted.day() > 15;
        if (!adjusted.same_month(d) || crosses_mid_month)
        {
            adjusted = holidays_->previous_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::PRECEDING:
        DATETIME_CHECK_DEBUG(holidays_ != nullptr,
            "Calendar required for PRECEDING convention but was not provided");
        return holidays_->previous_business_day(d);

    case business_day_convention_enum::MODIFIED_PRECEDING:
    {
        DATETIME_CHECK_DEBUG(holidays_ != nullptr,
            "Calendar required for MODIFIED_PRECEDING convention but was not provided");

        auto adjusted = holidays_->previous_business_day(d);

        // If adjustment moved to previous month, use following instead to stay in same month
        if (!adjusted.same_month(d))
        {
            adjusted = holidays_->next_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::NEAREST_FOLLOWING:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr, "Calendar required for NEAREST convention but was not provided");
        // Strata Nearest chooses direction by weekday, even when the business
        // day in that direction is farther away. Business days stay unchanged.
        const auto weekday = d.weekday();
        return weekday == std::chrono::Sunday || weekday == std::chrono::Monday
                   ? holidays_->next_business_day(d)
                   : holidays_->previous_business_day(d);
    }

    case business_day_convention_enum::NEAREST_PRECEDING:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr, "Calendar required for NEAREST convention but was not provided");

        if (holidays_->is_business_day(d))
        {
            return d;
        }
        const date following = holidays_->next_business_day(d);
        const date preceding = holidays_->previous_business_day(d);
        const auto days_fwd  = (following - d).count();
        const auto days_bwd  = (d - preceding).count();
        return days_bwd <= days_fwd ? preceding : following;
    }

    case business_day_convention_enum::LAST_DAY:
        return d.end_of_month();

    case business_day_convention_enum::FIRST_DAY:
        return d.start_of_month();

    case business_day_convention_enum::LAST_BUSINESS_DAY:
    {
        DATETIME_CHECK_DEBUG(holidays_ != nullptr,
            "Calendar required for LAST_BUSINESS_DAY convention but was not provided");

        return holidays_->previous_business_day(d.end_of_month());
    }

    case business_day_convention_enum::FIRST_BUSINESS_DAY:
    {
        DATETIME_CHECK_DEBUG(holidays_ != nullptr,
            "Calendar required for FIRST_BUSINESS_DAY convention but was not provided");

        return holidays_->next_business_day(d.start_of_month());
    }

    case business_day_convention_enum::IMM:
        // Third Wednesday of the month.
        return d.nth_weekday(3, std::chrono::Wednesday);

    case business_day_convention_enum::IMMAUD:
        // One Sydney business day before the second Friday. A Sydney holiday on
        // the Thursday moves it earlier.
        return holidays_->add_business_days(d.nth_weekday(2, std::chrono::Friday), -1);

    case business_day_convention_enum::IMMCAD:
    {
        // Shift back two London business days from the third Wednesday, then
        // take preceding-or-same on the currency calendar. The shift excludes
        // the Wednesday itself even when it is a London holiday.
        const date wed3    = d.nth_weekday(3, std::chrono::Wednesday);
        const date shifted = imm_shift_calendar_->add_business_days(wed3, -2);
        return holidays_->previous_business_day(shifted);
    }

    case business_day_convention_enum::IMMNZD:
        // First Wednesday on or after the 9th (inclusive, as in Strata).
        return d.with_day(10).next_or_same(std::chrono::Wednesday);

    case business_day_convention_enum::IMM_CDS:
    {
        // CDS IMM dates are the 20th of March, June, September, December.
        // Return the first one on or after d, as in Strata StandardRollConventions.IMM_CDS.
        const int m         = d.month();
        int       imm_month = (m <= 3 ? 3 : m <= 6 ? 6 : m <= 9 ? 9 : 12);
        int       imm_year  = d.year();
        date      candidate(imm_year, imm_month, 20);
        if (candidate < d)
        {
            if (imm_month == 12)
            {
                imm_year += 1;
                imm_month = 3;
            }
            else
            {
                imm_month += 3;
            }
            candidate = date(imm_year, imm_month, 20);
        }
        return candidate;
    }

    case business_day_convention_enum::SFE:
        // Second Friday of the month, as Strata StandardRollConventions.SFE.
        return d.nth_weekday(2, std::chrono::Friday);

    case business_day_convention_enum::TBILL:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr, "Calendar required for TBILL convention but was not provided");
        // Monday of the ISO week; Tuesday when that Monday is a USNY holiday.
        const date monday = d - date::days{d.weekday().iso_encoding() - 1};
        return holidays_->is_business_day(monday) ? monday : monday + 1;
    }

    default:
        DATETIME_CHECK(
            false, "Unsupported business day convention: ", static_cast<int>(convention_));
    }
}

//-----------------------------------------------------------------------------
date business_day_convention_from_convention::roll(const date& d, const tenor& t) const
{
    // adjust() alone cannot express FRN: the month-end rule depends on whether
    // the start, not the target, is the last business day of its month.
    if (convention_ == business_day_convention_enum::FRN && t.n() != 0 &&
        t.is_month_based_interval())
    {
        return advance(d, t);
    }
    return business_day_convention::roll(d, t);
}

//-----------------------------------------------------------------------------
date business_day_convention_from_convention::next(const date& d, const tenor& frequency) const
{
    if (frequency.n() <= 0)
    {
        throw std::invalid_argument("Roll next requires a positive frequency");
    }
    return roll_sequence(d, frequency);
}

//-----------------------------------------------------------------------------
date business_day_convention_from_convention::previous(const date& d, const tenor& frequency) const
{
    if (frequency.n() <= 0)
    {
        throw std::invalid_argument("Roll previous requires a positive frequency");
    }
    return roll_sequence(d, tenor(-frequency.n(), frequency.unit()));
}

//-----------------------------------------------------------------------------
date business_day_convention_from_convention::advance(const date& d, const tenor& step) const
{
    if (step.n() == 0 || step.n() == std::numeric_limits<int>::min())
    {
        throw std::invalid_argument("Roll advance requires a nonzero, negatable step");
    }
    return step.n() > 0 ? next(d, step) : previous(d, tenor(-step.n(), step.unit()));
}

//-----------------------------------------------------------------------------
date business_day_convention_from_convention::roll_sequence(
    const date& d, const tenor& signed_step) const
{
    if (!d.ymd().ok())
    {
        throw std::invalid_argument("Roll sequence requires a valid date");
    }
    const bool forward = signed_step.n() > 0;
    const date target  = shift_by(d, signed_step);

    // ISDA 2000 §4.11(iii): once a period date is the last business day of its
    // month, every later one is the last business day of its month. Only month
    // and year steps change month deterministically, so only they apply it.
    if (convention_ == business_day_convention_enum::FRN && signed_step.is_month_based_interval() &&
        d == holidays_->previous_business_day(d.end_of_month()))
    {
        // target is in another month (|step| >= 1M), so this always moves.
        return holidays_->previous_business_day(target.end_of_month());
    }

    date result = adjust(target);
    if (!moves(d, result, forward))
    {
        // Strata RollConvention::next/previous fallback for month-pinned rules.
        result = adjust(shift_by(d, tenor(forward ? 1 : -1, tenor_unit_enum::MONTH)));
        if (!moves(d, result, forward))
        {
            throw std::invalid_argument(std::string("Roll ") + (forward ? "next" : "previous") +
                                        " cannot move for business day convention " +
                                        std::to_string(static_cast<int>(convention_)));
        }
    }
    return result;
}

//-----------------------------------------------------------------------------
void business_day_convention_from_convention::validate() const
{
    DATETIME_CHECK(static_cast<int>(convention_) >= 0,
        "Invalid business day convention enum value: ",
        static_cast<int>(convention_));

    // Reject at construction, in every build type, rather than failing (or, in
    // Release, dereferencing null) on the first adjust(). Strata likewise
    // requires a calendar for every adjusting convention; "no holidays" must be
    // passed explicitly as a calendar.
    DATETIME_CHECK(!requires_calendar(convention_) || holidays_ != nullptr,
        "A calendar is required for business day convention ",
        static_cast<int>(convention_));
}

//-----------------------------------------------------------------------------
bool business_day_convention_from_convention::requires_calendar(
    business_day_convention_enum convention) noexcept
{
    switch (convention)
    {
    case business_day_convention_enum::FOLLOWING:
    case business_day_convention_enum::MODIFIED_FOLLOWING:
    case business_day_convention_enum::MODIFIED_FOLLOWING_BI_MONTHLY:
    case business_day_convention_enum::PRECEDING:
    case business_day_convention_enum::MODIFIED_PRECEDING:
    case business_day_convention_enum::NEAREST_FOLLOWING:
    case business_day_convention_enum::NEAREST_PRECEDING:
    case business_day_convention_enum::LAST_BUSINESS_DAY:
    case business_day_convention_enum::FIRST_BUSINESS_DAY:
    case business_day_convention_enum::FRN:
    case business_day_convention_enum::TBILL:
        return true;
    default:
        return false;
    }
}

//-----------------------------------------------------------------------------
void business_day_convention_from_convention::initialize()
{
    validate();

    switch (convention_)
    {
    case business_day_convention_enum::IMMAUD:
        if (!holidays_)
        {
            holidays_ = business_centre("AUSY");
        }
        break;

    case business_day_convention_enum::IMMCAD:
        imm_shift_calendar_ = business_centre("GBLO");
        if (!holidays_)
        {
            holidays_ = util::make_ptr_const<calendar_sequence>(
                std::vector<ptr_const<calendar>>{business_centre("CATO"), business_centre("CAMO")});
        }
        break;

    default:
        break;
    }
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_from_convention);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_from_convention);

}  // namespace datetime
