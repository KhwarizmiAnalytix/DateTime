/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#include "date/day_count_convention.h"

#include "common/serialization_macros.h"  // for QUARISMA_SERIAL...
#include "date/calendar.h"                // for calendar
#include "date/datetime.h"                // for datetime
#include "date/year_month_day.h"

namespace quarisma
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
QUARISMA_NODISCARD double days_between_dates_30_360(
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
        if (mdy2.month == 2 && mdy1.month == 2)
        {
            if (d1 == mdy2.month_length() && d2 == mdy1.month_length())
            {
                d1 = 30;
                d2 = 30;
            };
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
void day_count_convention::validate() const {};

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
        QUARISMA_THROW("Unsupported day count convention");
    }
}

inline int num_days_year(const year_month_day& d)
{
    return datetime_helper::is_leap_year(d.year) ? 365 : 366;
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
    case day_count_convention_enum::B_30G_360:
        return days_between_dates_30_360(start_date, end_date, dcc_30_360_type::EUROPEAN);

    case day_count_convention_enum::ACT_ACT:
    {
        year_month_day start(start_date);
        year_month_day end(end_date);
        int            d_jan1 = 1;
        int            m_jan1 = 1;
        double         res    = 0.;

        int y1 = start.year;
        int y2 = end.year;

        year_month_day begin_year;

        if (y1 != y2)
        {
            begin_year = year_month_day(y1 + 1, m_jan1, d_jan1);
            res        = (begin_year.to_datetime().as_float() - start_date.as_float()) /
                  num_days_year(start);

            y1++;
            while (y1 != y2)
            {
                res += 1;
                y1++;
            }

            begin_year = begin_year = year_month_day(y2, m_jan1, d_jan1);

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
    case day_count_convention_enum::ACT_365_A:
    case day_count_convention_enum::ACT_3656:
    case day_count_convention_enum::ACT_365_25:
    case day_count_convention_enum::ACT_364:
    case day_count_convention_enum::ACT_1230D:
    case day_count_convention_enum::FIXED_360:
    case day_count_convention_enum::NL_365:
        return (end_date.as_float() - start_date.as_float());

    case day_count_convention_enum::BUS_252:
        return (double)(calendar_->number_of_business_days(start_date, end_date));

    case day_count_convention_enum::B_1_1:
    case day_count_convention_enum::B_1_2:
    case day_count_convention_enum::B_1_4:
        return 1.0;

    default:
        QUARISMA_THROW("Unsupported day count convention");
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
QUARISMA_SERIALIZATION_METHODES(day_count_convention);
}  // namespace quarisma
