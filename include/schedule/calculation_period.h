// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_CALCULATION_PERIOD_H
#define DATETIME_SCHEDULE_CALCULATION_PERIOD_H

#include "date.h"
#include "schedule/reset_period.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace datetime
{
struct calculation_period
{
    date                       unadjusted_start_date_;
    date                       unadjusted_end_date_;
    date                       adjusted_start_date_;
    date                       adjusted_end_date_;
    double                     year_fraction_ = 0.0;
    std::optional<std::size_t> payment_index_;
    std::optional<date>        reset_date_;
    std::optional<date>        fixing_date_;
    /// Complete observation schedule; the singular fields above retain its first observation.
    std::vector<reset_period> reset_periods_;
    std::optional<date>       fx_reset_date_;
    std::optional<date>       fx_fixing_date_;
    bool                      is_stub_ = false;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_CALCULATION_PERIOD_H
