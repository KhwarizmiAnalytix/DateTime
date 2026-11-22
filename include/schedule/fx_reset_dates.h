/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#pragma once

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"

namespace datetime
{
/// FX-linked notionals reset once per payment period, independently of rate resets.
struct fx_reset_dates
{
    pay_relative_to_enum fixing_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    /// Null means no offset; supply the FX index's resolved offset explicitly.
    ptr_const<business_day_convention> fixing_days_offset_;
    /// Null means UNADJUSTED. Applied after the offset, using its own calendar.
    ptr_const<business_day_convention> fixing_dates_adjustments_;
    /// A supplied initial notional needs no FX observation in the first payment period.
    /// The amount itself belongs to the caller, as do currencies and the FX rate source.
    bool initial_notional_known_ = false;
};
}  // namespace datetime
