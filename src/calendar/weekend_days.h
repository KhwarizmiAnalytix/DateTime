// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_CALENDAR_WEEKEND_DAYS_H
#define DATETIME_SRC_CALENDAR_WEEKEND_DAYS_H

#include "calendar/weekend_enum.h"

namespace datetime::detail
{
// Weekdays open in every 7 consecutive days under @p weekend; 0 for an unknown value.
constexpr int business_days_per_week(weekend_enum weekend) noexcept
{
    switch (weekend)
    {
    case weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
        return 3;
    case weekend_enum::FRIDAY_SATURDAY_SUNDAY:
    case weekend_enum::THURSDAY_FRIDAY_SATURDAY:
    case weekend_enum::THURSDAY_FRIDAY_SUNDAY:
        return 4;
    case weekend_enum::SATURDAY_SUNDAY:
    case weekend_enum::FRIDAY_SATURDAY:
    case weekend_enum::THURSDAY_FRIDAY:
        return 5;
    case weekend_enum::SATURDAY:
    case weekend_enum::SUNDAY:
        return 6;
    case weekend_enum::NONE:
        return 7;
    }
    return 0;
}
}  // namespace datetime::detail

#endif  // DATETIME_SRC_CALENDAR_WEEKEND_DAYS_H
