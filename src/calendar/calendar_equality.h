// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_CALENDAR_CALENDAR_EQUALITY_H
#define DATETIME_SRC_CALENDAR_CALENDAR_EQUALITY_H

#include "calendar/calendar.h"

namespace datetime::detail
{
// Calendars the library defines compare by content, so a copy (an unpickled one, say)
// equals the original. Any other calendar, such as one written in a script, compares by
// identity: its behaviour cannot be read. Two null calendars are equal.
bool same_calendar(const ptr_const<calendar>& lhs, const ptr_const<calendar>& rhs);
}  // namespace datetime::detail

#endif  // DATETIME_SRC_CALENDAR_CALENDAR_EQUALITY_H
