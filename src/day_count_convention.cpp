#include "common/datetime_macros.h"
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

#include "day_count_convention.h"

#include <algorithm>

// for DATETIME_SERIAL...
#include "calendar.h"                // for calendar
#include "date.h"                // for date

namespace datetime
{
namespace
{
enum class dcc_30_360_type : int
{
    US            = 0,  // 30/360 ISDA (Bond Basis): no February rule
    EUROPEAN      = 1,
    EUROPEAN_PLUS = 2,
    US_EOM        = 3  // 30U/360: February rule, then the 30/360 ISDA rules
};

DATETIME_NODISCARD double days_between_dates_30_360(
    const date& start_date,
    const date& end_date,
    dcc_30_360_type meth,
    bool            eom = false) noexcept
{
    const int y1 = start_date.year();
    const int y2 = end_date.year();
    const int m1 = start_date.month();
    int       m2 = end_date.month();

    // Adjust days to account for 30/360 rule
    int d1 = start_date.day();
    int d2 = end_date.day();

    if (meth == dcc_30_360_type::US_EOM)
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

    if (d1 == 31)
    {
        d1 = 30;
    }

    switch (meth)
    {
    case dcc_30_360_type::EUROPEAN_PLUS:
        // 30E+/360 (ISDA 2006 §4.16(g)): d2=31 rolls to 1st of next month.
        if (d2 == 31)
        {
            d2 = 1;
            m2 += 1;
        }
        break;
    case dcc_30_360_type::EUROPEAN:
        if (d2 == 31)
        {
            d2 = 30;
        }
        break;
    case dcc_30_360_type::US:
    case dcc_30_360_type::US_EOM:
        // US 30/360: only set d2=30 when d1 was already set to 30 (i.e. d1 was 31).
        if (d1 == 30 && d2 == 31)
        {
            d2 = 30;
        }
        break;
    default:
        break;
    }

    if (eom)
    {
        // EOM rule applies when start is last day of February.
        // 30E+/360 (ISDA §4.16(g)): if d1 is last day of February, treat as 30.
        // Also: if d2 is last day of February, treat as 30.
        if (start_date.month() == 2 && start_date.is_end_of_month())
        {
            d1 = 30;
        }
        if (end_date.month() == 2 && end_date.is_end_of_month())
        {
            d2 = 30;
        }
    }

    auto nDays = (double)(y2 - y1) * 360.0 + (double)(m2 - m1) * 30.0 + (double)d2 - (double)d1;

    // Add day fractions
    //nDays += end_date.day_fraction() - start_date.day_fraction();

    return nDays;
}
}  // namespace

//-----------------------------------------------------------------------------
day_count_convention::day_count_convention(
    day_count_convention_enum type, ptr_const<calendar> holiday_list)
    : type_(type), calendar_(std::move(holiday_list))
{
    initialize();
};

//-----------------------------------------------------------------------------
void day_count_convention::validate() const
{
    if (type_ == day_count_convention_enum::BUS_252)
    {
        DATETIME_CHECK(
            calendar_ != nullptr,
            "A calendar must be provided for the BUS/252 day count convention");
    }
}

//-----------------------------------------------------------------------------
void day_count_convention::initialize()
{
    validate();

    switch (type_)
    {
    case day_count_convention_enum::B_30_360:
    case day_count_convention_enum::B_30E_360:
    case day_count_convention_enum::FIXED_360:
    case day_count_convention_enum::B_30_360_1:
    case day_count_convention_enum::ISMA:
    case day_count_convention_enum::B_30G_360:
    case day_count_convention_enum::B_30U_360:
    case day_count_convention_enum::ACT_360:
    case day_count_convention_enum::ACT_1230D:
        denominator_ = 360.0;
        break;
    case day_count_convention_enum::ACT_ACT:
    case day_count_convention_enum::ACT_29:
        denominator_ = 1.;
        break;
    case day_count_convention_enum::ACT_365:
    case day_count_convention_enum::ACT_365_A:
    case day_count_convention_enum::NL_365:
        denominator_ = 365.0;
        break;

    case day_count_convention_enum::ACT_364:
        denominator_ = 364.0;
        break;
    case day_count_convention_enum::ACT_3656:
        denominator_ = 365.6;
        break;
    case day_count_convention_enum::ACT_365_25:
        denominator_ = 365.25;
        break;

    case day_count_convention_enum::BUS_252:
        denominator_ = 252.0;
        break;
    case day_count_convention_enum::B_1_1:
        denominator_ = 1.0;
        break;

    case day_count_convention_enum::B_1_2:
        denominator_ = 2.0;
        break;
    case day_count_convention_enum::B_1_4:
        denominator_ = 4.0;
        break;
    default:
        DATETIME_THROW("error");
    }
}

// Signed day count between two dates as a double.
inline double days_between(const date& from, const date& to)
{
    return static_cast<double>((to - from).count());
}

double day_count_convention::days_between_dates(
    const date& start_date, const date& end_date) const
{
    switch (type_)
    {
    case day_count_convention_enum::B_30_360:
    case day_count_convention_enum::B_30_360_1:
    case day_count_convention_enum::ISMA:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::US);

    case day_count_convention_enum::B_30U_360:
        // 30U/360 differs from Bond Basis only by the February end-of-month rule.
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::US_EOM);

