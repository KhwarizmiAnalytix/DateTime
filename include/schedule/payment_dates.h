/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#pragma once

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"
#include "tenor.h"

#include <optional>

namespace datetime
{
struct payment_dates
{
    /// Unspecified means the calculation frequency. A coarser frequency must be
    /// an integral multiple, with no accrual stubs or incomplete payment groups.
    std::optional<tenor> payment_frequency_;
    /// FpML paymentFrequency T: one payment covering the entire leg.
    bool                 term_            = false;
    pay_relative_to_enum pay_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    /// Null means no offset. Use business_day_convention_shift for a business-day shift.
    ptr_const<business_day_convention> payment_days_offset_;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> payment_dates_adjustments_;
};
}  // namespace datetime
