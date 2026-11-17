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

#include "business_day_convention/business_day_convention_roll_same_week_day.h"


namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_same_week_day::~business_day_convention_roll_same_week_day() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_same_week_day::business_day_convention_roll_same_week_day(
    std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday)
{
    DATETIME_CHECK(weekday_.ok(), "Weekday cannot be INVALID");
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_same_week_day::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(
        weekday_.ok(), "Weekday must be valid for same week adjustment");

    // Calculate the difference between the target weekday and the base date's weekday
    int target_weekday_int = static_cast<int>(weekday_.iso_encoding());
    int base_weekday_int   = static_cast<int>(base_date.weekday().iso_encoding());

    // Calculate the offset needed to reach the target weekday
    int weekday_offset = target_weekday_int - base_weekday_int;

    // Apply the offset to get the target date within the same week
    datetime result = base_date + weekday_offset;

    // Validate that we got the correct weekday
    DATETIME_CHECK_DEBUG(
        result.weekday() == weekday_,
        "Result weekday mismatch - expected ",
        static_cast<int>(weekday_.iso_encoding()),
        " but got ",
        static_cast<int>(result.weekday().iso_encoding()));

    // Validate that the result is within the same week (within 6 days of the base date)
    int days_difference = std::abs(weekday_offset);
    DATETIME_CHECK_DEBUG(
        days_difference <= 6, "Same week adjustment moved more than 6 days: ", days_difference);

    return result;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_same_week_day);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_same_week_day);

}  // namespace datetime
