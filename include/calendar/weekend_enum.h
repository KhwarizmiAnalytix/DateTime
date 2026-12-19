// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_WEEKEND_ENUM_H
#define DATETIME_CALENDAR_WEEKEND_ENUM_H

namespace datetime
{
/// The weekend days of a single calendar (calendar::from_holidays, calendar_single).
enum class weekend_enum : int
{
    NONE                            = 0,
    SATURDAY                        = 1,
    SUNDAY                          = 2,
    SATURDAY_SUNDAY                 = 3,
    FRIDAY_SATURDAY                 = 4,
    THURSDAY_FRIDAY                 = 5,
    FRIDAY_SATURDAY_SUNDAY          = 6,
    THURSDAY_FRIDAY_SATURDAY        = 7,
    THURSDAY_FRIDAY_SUNDAY          = 8,
    THURSDAY_FRIDAY_SATURDAY_SUNDAY = 9,
};
}  // namespace datetime
#endif  // DATETIME_CALENDAR_WEEKEND_ENUM_H