    case day_count_convention_enum::B_30E_360:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::EUROPEAN);

    case day_count_convention_enum::B_30G_360:
        // 30E+/360 (ISDA 2006 §4.16(g)): d2=31 becomes d2=1, m2 advances; EOM Feb rule.
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::EUROPEAN_PLUS, /*eom=*/true);

    case day_count_convention_enum::ACT_ACT:
    {
        // Act/Act ISDA: split at 1 January, each part over its own year length.
        // Not Act/Act ICMA, which needs the coupon schedule fraction() cannot take.
        // Handle reversed dates: compute forward then negate, consistent with ACT/365 sign.
        if (start_date > end_date)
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
    case day_count_convention_enum::ACT_29:
    {
        // Antisymmetric, like ACT_ACT: the reversed period uses the same base.
        if (start_date > end_date)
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

            if (feb29 >= start_date && feb29 <= end_date)
            {
                base = 366.0;
            }
        }
        return days / base;
    }
    case day_count_convention_enum::ACT_360:
    case day_count_convention_enum::ACT_365:
    case day_count_convention_enum::ACT_3656:
    case day_count_convention_enum::ACT_365_25:
    case day_count_convention_enum::ACT_364:
    case day_count_convention_enum::ACT_1230D:
    case day_count_convention_enum::FIXED_360:
        return days_between(start_date, end_date);

    case day_count_convention_enum::NL_365:
    {
        // NL/365 (No-Leap): actual days excluding any Feb-29 in (start, end].
        // leap_days_between is signed, so reversed periods negate the exclusion.
        return days_between(start_date, end_date) -
               static_cast<double>(date::leap_days_between(start_date, end_date));
    }

    case day_count_convention_enum::ACT_365_A:
    {
        // ACT/365A (Actual/365A): denominator is 366 if Feb-29 falls in the period,
        // otherwise 365.  This is different from plain ACT/365F.
        // Returned value is actual days; fraction() divides by denominator_.
        // We override denominator_ dynamically here by returning pre-divided result.
        const double actual = days_between(start_date, end_date);
        const date&  lo     = std::min(start_date, end_date);
        const date&  hi     = std::max(start_date, end_date);
        const double denom  = date::leap_days_between(lo, hi) > 0 ? 366.0 : 365.0;
        // Return pre-divided so fraction() (which divides by denominator_=365) gets
        // the right answer: actual/denom = (actual/denom * 365) / 365.
        return actual * (365.0 / denom);
    }

    case day_count_convention_enum::BUS_252:
        return (double)(calendar_->number_of_business_days(start_date, end_date));

    case day_count_convention_enum::B_1_1:
    case day_count_convention_enum::B_1_2:
    case day_count_convention_enum::B_1_4:
        return 1.0;

    default:
        DATETIME_THROW("error");
    }
}

double day_count_convention::fraction(const date& start_date, const date& end_date) const
{
    const auto days = days_between_dates(start_date, end_date);

    if (type_ == day_count_convention_enum::ACT_29 || type_ == day_count_convention_enum::ACT_ACT)
    {
        return days;
    }

    return days / denominator_;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(day_count_convention);
}  // namespace datetime
