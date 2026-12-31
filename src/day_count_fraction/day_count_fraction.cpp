// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "day_count_fraction/day_count_fraction.h"
#include "common/datetime_macros.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <vector>

// for DATETIME_SERIAL...
#include "calendar/calendar.h"  // for calendar
#include "calendar/calendar_bounded.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "common/hash.h"
#include "date.h"  // for date
#include "src/calendar/calendar_equality.h"
#include "src/date_range.h"

namespace datetime
{
namespace
{
enum class dcc_30_360_type_enum : int
{
    US            = 0,  // 30/360 ISDA (Bond Basis): no February rule
    EUROPEAN      = 1,
    EUROPEAN_PLUS = 2,
    US_EOM        = 3,  // 30U/360: February rule, then the 30/360 ISDA rules
    EUROPEAN_ISDA = 4   // 30E/360 ISDA §4.16(h): like EUROPEAN + last-of-Feb on both endpoints
};

// ymd().ok() alone is true for the invalid sentinel. The calendar conversion costs more than
// the fraction itself, so release builds reject the sentinel only.
bool is_valid(const date& value) noexcept
{
    if constexpr (detail::debug_range_checks)
    {
        return !value.invalid() && value.ymd().ok();
    }
    return !value.invalid();
}

// Day-count rules are defined on calendar days. A time of day must not flip a sign,
// a leap-day test, or an ICMA coverage check.
bool same_calendar_day(const date& lhs, const date& rhs) noexcept
{
    return lhs.to_sys_days() == rhs.to_sys_days();
}

bool before_calendar_day(const date& lhs, const date& rhs) noexcept
{
    return lhs.to_sys_days() < rhs.to_sys_days();
}

DATETIME_NODISCARD double days_between_dates_30_360(
    const date& start_date, const date& end_date, dcc_30_360_type_enum meth) noexcept
{
    // Match relativeYearFraction: apply the convention in chronological order,
    // then negate. The asymmetric endpoint rules must not be applied backwards.
    if (before_calendar_day(end_date, start_date))
    {
        return -days_between_dates_30_360(end_date, start_date, meth);
    }

    const int y1 = start_date.year();
    const int y2 = end_date.year();
    const int m1 = start_date.month();
    int       m2 = end_date.month();

    // Adjust days to account for 30/360 rule
    int d1 = start_date.day();
    int d2 = end_date.day();

    if (meth == dcc_30_360_type_enum::US_EOM)
    {
        // Strata THIRTY_U_360 (two-arg yearFraction uses EOM = true), applied
        // before the ISDA rules: if d1 is the last day of February, d1 = 30, and
        // if d2 is also the last day of February, d2 = 30.
        if (start_date.month() == 2 && start_date.is_end_of_month())
        {
            if (end_date.month() == 2 && end_date.is_end_of_month())
            {
                d2 = 30;
            }
            d1 = 30;
        }
    }

    if (meth == dcc_30_360_type_enum::EUROPEAN_ISDA)
    {
        // ISDA 2006 §4.16(h): last day of February is treated as 30 for both endpoints,
        // regardless of whether the other endpoint is also last-of-February. The exception
        // for the termination date needs the day_count_context overload of fraction().
        if (start_date.month() == 2 && start_date.is_end_of_month())
        {
            d1 = 30;
        }
        if (end_date.month() == 2 && end_date.is_end_of_month())
        {
            d2 = 30;
        }
    }

    if (d1 == 31)
    {
        d1 = 30;
    }

    switch (meth)
    {
    case dcc_30_360_type_enum::EUROPEAN_PLUS:
        // 30E+/360 (not an ISDA fraction): d2=31 rolls to 1st of next month.
        if (d2 == 31)
        {
            d2 = 1;
            m2 += 1;
        }
        break;
    case dcc_30_360_type_enum::EUROPEAN:
    case dcc_30_360_type_enum::EUROPEAN_ISDA:
        if (d2 == 31)
        {
            d2 = 30;
        }
        break;
    case dcc_30_360_type_enum::US:
    case dcc_30_360_type_enum::US_EOM:
        // US 30/360: only set d2=30 when d1 was already set to 30 (i.e. d1 was 31).
        if (d1 == 30 && d2 == 31)
        {
            d2 = 30;
        }
        break;
    default:
        break;
    }

    auto nDays = (double)(y2 - y1) * 360.0 + (double)(m2 - m1) * 30.0 + (double)d2 - (double)d1;

    // Add day fractions
    // nDays += end_date.day_fraction() - start_date.day_fraction();

    return nDays;
}
// ACT/ACT AFB (Association Française des Banques, Strata ACT_ACT_AFB).
// Whole years are anchored to the original end date, preserving Feb-29 across
// intervening non-leap years. The remaining stub includes start and excludes end.
DATETIME_NODISCARD double year_fraction_afb(const date& start, const date& end)
{
    if (same_calendar_day(start, end))
    {
        return 0.0;
    }
    if (before_calendar_day(end, start))
    {
        return -year_fraction_afb(end, start);
    }

    int  years    = end.year() - start.year();
    date stub_end = end.add_years(-years);
    if (before_calendar_day(stub_end, start))
    {
        --years;
        stub_end = end.add_years(-years);
    }

    // leap_days_between counts (start, end]; move the endpoint inclusion to
    // [start, stub_end) without stepping outside the date's supported range.
    const bool start_is_leap_day = start.month() == 2 && start.day() == 29;
    const bool end_is_leap_day   = stub_end.month() == 2 && stub_end.day() == 29;
    const int  leap_days         = date::leap_days_between(start, stub_end) +
                          static_cast<int>(start_is_leap_day) - static_cast<int>(end_is_leap_day);
    const double actual = static_cast<double>((stub_end - start).count());
    return static_cast<double>(years) + actual / (leap_days > 0 ? 366.0 : 365.0);
}

// Act/Act Year (Strata ACT_ACT_YEAR, used by NOK-NOWA). Every anniversary is
// derived from the original start, restoring February 29 in leap target years.
DATETIME_NODISCARD double year_fraction_act_act_year(const date& start, const date& end)
{
    if (same_calendar_day(start, end))
    {
        return 0.0;
    }
    if (before_calendar_day(end, start))
    {
        return -year_fraction_act_act_year(end, start);
    }

    // Strata starts at zero. Earlier steps have their next anniversary in a
    // year before end's, so skip them (leaving at most two loop iterations).
    int  years       = std::max(0, end.year() - start.year() - 1);
    date anniversary = start.add_years(years);
    while (before_calendar_day(anniversary.add_years(1), end))
    {
        anniversary = start.add_years(++years);
    }
    const double actual  = static_cast<double>((end - anniversary).count());
    const double in_year = static_cast<double>((anniversary.add_years(1) - anniversary).count());
    return static_cast<double>(years) + actual / in_year;
}

}  // namespace

//-----------------------------------------------------------------------------
day_count_fraction::day_count_fraction(
    day_count_fraction_enum type, ptr_const<calendar> holiday_list)
    : type_(type), calendar_(std::move(holiday_list))
{
    initialize();
};

//-----------------------------------------------------------------------------
day_count_fraction day_count_fraction::from_string(std::string_view str)
{
    const auto comma = str.find(',');
    const auto type  = datetime::from_string(str.substr(0, comma));
    if (comma == std::string_view::npos)
    {
        return day_count_fraction(type);
    }
    DATETIME_CHECK_VALUE(
        type == day_count_fraction_enum::BUS_252, "Only BUS/252 takes a calendar, got '{}'", str);
    return day_count_fraction(
        type, calendar_registry::from_string(std::string(str.substr(comma + 1))));
}

//-----------------------------------------------------------------------------
void day_count_fraction::validate() const
{
    if (type_ == day_count_fraction_enum::BUS_252)
    {
        DATETIME_CHECK_VALUE(
            calendar_ != nullptr, "A calendar must be provided for the BUS/252 day count fraction");
    }
}

//-----------------------------------------------------------------------------
void day_count_fraction::initialize()
{
    validate();
    // Only BUS/252 reads a calendar. Keeping another would change equality, the
    // hash and the text, which from_string() would then reject.
    if (type_ != day_count_fraction_enum::BUS_252)
    {
        calendar_.reset();
    }

    switch (type_)
    {
    case day_count_fraction_enum::B_30_360:
    case day_count_fraction_enum::B_30E_360:
    case day_count_fraction_enum::B_30E_360_ISDA:
    case day_count_fraction_enum::FIXED_360:
    case day_count_fraction_enum::B_30_360_1:
    case day_count_fraction_enum::ISMA:
    case day_count_fraction_enum::B_30G_360:
    case day_count_fraction_enum::B_30U_360:
    case day_count_fraction_enum::B_30U_360_NOEOM:
    case day_count_fraction_enum::ACT_360:
    case day_count_fraction_enum::ACT_1230D:
    case day_count_fraction_enum::NL_360:
        denominator_ = 360.0;
        break;
    case day_count_fraction_enum::ACT_ACT:
    case day_count_fraction_enum::ACT_ACT_AFB:
    case day_count_fraction_enum::ACT_ACT_YEAR:
    case day_count_fraction_enum::ACT_ACT_ICMA:
    case day_count_fraction_enum::ACT_29:
        denominator_ = 1.;
        break;
    case day_count_fraction_enum::ACT_365:
    case day_count_fraction_enum::ACT_365_A:
    case day_count_fraction_enum::ACT_365L:
    case day_count_fraction_enum::NL_365:
        denominator_ = 365.0;
        break;

    case day_count_fraction_enum::ACT_364:
        denominator_ = 364.0;
        break;
    case day_count_fraction_enum::ACT_3656:
        denominator_ = 365.6;
        break;
    case day_count_fraction_enum::ACT_365_25:
        denominator_ = 365.25;
        break;

    case day_count_fraction_enum::BUS_252:
        denominator_ = 252.0;
        break;
    case day_count_fraction_enum::B_1_1:
        denominator_ = 1.0;
        break;

    case day_count_fraction_enum::B_1_2:
        denominator_ = 2.0;
        break;
    case day_count_fraction_enum::B_1_4:
        denominator_ = 4.0;
        break;
    default:
        DATETIME_THROW_VALUE(
            "day_count_fraction: unsupported convention {}", static_cast<int>(type_));
    }
}

// Signed day count between two dates as a double.
inline double days_between(const date& from, const date& to)
{
    return static_cast<double>((to - from).count());
}

double day_count_fraction::days_between_dates(const date& start_date, const date& end_date) const
{
    switch (type_)
    {
    case day_count_fraction_enum::B_30_360:
    case day_count_fraction_enum::B_30_360_1:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type_enum::US);

    case day_count_fraction_enum::B_30U_360:
        // 30U/360 EOM: Bond Basis plus February end-of-month rule.
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type_enum::US_EOM);

