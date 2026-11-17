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
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include "day_count_convention.h"

// for DATETIME_SERIAL...
#include "calendar.h"                // for calendar
#include "datetime.h"                // for datetime
#include "year_month_day.h"

namespace datetime
{
namespace
{
enum class dcc_30_360_type : int
{
    US            = 0,
    EUROPEAN      = 1,
    EUROPEAN_PLUS = 2
};

//https://quant.opengamma.io/Interest-Rate-Instruments-and-Market-Conventions.pdf
DATETIME_NODISCARD double days_between_dates_30_360(
    const datetime& start_date,
    const datetime& end_date,
    dcc_30_360_type meth,
    bool            eom = false) noexcept
{
    year_month_day mdy1(start_date);
    year_month_day mdy2(end_date);

    auto y1 = mdy1.year;
    auto y2 = mdy2.year;
    auto m1 = mdy1.month;
    auto m2 = mdy2.month;

    // Adjust days to account for 30/360 rule
    auto d1 = mdy1.day;
    auto d2 = mdy2.day;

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
        bool d1_is_feb_eom = (mdy1.month == 2 && mdy1.day == mdy1.month_length());
        bool d2_is_feb_eom = (mdy2.month == 2 && mdy2.day == mdy2.month_length());
        if (d1_is_feb_eom) { d1 = 30;
}
        if (d2_is_feb_eom) { d2 = 30;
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

inline int num_days_year(const year_month_day& d)
{
    // leap years have 366 calendar days; non-leap years have 365
    return datetime_helper::is_leap_year(d.year) ? 366 : 365;
}

double day_count_convention::days_between_dates(
    const datetime& start_date, const datetime& end_date) const
{
    switch (type_)
    {
    case day_count_convention_enum::B_30_360:
    case day_count_convention_enum::B_30U_360:
    case day_count_convention_enum::B_30_360_1:
    case day_count_convention_enum::ISMA:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::US);

    case day_count_convention_enum::B_30E_360:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::EUROPEAN);

    case day_count_convention_enum::B_30G_360:
        // 30E+/360 (ISDA 2006 §4.16(g)): d2=31 becomes d2=1, m2 advances; EOM Feb rule.
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::EUROPEAN_PLUS, /*eom=*/true);

    case day_count_convention_enum::ACT_ACT:
    {
        // Handle reversed dates: compute forward then negate, consistent with ACT/365 sign.
        if (start_date > end_date)
        {
            return -days_between_dates(end_date, start_date);
        }

        year_month_day start(start_date);
        year_month_day end(end_date);
        double         res    = 0.;

        int y1 = start.year;
        int y2 = end.year;

        year_month_day begin_year;

        if (y1 != y2)
        {
            begin_year = year_month_day(y1 + 1, 1, 1);
            res        = (begin_year.to_datetime().as_float() - start_date.as_float()) /
                  num_days_year(start);

            y1++;
            while (y1 < y2)  // was != y2 — safe now that start <= end
            {
                res += 1;
                y1++;
            }

            begin_year = year_month_day(y2, 1, 1);

            res += (end_date.as_float() - begin_year.to_datetime().as_float()) / num_days_year(end);
        }
        else
        {
            res = (end_date.as_float() - start_date.as_float()) / num_days_year(start);
        }
        return res;
    }
    case day_count_convention_enum::ACT_29:
    {
        const auto     days = end_date - start_date;
        year_month_day mdy1(start_date);
        year_month_day mdy2(end_date);

        int year = 0;

        if (datetime_helper::is_leap_year(mdy2.year))
        {
            year = mdy2.year;
        }

        if (datetime_helper::is_leap_year(mdy1.year))
        {
            year = mdy1.year;
        }

        double base = 365.0;
        if (year != 0)
        {
            year_month_day feb29(year, 2, 29);

            if (feb29.to_datetime() >= mdy1.to_datetime() &&
                feb29.to_datetime() <= mdy2.to_datetime())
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
        return (end_date.as_float() - start_date.as_float());

    case day_count_convention_enum::NL_365:
    {
        // NL/365 (No-Leap): actual days excluding any Feb-29 that falls in (start, end].
        double days = end_date.as_float() - start_date.as_float();
        year_month_day s(start_date < end_date ? start_date : end_date);
        year_month_day e(start_date < end_date ? end_date   : start_date);
        // Check all Feb-29s in the period.
        for (int y = s.year; y <= e.year; ++y)
        {
            if (datetime_helper::is_leap_year(y))
            {
                datetime feb29 = year_month_day(y, 2, 29).to_datetime();
                if (feb29 > start_date && feb29 <= end_date)
                {
                    days -= 1.0;
                }
                else if (feb29 > end_date && feb29 <= start_date)
                {
                    days += 1.0;  // reversed period: negate the exclusion
                }
            }
        }
        return days;
    }

    case day_count_convention_enum::ACT_365_A:
    {
        // ACT/365A (Actual/365A): denominator is 366 if Feb-29 falls in the period,
        // otherwise 365.  This is different from plain ACT/365F.
        // Returned value is actual days; fraction() divides by denominator_.
        // We override denominator_ dynamically here by returning pre-divided result.
        double actual = end_date.as_float() - start_date.as_float();
        const datetime& lo = start_date < end_date ? start_date : end_date;
        const datetime& hi = start_date < end_date ? end_date   : start_date;
        year_month_day  lo_y(lo);
        year_month_day  hi_y(hi);
        double denom = 365.0;
        for (int y = lo_y.year; y <= hi_y.year && denom == 365.0; ++y)
        {
            if (datetime_helper::is_leap_year(y))
            {
                datetime feb29 = year_month_day(y, 2, 29).to_datetime();
                if (feb29 > lo && feb29 <= hi)
                {
                    denom = 366.0;
                }
            }
        }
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

double day_count_convention::fraction(const datetime& start_date, const datetime& end_date) const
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
