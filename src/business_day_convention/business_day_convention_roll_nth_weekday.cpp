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

#include "business_day_convention/business_day_convention_roll_nth_weekday.h"

#include "year_month_day.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_nth_weekday::~business_day_convention_roll_nth_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_nth_weekday::business_day_convention_roll_nth_weekday(
    int n, week_day_enum weekday)
    : business_day_convention_weekday(weekday), n_(n)
{
    validate_rule();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_nth_weekday::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(n_ >= 1 && n_ <= 5, "n must be between 1 and 5 (inclusive), got: ", n_);
    DATETIME_CHECK_DEBUG(
        weekday_ != week_day_enum::INVALID, "Weekday must be valid for nth weekday adjustment");

    year_month_day ymd(base_date);

    // Start from the first day of the month
    year_month_day first_of_month(ymd.year, ymd.month, 1);
    datetime       first_day = first_of_month.to_datetime();

    // Find the first occurrence of the target weekday in the month
    int           days_to_add   = 0;
    week_day_enum first_weekday = first_day.week_day();

    // Calculate how many days to add to get from the first day to the first occurrence of target weekday
    int target_weekday_int = static_cast<int>(weekday_);
    int first_weekday_int  = static_cast<int>(first_weekday);

    if (target_weekday_int >= first_weekday_int)
    {
        days_to_add = target_weekday_int - first_weekday_int;
    }
    else
    {
        days_to_add = 7 - (first_weekday_int - target_weekday_int);
    }

    // Add additional weeks to get to the nth occurrence
    days_to_add += (n_ - 1) * 7;

    datetime result = first_day + days_to_add;

    // Validate that the result is still in the same month
    year_month_day result_ymd(result);
    DATETIME_CHECK(
        result_ymd.month == ymd.month && result_ymd.year == ymd.year,
        "The ",
        n_,
        "th ",
        static_cast<int>(weekday_),
        " does not exist in month ",
        ymd.month,
        " of year ",
        ymd.year);

    // Double-check that we got the right weekday
    DATETIME_CHECK_DEBUG(
        result.week_day() == weekday_,
        "Result weekday mismatch - expected ",
        static_cast<int>(weekday_),
        " but got ",
        static_cast<int>(result.week_day()));

    return result;
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_nth_weekday::validate_rule() const
{
    // Call parent validation for weekday
    business_day_convention_weekday::validate();

    DATETIME_CHECK(n_ >= 1 && n_ <= 7, "n must be between 1 and 7 (inclusive) - got: ", n_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_nth_weekday);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_nth_weekday);

}  // namespace datetime
