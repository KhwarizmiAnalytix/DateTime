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

#include "business_day_convention/business_day_convention_roll_before_week_day.h"

#include "year_month_day.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_before_week_day::~business_day_convention_roll_before_week_day() =
    default;

//-----------------------------------------------------------------------------
business_day_convention_roll_before_week_day::business_day_convention_roll_before_week_day(
    int month_day, week_day_enum weekday)
    : business_day_convention_weekday(weekday), month_day_(month_day)
{
    validate_rule();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_before_week_day::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(
        month_day_ >= 1 && month_day_ <= 31,
        "Month day must be between 1 and 31, got: ",
        month_day_);
    DATETIME_CHECK_DEBUG(
        weekday_ != week_day_enum::INVALID, "Weekday must be valid for before weekday adjustment");

    year_month_day ymd(base_date);

    // Determine the target day, clamping to the valid range for this month
    int days_in_month = ymd.month_length();
    int target_day    = std::min(month_day_, days_in_month);

    // Create the target date (same year and month, but specified day)
    year_month_day target_ymd(ymd.year, ymd.month, target_day);
    datetime       target_date = target_ymd.to_datetime();

    // Work backwards from the target date to find the target weekday on or before
    datetime current_date = target_date;

    // Search backwards up to 6 days (one week minus one day) to find the target weekday
    for (int days_back = 0; days_back < 7; ++days_back)
    {
        if (current_date.week_day() == weekday_)
        {
            // Validate that the result is still in the same month
            year_month_day result_ymd(current_date);
            DATETIME_CHECK_DEBUG(
                result_ymd.month == ymd.month && result_ymd.year == ymd.year,
                "Before weekday calculation moved outside the target month");

            return current_date;
        }

        current_date = current_date - 1;  // Move back one day
    }

    // This should never happen since we search a full week
    DATETIME_CHECK(
        false,
        "Failed to find ",
        static_cast<int>(weekday_),
        " on or before day ",
        target_day,
        " of month ",
        ymd.month);

    return target_date;  // Should never reach here
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_before_week_day::validate_rule() const
{
    // Call parent validation for weekday
    business_day_convention_weekday::validate();

    DATETIME_CHECK(
        month_day_ >= 1 && month_day_ <= 31,
        "Month day must be between 1 and 31 (inclusive) - got: ",
        month_day_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_before_week_day);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_before_week_day);

}  // namespace datetime
