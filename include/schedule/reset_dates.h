/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#pragma once

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"

namespace datetime
{
/// One reset per calculation period. Daily averaging and reset subperiods are
/// deliberately separate from this vanilla fixed/IBOR swap schedule API.
struct reset_dates
{
    pay_relative_to_enum reset_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> reset_dates_adjustments_;
    /// Null means no offset. Use business_day_convention_shift for a business-day shift.
    ptr_const<business_day_convention> fixing_dates_;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> fixing_dates_adjustments_;
};
}  // namespace datetime
