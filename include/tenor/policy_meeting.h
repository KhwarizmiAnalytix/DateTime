// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_POLICY_MEETING_H
#define DATETIME_TENOR_POLICY_MEETING_H

#include "calendar/calendar_dates.h"

namespace datetime
{
/// The n-th central bank policy meeting after a reference date.
///
/// This is the `POLICY_MEETING` alternative of `market_tenor`. Meeting dates are not
/// computed; they come from a `calendar_dates` schedule supplied by the caller.
struct policy_meeting
{
    int bank_;   ///< 1-based central bank index (see the central bank list in policy_banks.h).
    int count_;  ///< Which meeting to select, counted from the reference date.

    /// Date of the `count_`-th meeting after `reference`.
    /// @param reference     Date from which meetings are counted.
    /// @param schedule_bank Bank that `decisions` belongs to; must equal `bank_`.
    /// @param decisions     Meeting schedule for that bank.
    /// @throws std::invalid_argument if `bank_` is out of range or `schedule_bank` differs
    ///         from `bank_`.
    DATETIME_API date resolve(
        const date& reference, int schedule_bank, const calendar_dates& decisions) const;

    /// Equal when bank and meeting count match.
    bool operator==(const policy_meeting&) const = default;
};
}  // namespace datetime

#endif  // DATETIME_TENOR_POLICY_MEETING_H