    case day_count_fraction_enum::B_30U_360_NOEOM:
        // 30U/360 (no EOM): identical to Bond Basis — no February adjustment.
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type_enum::US);

    case day_count_fraction_enum::B_30E_360:
    case day_count_fraction_enum::ISMA:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type_enum::EUROPEAN);

    case day_count_fraction_enum::B_30E_360_ISDA:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type_enum::EUROPEAN_ISDA);

    case day_count_fraction_enum::B_30G_360:
        // 30E+/360: d2=31 becomes d2=1, m2 advances. February is unchanged.
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type_enum::EUROPEAN_PLUS);

    case day_count_fraction_enum::ACT_ACT_AFB:
        return year_fraction_afb(start_date, end_date);

    case day_count_fraction_enum::ACT_ACT_YEAR:
        return year_fraction_act_act_year(start_date, end_date);

    case day_count_fraction_enum::ACT_ACT:
    {
        // Act/Act ISDA: split at 1 January, each part over its own year length.
        // Not Act/Act ICMA, which needs the coupon schedule fraction() cannot take.
        // Handle reversed dates: compute forward then negate, consistent with ACT/365 sign.
        if (before_calendar_day(end_date, start_date))
        {
            return -days_between_dates(end_date, start_date);
        }

        const int y1 = start_date.year();
        const int y2 = end_date.year();

        if (y1 == y2)
        {
            return days_between(start_date, end_date) / start_date.days_in_year();
        }

        // Stub to the next 1 Jan, whole years in between, stub from the last 1 Jan.
        return days_between(start_date, date(y1 + 1, 1, 1)) / start_date.days_in_year() +
               static_cast<double>(y2 - y1 - 1) +
               days_between(date(y2, 1, 1), end_date) / end_date.days_in_year();
    }
    case day_count_fraction_enum::ACT_29:
    {
        // Antisymmetric, like ACT_ACT: the reversed period uses the same base.
        if (before_calendar_day(end_date, start_date))
        {
            return -days_between_dates(end_date, start_date);
        }

        const double days = days_between(start_date, end_date);

        // Leap year to test: the start year if leap, else the end year if leap.
        int year = 0;
        if (date::is_leap_year(start_date.year()))
        {
            year = start_date.year();
        }
        else if (date::is_leap_year(end_date.year()))
        {
            year = end_date.year();
        }

        double base = 365.0;
        if (year != 0)
        {
            const date feb29(year, 2, 29);

            if (!before_calendar_day(feb29, start_date) && !before_calendar_day(end_date, feb29))
            {
                base = 366.0;
            }
        }
        return days / base;
    }
    case day_count_fraction_enum::ACT_360:
    case day_count_fraction_enum::ACT_365:
    case day_count_fraction_enum::ACT_3656:
    case day_count_fraction_enum::ACT_365_25:
    case day_count_fraction_enum::ACT_364:
    case day_count_fraction_enum::ACT_1230D:
    case day_count_fraction_enum::FIXED_360:
        return days_between(start_date, end_date);

    case day_count_fraction_enum::NL_365:
    case day_count_fraction_enum::NL_360:
    {
        // NL/365 and NL/360: actual days excluding any Feb-29 in (start, end].
        // The denominator (365 or 360) is handled by fraction() dividing by denominator_.
        // leap_days_between is signed, so reversed periods negate the exclusion.
        return days_between(start_date, end_date) -
               static_cast<double>(date::leap_days_between(start_date, end_date));
    }

    case day_count_fraction_enum::ACT_365_A:
    {
        // ACT/365A: denominator 366 if any Feb-29 falls in (start, end], else 365.
        const double actual = days_between(start_date, end_date);
        const date&  lo     = std::min(start_date, end_date);
        const date&  hi     = std::max(start_date, end_date);
        const double denom  = date::leap_days_between(lo, hi) > 0 ? 366.0 : 365.0;
        return actual * (365.0 / denom);
    }

    case day_count_fraction_enum::ACT_365L:
    {
        // ACT/365L (FpML §4.16(i)): denominator 366 if end-date's year is a leap year,
        // else 365.  Pre-divided trick keeps fraction() generic (denominator_=365).
        const double actual = days_between(start_date, end_date);
        const date&  end    = actual >= 0.0 ? end_date : start_date;
        const double denom  = date::is_leap_year(end.year()) ? 366.0 : 365.0;
        return actual * (365.0 / denom);
    }

    case day_count_fraction_enum::BUS_252:
        return (double)(calendar_->number_of_business_days(start_date, end_date));

    case day_count_fraction_enum::B_1_1:
    case day_count_fraction_enum::B_1_2:
    case day_count_fraction_enum::B_1_4:
        // Same rule as 1/1: a fixed ratio, negated for a reversed period.
        return before_calendar_day(end_date, start_date) ? -1.0 : 1.0;

    default:
        DATETIME_THROW("day_count_fraction: unsupported convention {}", static_cast<int>(type_));
    }
}

