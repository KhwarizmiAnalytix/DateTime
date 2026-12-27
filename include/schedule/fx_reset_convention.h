// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_FX_RESET_CONVENTION_H
#define DATETIME_SCHEDULE_FX_RESET_CONVENTION_H

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"

namespace datetime
{
/// FX-linked notionals reset once per payment period, independently of rate resets.
struct fx_reset_convention
{
    pay_relative_to_enum fixing_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    /// The FX index's resolved offset followed by its date adjustment (each with its
    /// own calendar), as one convention (business_day_convention_sequence::compose).
    /// Null means no offset and UNADJUSTED.
    ptr_const<business_day_convention> fixing_days_offset_;
    /// A supplied initial notional needs no FX observation in the first payment period.
    /// The amount itself belongs to the caller, as do currencies and the FX rate source.
    bool initial_notional_known_ = false;
    /// PAYMENT_PERIOD preserves the original API; FpML calculation-period notionals
    /// can reset independently of payment grouping with CALCULATION_PERIOD.
    fx_reset_frequency_enum frequency_ = fx_reset_frequency_enum::PAYMENT_PERIOD;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_FX_RESET_CONVENTION_H
