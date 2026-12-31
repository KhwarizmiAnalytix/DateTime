// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "src/date_range.h"

#include <chrono>

#include "date.h"

namespace datetime
{

namespace
{
using mode_enum = business_day_convention_roll_weekday::mode_enum;

constexpr bool has_anchor(mode_enum m) noexcept
{
    return m == mode_enum::BEFORE || m == mode_enum::AFTER || m == mode_enum::STRICTLY_BEFORE ||
           m == mode_enum::STRICTLY_AFTER;
}
}  // namespace

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::~business_day_convention_roll_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::business_day_convention_roll_weekday(
    mode_enum m, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), mode_(m)
{
    DATETIME_CHECK_VALUE(
        m == mode_enum::SAME || m == mode_enum::PREVIOUS || m == mode_enum::NEXT || m == mode_enum::LAST,
        "business_day_convention_roll_weekday: "
        "mode_enum::SAME, mode_enum::PREVIOUS, mode_enum::NEXT, or mode_enum::LAST expected "
        "for the two-argument constructor");
    initialize();
}

//-----------------------------------------------------------------------------
business_day_convention_roll_weekday::business_day_convention_roll_weekday(
    mode_enum m, int month_day, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), mode_(m), month_day_(month_day)
{
    DATETIME_CHECK_VALUE(has_anchor(m),
        "business_day_convention_roll_weekday: "
        "mode_enum::BEFORE, AFTER, STRICTLY_BEFORE or STRICTLY_AFTER expected "
        "for the three-argument constructor");
    initialize();
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_weekday::validate() const
{
    business_day_convention_weekday::validate();  // parent: checks weekday_.ok()

    if (has_anchor(mode_))  // month-day anchor required
    {
        DATETIME_CHECK_VALUE(month_day_ >= 1 && month_day_ <= 31,
            "business_day_convention_roll_weekday: "
            "month_day must be in [1, 31], got: {}",
            month_day_);
    }
}

//-----------------------------------------------------------------------------
date business_day_convention_roll_weekday::adjust(const date& base_date) const
{
    if (base_date.invalid())
    {
        return base_date;
    }
    detail::debug_checked_date(base_date);
    DATETIME_CHECK_DEBUG(weekday_.ok(), "Weekday must be valid");

    switch (mode_)
    {
    case mode_enum::SAME:
    {
        // Offset within the ISO week to reach the target weekday.
        const int offset = static_cast<int>(weekday_.iso_encoding()) -
                           static_cast<int>(base_date.weekday().iso_encoding());
        return detail::debug_checked_date(base_date + offset);
    }

    case mode_enum::PREVIOUS:
        return detail::debug_checked_date(base_date.previous_or_same(weekday_));

    case mode_enum::NEXT:
        return detail::debug_checked_date(base_date.next_or_same(weekday_));

    case mode_enum::LAST:
        return detail::debug_checked_date(base_date.last_weekday(weekday_));

    case mode_enum::AFTER:
        // First target weekday on or after the (clamped) anchor day.
        return detail::debug_checked_date(base_date.with_day(month_day_).next_or_same(weekday_));

    case mode_enum::STRICTLY_AFTER:
        // First target weekday strictly after the (clamped) anchor day.
        return detail::debug_checked_date(
            (base_date.with_day(month_day_) + 1).next_or_same(weekday_));

    case mode_enum::STRICTLY_BEFORE:
        // Last target weekday strictly before the (clamped) anchor day.
        return detail::debug_checked_date(
            (base_date.with_day(month_day_) - 1).previous_or_same(weekday_));

    case mode_enum::BEFORE:
        // Last target weekday on or before the (clamped) anchor day.
        return detail::debug_checked_date(
            base_date.with_day(month_day_).previous_or_same(weekday_));
    }

    DATETIME_THROW("business_day_convention_roll_weekday: unreachable mode");
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_weekday);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_weekday);

}  // namespace datetime
