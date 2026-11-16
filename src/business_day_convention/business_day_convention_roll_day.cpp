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

#include "business_day_convention/business_day_convention_roll_day.h"

#include "datetime_helper.h"
#include "year_month_day.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_day::~business_day_convention_roll_day() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_day::business_day_convention_roll_day(
    int roll_day, bool ignore_leap_years)
    : roll_day_(roll_day), ignore_leap_years_(ignore_leap_years)
{
    validate();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_day::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(
        roll_day_ >= 1 && roll_day_ <= 31, "Roll day must be between 1 and 31, got: ", roll_day_);

    year_month_day ymd(base_date);

    // Get the number of days in the target month
    int days_in_month = ymd.month_length();

    // Handle special case for February in leap years when ignore_leap_years is true
    if (ignore_leap_years_ && ymd.month == 2 && datetime_helper::is_leap_year(ymd.year))
    {
        // Force February to have 28 days even in leap years
        days_in_month = 28;
    }

    // Clamp the roll day to the valid range for this month
    int target_day = std::min(roll_day_, days_in_month);

    DATETIME_CHECK_DEBUG(
        target_day >= 1, "Target day calculation resulted in invalid day: ", target_day);

    // Create the adjusted date with the same year and month, but new day
    year_month_day adjusted_ymd(ymd.year, ymd.month, target_day);

    return adjusted_ymd.to_datetime();
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_day::validate() const
{
    DATETIME_CHECK(
        roll_day_ >= 1 && roll_day_ <= 31,
        "Roll day must be between 1 and 31 (inclusive), got: ",
        roll_day_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_day);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_day);

}  // namespace datetime
