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

#include "business_day_convention_roll_day.h"

#include "date/datetime_helper.h"
#include "date/year_month_day.h"
#include "util/exception.h"

namespace quarisma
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
    QUARISMA_CHECK_DEBUG(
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

    QUARISMA_CHECK_DEBUG(
        target_day >= 1, "Target day calculation resulted in invalid day: ", target_day);

    // Create the adjusted date with the same year and month, but new day
    year_month_day adjusted_ymd(ymd.year, ymd.month, target_day);

    return adjusted_ymd.to_datetime();
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_day::validate() const
{
    QUARISMA_CHECK(
        roll_day_ >= 1 && roll_day_ <= 31,
        "Roll day must be between 1 and 31 (inclusive), got: ",
        roll_day_);
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(business_day_convention_roll_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_day);

}  // namespace quarisma
