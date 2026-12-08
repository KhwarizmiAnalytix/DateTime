// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar.h"

namespace datetime
{
//-----------------------------------------------------------------------------
calendar::~calendar() = default;

//-----------------------------------------------------------------------------
int calendar::number_of_business_days_in_year(int year) const
{
    return number_of_business_days(date(year, 1, 1), date(year + 1, 1, 1));
}

}  // namespace datetime
