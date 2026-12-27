// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_roll_day.h"
#include "src/date_range.h"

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
    if (base_date.invalid())
    {
        return base_date;
    }
    detail::debug_checked_date(base_date);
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
