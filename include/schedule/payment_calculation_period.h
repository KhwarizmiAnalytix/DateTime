// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_PAYMENT_CALCULATION_PERIOD_H
#define DATETIME_SCHEDULE_PAYMENT_CALCULATION_PERIOD_H

#include "date.h"

#include <cstddef>
#include <optional>

namespace datetime
{
struct payment_calculation_period
{
    std::size_t first_period_ = 0;
    std::size_t period_count_ = 0;
    date        payment_date_;
    /// FX observation for this payment's notional; absent without FX resets, or in
    /// the first payment when initial_notional_known_ is true.
    std::optional<date> fx_fixing_date_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_PAYMENT_CALCULATION_PERIOD_H
