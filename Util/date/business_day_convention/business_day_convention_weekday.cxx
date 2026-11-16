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

#include "business_day_convention_weekday.h"

#include "date/year_month_day.h"
#include "util/exception.h"

namespace quarisma
{

//-----------------------------------------------------------------------------
business_day_convention_weekday::~business_day_convention_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_weekday::business_day_convention_weekday(week_day_enum weekday)
    : weekday_(weekday)
{
}

//-----------------------------------------------------------------------------
void business_day_convention_weekday::validate() const
{
    QUARISMA_CHECK(
        weekday_ != week_day_enum::INVALID,
        "Weekday cannot be INVALID - must specify a valid day of the week");

    QUARISMA_CHECK(
        static_cast<int>(weekday_) >= static_cast<int>(week_day_enum::MONDAY) &&
            static_cast<int>(weekday_) <= static_cast<int>(week_day_enum::SUNDAY),
        "Weekday must be between MONDAY and SUNDAY, got: ",
        static_cast<int>(weekday_));
}
}  // namespace quarisma
