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

#include "business_day_convention_roll_last_week_day.h"

#include "date/year_month_day.h"
#include "util/exception.h"

namespace quarisma
{

//-----------------------------------------------------------------------------
business_day_convention_roll_last_week_day::~business_day_convention_roll_last_week_day() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_last_week_day::business_day_convention_roll_last_week_day(
    week_day_enum weekday)
    : business_day_convention_weekday(weekday)
{
    initialize();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_last_week_day::adjust(const datetime& base_date) const
{
    QUARISMA_CHECK_DEBUG(
        weekday_ != week_day_enum::INVALID, "Weekday must be valid for last weekday adjustment");

    year_month_day ymd(base_date);

    // Start from the last day of the month
    year_month_day last_of_month = ymd.end_of_month();
    datetime       last_day      = last_of_month.to_datetime();

    // Work backwards from the last day to find the last occurrence of the target weekday
    week_day_enum last_weekday = last_day.week_day();

    int days_to_subtract   = 0;
    int target_weekday_int = static_cast<int>(weekday_);
    int last_weekday_int   = static_cast<int>(last_weekday);

    // Calculate how many days to subtract to get from the last day to the last occurrence of target weekday
    if (last_weekday_int >= target_weekday_int)
    {
        days_to_subtract = last_weekday_int - target_weekday_int;
    }
    else
    {
        days_to_subtract = 7 - (target_weekday_int - last_weekday_int);
    }

    datetime result = last_day - days_to_subtract;

    // Validate that the result is still in the same month
    year_month_day result_ymd(result);
    QUARISMA_CHECK_DEBUG(
        result_ymd.month == ymd.month && result_ymd.year == ymd.year,
        "Last weekday calculation moved outside the target month");

    // Double-check that we got the right weekday
    QUARISMA_CHECK_DEBUG(
        result.week_day() == weekday_,
        "Result weekday mismatch - expected ",
        static_cast<int>(weekday_),
        " but got ",
        static_cast<int>(result.week_day()));

    return result;
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(business_day_convention_roll_last_week_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_last_week_day);

}  // namespace quarisma
