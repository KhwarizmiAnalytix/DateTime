/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#pragma once

#include "business_day_convention/business_day_convention.h"

namespace datetime
{
struct principal_exchange_dates
{
    bool initial_exchange_      = false;
    bool intermediate_exchange_ = false;
    bool final_exchange_        = false;
    /// Interim exchanges default to the preceding coupon payment date (Strata).
    /// Resolve an FpML interim-exchange offset relative to that date here.
    ptr_const<business_day_convention> intermediate_exchange_days_offset_;
    ptr_const<business_day_convention> intermediate_exchange_dates_adjustments_;
};
}  // namespace datetime
