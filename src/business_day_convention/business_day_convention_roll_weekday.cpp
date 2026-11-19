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

#include <algorithm>
#include <chrono>

#include "date.h"

namespace datetime
{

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
    validate_rule();
}

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::business_day_convention_roll_weekday(
    mode m, int month_day, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), mode_(m), month_day_(month_day)
{
    DATETIME_CHECK(m == mode::BEFORE || m == mode::AFTER,
                   "business_day_convention_roll_weekday: "
                   "mode::BEFORE or mode::AFTER expected for the three-argument constructor");
    validate_rule();
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_weekday::validate_rule() const
{
    validate();  // parent: checks weekday_.ok()

    if (mode_ == mode::BEFORE || mode_ == mode::AFTER)  // month-day anchor required
    {
        DATETIME_CHECK(month_day_ >= 1 && month_day_ <= 31,
                       "business_day_convention_roll_weekday: "
                       "month_day must be in [1, 31], got: ",
                       month_day_);
    }
}

//-----------------------------------------------------------------------------
date business_day_convention_roll_weekday::adjust(const date& base_date) const
{
    DATETIME_CHECK_DEBUG(weekday_.ok(), "Weekday must be valid");

    const auto ymd = base_date.ymd();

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
        {
            // Last target weekday on or before base_date.
            return base_date - (base_date.weekday() - weekday_);
        }

        case mode::NEXT:
        {
            // First target weekday on or after base_date.
            return base_date + (weekday_ - base_date.weekday());
        }

        case mode::LAST:
        {
            return std::chrono::sys_days{
                ymd.year() / ymd.month() / std::chrono::weekday_last{weekday_}};
        }

        case mode::AFTER:
        {
            const date anchor =
                ymd.year() / ymd.month() /
                std::chrono::day{static_cast<unsigned>(
                    std::min(month_day_, month_length(ymd)))};
            // First target weekday on or after the anchor.
            return anchor + (weekday_ - anchor.weekday());
        }

        case mode::BEFORE:
        {
            const date anchor =
                ymd.year() / ymd.month() /
                std::chrono::day{static_cast<unsigned>(
                    std::min(month_day_, month_length(ymd)))};
            // Last target weekday on or before the anchor.
            const date result = anchor - (anchor.weekday() - weekday_);
            DATETIME_CHECK_DEBUG(
                result.ymd().year() / result.ymd().month() == ymd.year() / ymd.month(),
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
