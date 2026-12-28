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
    /// FpML rollConvention: places the regular dates, which the other rules then adjust.
    /// Null means no rolling (NONE). Use business_day_convention::from_string for EOM, IMM, etc.
    ptr_const<business_day_convention> roll_convention_;
    /// Where an irregular remainder goes. Ignored when schedule_dates states a regular boundary,
    /// which already places the stubs.
    stub_period_type_enum stub_period_type_ = stub_period_type_enum::NONE;
    /// FpML calculationPeriodDatesAdjustments. Null means UNADJUSTED. Every endpoint, payment and
    /// reset adjustment left null inherits it.
    ptr_const<business_day_convention> calculation_period_dates_roll_convention_;
    /// FpML effectiveDate/dateAdjustments. Null means not set (falls back to
    /// calculation_period_dates_roll_convention_).
    ptr_const<business_day_convention> effective_date_roll_convention_;
    /// FpML terminationDate/dateAdjustments. Null means not set.
    ptr_const<business_day_convention> termination_date_roll_convention_;
    /// FpML firstPeriodStartDate/dateAdjustments. Null means not set (overrides
    /// effective_date_roll_convention_ when first_period_start_date_ is set).
    ptr_const<business_day_convention> first_period_start_date_roll_convention_;
    /// Count days between the adjusted boundaries if true, the unadjusted ones if false.
    bool use_adjusted_dates_for_day_count_ = true;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_CALCULATION_PERIOD_CONVENTION_H
