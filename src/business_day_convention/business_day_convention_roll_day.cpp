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

#include "business_day_convention/business_day_convention_roll_day.h"

#include "date.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_day::~business_day_convention_roll_day() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_day::business_day_convention_roll_day(
    int roll_day, bool ignore_leap_years)
    : roll_day_(roll_day), ignore_leap_years_(ignore_leap_years)
{
    initialize();
}

//-----------------------------------------------------------------------------
date business_day_convention_roll_day::adjust(const date& base_date) const
{
    DATETIME_CHECK_DEBUG(
        roll_day_ >= 1 && roll_day_ <= 31, "Roll day must be between 1 and 31, got: {}", roll_day_);

    // Clamped to the month length (February has 28 days if ignore_leap_years_).
    return base_date.with_day(roll_day_, ignore_leap_years_);
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_day::validate() const
{
    DATETIME_CHECK_VALUE(roll_day_ >= 1 && roll_day_ <= 31,
        "Roll day must be between 1 and 31 (inclusive), got: {}",
        roll_day_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_day);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_day);

}  // namespace datetime
