// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_INPUTS_H
#define DATETIME_SCHEDULE_SCHEDULE_INPUTS_H

#include "day_count_fraction/day_count_fraction.h"
#include "schedule/calculation_period_convention.h"
#include "schedule/fx_reset_convention.h"
#include "schedule/payment_convention.h"
#include "schedule/principal_exchange_convention.h"
#include "schedule/reset_convention.h"
#include "schedule/schedule_dates.h"
#include "tenor/tenor.h"

#include <cstddef>
#include <optional>

namespace datetime
{
/// What schedule reads: the conventions and the trade's dates, wherever the caller keeps them, so
/// no convention is copied. It borrows every part and owns none, so build it in the call to
/// schedule and never store or return it. schedule_parameters is the owning form.
struct schedule_inputs
{
    const calculation_period_convention& periods_;
    const schedule_dates&                dates_;
    /// Null leaves every year fraction at zero.
    const day_count_fraction* day_count_fraction_ = nullptr;
    /// Null generates accruals only. FX resets and principal exchanges require payments.
    const payment_convention*            payments_            = nullptr;
    const reset_convention*              resets_              = nullptr;
    const fx_reset_convention*           fx_resets_           = nullptr;
    const principal_exchange_convention* principal_exchanges_ = nullptr;
    /// A supplied initial notional needs no FX observation in the first payment period.
    /// The amount itself belongs to the caller, as do currencies and the FX rate source.
    bool initial_notional_known_ = false;
    /// Strata combinePeriodsIfNecessary: of two consecutive boundaries that adjust to one date
    /// the earlier is dropped, so a period that adjusts to nothing joins its neighbour, and a
    /// stated regular boundary dropped that way no longer marks a stub. Off by default: a
    /// collapsed adjusted period is rejected.
    bool combine_equal_adjusted_periods_ = false;
    /// Strata SchedulePeriod.isRegular: a period whose length is one regular frequency step in
    /// both directions is not a stub. Off by default: a period a stated regular boundary names
    /// is a stub whatever its length.
    bool stub_by_period_length_ = false;
    /// Date-only compounding schedule; requires payments_ and a frequency.
    bool                 compounding_ = false;
    std::optional<tenor> compounding_frequency_;
    std::size_t          max_periods_ = 100000;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_SCHEDULE_INPUTS_H
