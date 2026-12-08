// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_COMMON_CONSTANTS_H
#define DATETIME_COMMON_CONSTANTS_H

#include <cmath>
#include <cstddef>
#include <limits>

namespace datetime
{
namespace time
{
inline constexpr int MONTHS_PER_YEAR    = 12;
inline constexpr int MAX_DAYS_PER_MONTH = 31;
inline constexpr int DAYS_PER_WEEK      = 7;
inline constexpr int HOURS_PER_DAY      = 24;
inline constexpr int MINUTES_PER_HOUR   = 60;
inline constexpr int SECONDS_PER_MINUTE = 60;
inline constexpr int MILLIS_PER_SECOND  = 1000;
}  // namespace time
}  // namespace datetime
#endif  // DATETIME_COMMON_CONSTANTS_H
