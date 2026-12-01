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

#include "business_day_convention/business_day_convention_weekday.h"

#include "date.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_weekday::~business_day_convention_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_weekday::business_day_convention_weekday(std::chrono::weekday weekday)
    : weekday_(weekday)
{
}

//-----------------------------------------------------------------------------
void business_day_convention_weekday::validate() const
{
    DATETIME_CHECK_VALUE(
        weekday_.ok(), "Weekday must be a valid day of the week (Monday to Sunday)");
}
}  // namespace datetime
