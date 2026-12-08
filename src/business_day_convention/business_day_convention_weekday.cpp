// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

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