double day_count_fraction::fraction(const date& start_date, const date& end_date) const
{
    DATETIME_CHECK_VALUE(type_ != day_count_fraction_enum::ACT_ACT_ICMA,
        "ACT/ACT ICMA requires coupon schedule context");
    DATETIME_CHECK_VALUE(
        is_valid(start_date) && is_valid(end_date), "Day-count fractions require valid dates");
    // The daily weights of an overnight coupon take this path thousands of times per swap.
    if (type_ == day_count_fraction_enum::ACT_360 || type_ == day_count_fraction_enum::ACT_365)
    {
        return days_between(start_date, end_date) / denominator_;
    }
    const auto days = days_between_dates(start_date, end_date);

    if (type_ == day_count_fraction_enum::ACT_29 || type_ == day_count_fraction_enum::ACT_ACT ||
        type_ == day_count_fraction_enum::ACT_ACT_AFB ||
        type_ == day_count_fraction_enum::ACT_ACT_YEAR)
    {
        return days;
    }

    return days / denominator_;
}

double day_count_fraction::fraction(
    const date& start, const date& end, const day_count_context& context) const
{
    if (before_calendar_day(end, start))
    {
        return -fraction(end, start, context);
    }
    DATETIME_CHECK_VALUE(
        is_valid(start) && is_valid(end), "Day-count context requires valid accrual dates");
    DATETIME_CHECK_VALUE(std::isfinite(context.coupons_per_year_) &&
                             context.coupons_per_year_ >= 0.0 &&
                             (!context.maturity_date_ || is_valid(*context.maturity_date_)) &&
                             (!context.coupon_end_date_ || is_valid(*context.coupon_end_date_)),
        "Day-count context contains invalid coupon terms");
    if (same_calendar_day(start, end))
    {
        switch (type_)
        {
        case day_count_fraction_enum::B_1_1:
        case day_count_fraction_enum::B_1_2:
        case day_count_fraction_enum::B_1_4:
        case day_count_fraction_enum::B_30G_360:
            // Fixed-ratio conventions return their ratio; 30E+/360 keeps its
            // day-31 roll (1/360), as the no-context overload and Strata do.
            return fraction(start, end);
        default:
            return 0.0;
        }
    }
    if (type_ == day_count_fraction_enum::ACT_ACT_ICMA)
    {
        DATETIME_CHECK_VALUE(std::isfinite(context.coupons_per_year_) &&
                                 context.coupons_per_year_ > 0.0 &&
                                 !context.reference_periods_.empty(),
            "ICMA requires a positive coupon frequency and nominal periods");
        double              result  = 0.0;
        auto                covered = start;
        std::optional<date> previous_end;
        for (const auto& [reference_start, reference_end] : context.reference_periods_)
        {
            DATETIME_CHECK_VALUE(
                is_valid(reference_start) && is_valid(reference_end) &&
                    before_calendar_day(reference_start, reference_end) &&
                    (!previous_end || same_calendar_day(reference_start, *previous_end)),
                "ICMA nominal periods must be ordered and contiguous");
            previous_end    = reference_end;
            const auto left = before_calendar_day(start, reference_start) ? reference_start : start;
            const auto right = before_calendar_day(end, reference_end) ? end : reference_end;
            if (before_calendar_day(left, right))
            {
                DATETIME_CHECK_VALUE(same_calendar_day(left, covered),
                    "ICMA nominal periods do not cover the accrual");
                result += static_cast<double>((right - left).count()) /
                          (static_cast<double>((reference_end - reference_start).count()) *
                              context.coupons_per_year_);
                covered = right;
            }
        }
        DATETIME_CHECK_VALUE(
            same_calendar_day(covered, end), "ICMA nominal periods do not cover the accrual");
        return result;
    }
    if (type_ == day_count_fraction_enum::ACT_365L && context.coupons_per_year_ > 0.0)
    {
        const auto coupon_end = context.coupon_end_date_.value_or(end);
        bool       leap       = date::is_leap_year(coupon_end.year());
        if (context.coupons_per_year_ == 1.0)
        {
            leap = date::leap_days_between(start, coupon_end) > 0;
        }
        return static_cast<double>((end - start).count()) / (leap ? 366.0 : 365.0);
    }
    if (type_ == day_count_fraction_enum::B_30E_360_ISDA && context.maturity_date_)
    {
        const auto first = start.is_end_of_month() ? 30 : start.day();
        const auto last =
            end.is_end_of_month() &&
                    !(end.month() == 2 && same_calendar_day(end, *context.maturity_date_))
                ? 30
                : end.day();
        return (360.0 * (end.year() - start.year()) + 30.0 * (end.month() - start.month()) + last -
                   first) /
               360.0;
    }
    return fraction(start, end);
}

