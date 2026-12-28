// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_CONVENTION_H
#define DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_CONVENTION_H

#include "business_day_convention/business_day_convention.h"

namespace datetime
{
/// Which principal movements a leg makes and the rules that date them. Stated exchange dates and
/// notional-change dates are in schedule_dates.
struct principal_exchange_convention
{
    bool initial_exchange_      = false;
    bool intermediate_exchange_ = false;
    bool final_exchange_        = false;
    /// FpML varyingNotionalInterimExchangePaymentDates. Interim exchanges default to the preceding
    /// coupon payment date (Strata). Resolve an FpML interim-exchange offset relative to that date
    /// here. Each *_roll_convention_ is an offset followed by its date adjustment, as one
    /// convention (business_day_convention_sequence::compose); null is identity.
    ptr_const<business_day_convention> intermediate_exchange_roll_convention_;
    ptr_const<business_day_convention> initial_exchange_roll_convention_;
    ptr_const<business_day_convention> final_exchange_roll_convention_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_CONVENTION_H
