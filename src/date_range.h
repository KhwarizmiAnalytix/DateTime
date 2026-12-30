// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_DATE_RANGE_H
#define DATETIME_SRC_DATE_RANGE_H

#include "common/datetime_macros.h"
#include "date.h"

#include <chrono>
#include <cstdint>

namespace datetime::detail
{
// Supported range: years -32767 to 32767.
//
// Release builds check only where a day count could overflow an int:
// checked_shift for date + D/W tenors, always-open shifts and the long
// business-day shifts that jump whole weeks. Debug builds also check every
// start and result of adjust, roll and business-day shifts
// (debug_checked_date). Without that check, an input within days of a limit
// can give a result outside the range; it never overflows.
#ifdef NDEBUG
inline constexpr bool debug_range_checks = false;
#else
inline constexpr bool debug_range_checks = true;
#endif

// Compare epoch days before converting to year_month_day, whose year can wrap.
inline constexpr std::chrono::sys_days first_day{std::chrono::year::min() / 1 / 1};
inline constexpr std::chrono::sys_days last_day{std::chrono::year::max() / 12 / 31};

inline date checked_date(const date& d)
{
    const auto day = d.to_sys_days();
    DATETIME_CHECK_VALUE(
        day >= first_day && day <= last_day, "Date is outside the supported year range");
    return d;
}

// checked_date in debug builds; the identity under NDEBUG.
inline date debug_checked_date(const date& d)
{
    if constexpr (debug_range_checks)
    {
        checked_date(d);
    }
    return d;
}

inline date checked_shift(const date& from, std::int64_t days)
{
    const auto day = checked_date(from).to_sys_days();
    DATETIME_CHECK_VALUE(days >= (first_day - day).count() && days <= (last_day - day).count(),
        "Date shift is outside the supported year range");
    return from + date::days{static_cast<int>(days)};
}

// Fewest calendar days that hold `count` > 0 business days when at most
// `per_week` of every 7 consecutive days are open. Shifting by at least this
// span first rejects an unreachable target before any day-by-day iteration.
constexpr std::int64_t minimum_span(std::int64_t count, int per_week) noexcept
{
    const std::int64_t open = per_week < 1 ? 1 : (per_week > 7 ? 7 : per_week);
    return 7 * ((count - 1) / open) + (count - 1) % open + 1;
}

/// @p found, a calendar's next (@p direction 1) or previous (-1) business day from @p asked.
/// A custom calendar that answers with an invalid date or one on the wrong side of @p asked
/// would make the searches of the combined calendars loop or give wrong dates.
inline date checked_step(const date& asked, const date& found, int direction)
{
    DATETIME_CHECK_VALUE(
        !found.invalid() && (direction > 0 ? found.to_sys_days() >= asked.to_sys_days()
                                           : found.to_sys_days() <= asked.to_sys_days()),
        "A calendar returned a {} business day on the wrong side of the date asked",
        direction > 0 ? "next" : "previous");
    return found;
}
}  // namespace datetime::detail

#endif  // DATETIME_SRC_DATE_RANGE_H