//-----------------------------------------------------------------------------
std::string day_count_fraction::to_string() const
{
    std::string text(::datetime::to_string(type_));
    if (calendar_ && !calendar_->to_string().empty())
    {
        text += "," + calendar_->to_string();
    }
    return text;
}

//-----------------------------------------------------------------------------
bool day_count_fraction::operator==(const day_count_fraction& rhs) const noexcept
{
    return type_ == rhs.type_ && detail::same_calendar(calendar_, rhs.calendar_);
}

//-----------------------------------------------------------------------------
// Consistent with same_calendar: equal calendars hash alike.
std::size_t day_count_fraction::hash_calendar(const calendar* value) noexcept
{
    if (value == nullptr)
    {
        return 0;
    }
    std::size_t seed = 0;
    if (const auto* single = dynamic_cast<const calendar_single*>(value))
    {
        hash_combine(seed, static_cast<int>(single->weekend_type()));
        // An empty vector can also be the source of a move.
        if (single->dates().empty())
        {
            return seed;
        }
        auto& cached = single->content_hash_.value_;
        if (const auto hash = cached.load(std::memory_order_relaxed))
        {
            return hash;
        }
        for (const auto& holiday : single->dates())
        {
            hash_combine(seed, holiday);
        }
        cached.store(seed, std::memory_order_relaxed);
        return seed;
    }
    const std::vector<ptr_const<calendar>>* members = nullptr;
    if (const auto* sequence = dynamic_cast<const calendar_sequence*>(value))
    {
        hash_combine(seed, 1);
        members = &sequence->calendars();
    }
    else if (const auto* combined = dynamic_cast<const calendar_union*>(value))
    {
        hash_combine(seed, 2);
        members = &combined->calendars();
    }
    else if (const auto* bounded = dynamic_cast<const calendar_bounded*>(value))
    {
        hash_combine(seed, 3);
        hash_combine(seed, bounded->first_date());
        hash_combine(seed, bounded->last_date());
        hash_combine(seed, hash_calendar(bounded->holidays().get()));
        return seed;
    }
    if (members == nullptr)
    {
        return std::hash<const void*>()(value);
    }
    for (const auto& member : *members)
    {
        hash_combine(seed, hash_calendar(member.get()));
    }
    return seed;
}

std::size_t day_count_fraction::hash() const noexcept
{
    return std::hash<int>()(static_cast<int>(type_)) * 31U + hash_calendar(calendar_.get());
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(day_count_fraction);
}  // namespace datetime
