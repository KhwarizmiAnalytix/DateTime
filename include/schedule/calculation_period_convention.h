// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_CALCULATION_PERIOD_CONVENTION_H
#define DATETIME_SCHEDULE_CALCULATION_PERIOD_CONVENTION_H

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"
#include "tenor/tenor.h"

#include <optional>

namespace datetime
{
/// Static accrual rules of a leg (FpML calculationPeriodDates without its dates), shared by every
/// trade that follows one market convention. The dates of a trade belong to schedule_dates.
struct calculation_period_convention
{
    /// Unspecified means FpML frequency T (one calculation period).
    std::optional<tenor> calculation_period_frequency_;
    /// Null means no rolling (NONE). Use business_day_convention::from_string for EOM, IMM, etc.
    ptr_const<business_day_convention> roll_convention_;
    stub_period_type_enum              stub_period_type_ = stub_period_type_enum::NONE;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> calculation_period_dates_adjustments_;
    /// Null means not set (falls back to calculation_period_dates_adjustments_).
    ptr_const<business_day_convention> effective_date_adjustments_;
    /// Null means not set.
    ptr_const<business_day_convention> termination_date_adjustments_;
    /// Null means not set (overrides effective_date_adjustments_ when first_period_start_date_ is
    /// set).
    ptr_const<business_day_convention> first_period_start_date_adjustments_;
    /// Count days between the adjusted boundaries if true, the unadjusted ones if false.
    bool use_adjusted_dates_for_day_count_ = true;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_CALCULATION_PERIOD_CONVENTION_H
