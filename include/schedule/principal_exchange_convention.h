// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_CONVENTION_H
#define DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_CONVENTION_H

#include "business_day_convention/business_day_convention.h"

#include <optional>
#include <vector>

namespace datetime
{
struct principal_exchange_convention
{
    bool initial_exchange_      = false;
    bool intermediate_exchange_ = false;
    bool final_exchange_        = false;
    /// Interim exchanges default to the preceding coupon payment date (Strata).
    /// Resolve an FpML interim-exchange offset relative to that date here.
    /// Each *_days_offset_ is an offset followed by its date adjustment, as one
    /// convention (business_day_convention_sequence::compose); null is identity.
    ptr_const<business_day_convention> intermediate_exchange_days_offset_;
    /// Resolved overrides; otherwise the original initial/final anchors are used.
    std::optional<date>                initial_exchange_date_;
    std::optional<date>                final_exchange_date_;
    ptr_const<business_day_convention> initial_exchange_days_offset_;
    ptr_const<business_day_convention> final_exchange_days_offset_;
    /// Non-FX notional-change dates. Emit paired return/reset events at these
    /// adjusted calculation boundaries; amounts and netting belong to the caller.
    std::vector<date> notional_change_dates_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_CONVENTION_H
