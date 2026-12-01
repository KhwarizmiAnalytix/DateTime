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

#include "business_day_convention/business_day_convention_roll_weekday.h"

#include <chrono>

#include "date.h"

namespace datetime
{

namespace
{
using mode = business_day_convention_roll_weekday::mode;

constexpr bool has_anchor(mode m) noexcept
{
    return m == mode::BEFORE || m == mode::AFTER || m == mode::STRICTLY_BEFORE ||
           m == mode::STRICTLY_AFTER;
}
}  // namespace

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::~business_day_convention_roll_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::business_day_convention_roll_weekday(
    mode m, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), mode_(m)
{
    DATETIME_CHECK(m == mode::SAME || m == mode::PREVIOUS || m == mode::NEXT || m == mode::LAST,
        "business_day_convention_roll_weekday: "
        "mode::SAME, mode::PREVIOUS, mode::NEXT, or mode::LAST expected "
        "for the two-argument constructor");
    initialize();
}

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::business_day_convention_roll_weekday(
    mode m, int month_day, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), mode_(m), month_day_(month_day)
{
    DATETIME_CHECK(has_anchor(m),
        "business_day_convention_roll_weekday: "
        "mode::BEFORE, AFTER, STRICTLY_BEFORE or STRICTLY_AFTER expected "
        "for the three-argument constructor");
    initialize();
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_weekday::validate() const
{
    business_day_convention_weekday::validate();  // parent: checks weekday_.ok()

    if (has_anchor(mode_))  // month-day anchor required
    {
        DATETIME_CHECK(month_day_ >= 1 && month_day_ <= 31,
            "business_day_convention_roll_weekday: "
            "month_day must be in [1, 31], got: {}",
            month_day_);
    }
}

//-----------------------------------------------------------------------------
date business_day_convention_roll_weekday::adjust(const date& base_date) const
{
    DATETIME_CHECK_DEBUG(weekday_.ok(), "Weekday must be valid");

    switch (mode_)
    {
    case mode::SAME:
    {
        // Offset within the ISO week to reach the target weekday.
        const int offset = static_cast<int>(weekday_.iso_encoding()) -
                           static_cast<int>(base_date.weekday().iso_encoding());
        return base_date + offset;
    }

    case mode::PREVIOUS:
        return base_date.previous_or_same(weekday_);

    case mode::NEXT:
        return base_date.next_or_same(weekday_);

    case mode::LAST:
        return base_date.last_weekday(weekday_);

    case mode::AFTER:
        // First target weekday on or after the (clamped) anchor day.
        return base_date.with_day(month_day_).next_or_same(weekday_);

    case mode::STRICTLY_AFTER:
        // First target weekday strictly after the (clamped) anchor day.
        return (base_date.with_day(month_day_) + 1).next_or_same(weekday_);

    case mode::STRICTLY_BEFORE:
        // Last target weekday strictly before the (clamped) anchor day.
        return (base_date.with_day(month_day_) - 1).previous_or_same(weekday_);

    case mode::BEFORE:
    {
        // Last target weekday on or before the (clamped) anchor day.
        const date result = base_date.with_day(month_day_).previous_or_same(weekday_);
        DATETIME_CHECK_DEBUG(result.same_month(base_date),
            "before-weekday calculation moved outside the target month");
        return result;
    }
    }

    DATETIME_THROW("business_day_convention_roll_weekday: unreachable mode");
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_weekday);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_weekday);

}  // namespace datetime
