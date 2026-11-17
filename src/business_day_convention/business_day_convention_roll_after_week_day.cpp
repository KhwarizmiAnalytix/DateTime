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

#include "business_day_convention/business_day_convention_roll_after_week_day.h"

#include <algorithm>
#include <chrono>

#include "datetime.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_after_week_day::~business_day_convention_roll_after_week_day() =
    default;

//-----------------------------------------------------------------------------
business_day_convention_roll_after_week_day::business_day_convention_roll_after_week_day(
    int month_day, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), month_day_(month_day)
{
    validate_rule();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_after_week_day::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(
        month_day_ >= 1 && month_day_ <= 31,
        "Month day must be between 1 and 31, got: ",
        month_day_);
    DATETIME_CHECK_DEBUG(
        weekday_.ok(), "Weekday must be valid for after weekday adjustment");

    // Target day of this month, clamped to the month length
    const auto     ymd = base_date.ymd();
    const datetime target_date =
        ymd.year() / ymd.month() /
        std::chrono::day{static_cast<unsigned>(std::min(month_day_, month_length(ymd)))};

    // First target weekday on or after the target day
    return target_date + (weekday_ - target_date.weekday());
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_after_week_day::validate_rule() const
{
    // Call parent validation for weekday
    business_day_convention_weekday::validate();

    DATETIME_CHECK(
        month_day_ >= 1 && month_day_ <= 31,
        "Month day must be between 1 and 31 (inclusive) - got: ",
        month_day_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_after_week_day);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_after_week_day);

}  // namespace datetime
