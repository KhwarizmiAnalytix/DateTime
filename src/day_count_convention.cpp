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
#include "datetime_helper.h"         // for datetime_helper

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


DATETIME_NODISCARD double days_between_dates_30_360(
    const datetime& start_date,
    const datetime& end_date,
    dcc_30_360_type meth,
    bool            eom = false) noexcept
{
    const auto mdy1 = start_date.ymd();
    const auto mdy2 = end_date.ymd();

    const int y1 = year_of(mdy1);
    const int y2 = year_of(mdy2);
    const int m1 = month_of(mdy1);
    int       m2 = month_of(mdy2);

    // Adjust days to account for 30/360 rule
    int d1 = day_of(mdy1);
    int d2 = day_of(mdy2);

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
        bool d1_is_feb_eom = (month_of(mdy1) == 2 && is_end_of_month(mdy1));
        bool d2_is_feb_eom = (month_of(mdy2) == 2 && is_end_of_month(mdy2));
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

inline int num_days_year(const std::chrono::year_month_day& d)
{
    // leap years have 366 calendar days; non-leap years have 365
    return d.year().is_leap() ? 366 : 365;
}

// Signed day count between two dates as a double.
inline double days_between(const datetime& from, const datetime& to)
{
    return static_cast<double>((to - from).count());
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

        const auto start = start_date.ymd();
        const auto end   = end_date.ymd();
        double     res   = 0.;

        int y1 = year_of(start);
        int y2 = year_of(end);

        if (y1 != y2)
        {
            res = days_between(start_date, datetime(y1 + 1, 1, 1)) / num_days_year(start);

            y1++;
            while (y1 < y2)  // was != y2 — safe now that start <= end
            {
                res += 1;
                y1++;
            }

            res += days_between(datetime(y2, 1, 1), end_date) / num_days_year(end);
        }
        else
        {
            res = days_between(start_date, end_date) / num_days_year(start);
        }
        return res;
    }
    case day_count_convention_enum::ACT_29:
    {
        const double days = days_between(start_date, end_date);
        const auto   mdy1 = start_date.ymd();
        const auto   mdy2 = end_date.ymd();

        int year = 0;

        if (mdy2.year().is_leap())
        {
            year = year_of(mdy2);
        }

        if (mdy1.year().is_leap())
        {
            year = year_of(mdy1);
        }

        double base = 365.0;
        if (year != 0)
        {
            const datetime feb29(year, 2, 29);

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
        // NL/365 (No-Leap): actual days excluding any Feb-29 that falls in (start, end].
        double     days = days_between(start_date, end_date);
        const auto s    = (start_date < end_date ? start_date : end_date).ymd();
        const auto e    = (start_date < end_date ? end_date : start_date).ymd();
        // Check all Feb-29s in the period.
        for (int y = year_of(s); y <= year_of(e); ++y)
        {
            if (datetime_helper::is_leap_year(y))
            {
                const datetime feb29(y, 2, 29);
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
        double          actual = days_between(start_date, end_date);
        const datetime& lo     = start_date < end_date ? start_date : end_date;
        const datetime& hi     = start_date < end_date ? end_date : start_date;
        double          denom  = 365.0;
        for (int y = year_of(lo.ymd()); y <= year_of(hi.ymd()) && denom == 365.0; ++y)
        {
            if (datetime_helper::is_leap_year(y))
            {
                const datetime feb29(y, 2, 29);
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
