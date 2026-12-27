// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "src/date_range.h"

#include "date.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_nth_weekday::~business_day_convention_roll_nth_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_nth_weekday::business_day_convention_roll_nth_weekday(
    int n, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), n_(n)
{
    initialize();
}

//-----------------------------------------------------------------------------
date business_day_convention_roll_nth_weekday::adjust(const date& base_date) const
{
    if (base_date.invalid())
    {
        return base_date;
    }
    detail::debug_checked_date(base_date);
    DATETIME_CHECK_DEBUG(n_ >= 1 && n_ <= 5, "n must be between 1 and 5 (inclusive), got: {}", n_);
    DATETIME_CHECK_DEBUG(weekday_.ok(), "Weekday must be valid for nth weekday adjustment");

    const date nth = base_date.nth_weekday(n_, weekday_);

    DATETIME_CHECK_VALUE(!nth.invalid(),
        "The {}th {} does not exist in month {} of year {}",
        n_,
        static_cast<int>(weekday_.iso_encoding()),
        base_date.month(),
        base_date.year());

    return nth;
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_nth_weekday::validate() const
{
    // Call parent validation for weekday
    business_day_convention_weekday::validate();

    DATETIME_CHECK_VALUE(n_ >= 1 && n_ <= 5, "n must be between 1 and 5 (inclusive) - got: {}", n_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_nth_weekday);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_nth_weekday);

}  // namespace datetime
