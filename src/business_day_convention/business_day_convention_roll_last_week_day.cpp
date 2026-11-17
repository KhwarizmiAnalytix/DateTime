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

#include "business_day_convention/business_day_convention_roll_last_week_day.h"

#include <chrono>

#include "datetime.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_last_week_day::~business_day_convention_roll_last_week_day() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_last_week_day::business_day_convention_roll_last_week_day(
    std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday)
{
    initialize_rule();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_last_week_day::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(
        weekday_.ok(), "Weekday must be valid for last weekday adjustment");

    const auto ymd = base_date.ymd();
    return std::chrono::sys_days{
        ymd.year() / ymd.month() / std::chrono::weekday_last{weekday_}};
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_last_week_day);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_last_week_day);

}  // namespace datetime
