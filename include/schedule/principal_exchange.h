// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_H
#define DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_H

#include "date.h"
#include "schedule/schedule_enums.h"

#include <cstddef>
#include <optional>

namespace datetime
{
/// A principal movement linked to a payment period's notional. INITIAL and
/// INTERMEDIATE_RESET run opposite to the leg's pay/receive direction;
/// INTERMEDIATE_RETURN and FINAL run with it. Amounts, currencies and netting
/// belong to the caller.
struct principal_exchange
{
    principal_exchange_type_enum type_          = principal_exchange_type_enum::INITIAL;
    std::size_t                  payment_index_ = 0;
    date                         payment_date_;
    std::optional<date>          fx_fixing_date_;
    /// Calculation-period notional, when FX resets or amortization occur between payments.
    std::optional<std::size_t> calculation_period_index_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_PRINCIPAL_EXCHANGE_H
