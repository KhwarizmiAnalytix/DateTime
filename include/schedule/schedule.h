// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_H
#define DATETIME_SCHEDULE_SCHEDULE_H

#include "schedule/calculation_period.h"
#include "schedule/compounding_period.h"
#include "schedule/payment_calculation_period.h"
#include "schedule/principal_exchange.h"
#include "schedule/schedule_parameters.h"

#include <vector>

namespace datetime
{
/// Generates unadjusted rolls first, then independently adjusts accrual,
/// payment and reset dates. Invalid terms and collapsed adjusted accruals throw.
class schedule final
{
public:
    DATETIME_API explicit schedule(const schedule_parameters& parameters);

    DATETIME_NODISCARD DATETIME_API static std::vector<date> generate_unadjusted_dates(
        const schedule_parameters& parameters);

    const std::vector<date>& unadjusted_dates() const noexcept { return unadjusted_dates_; }
    const std::vector<date>& adjusted_dates() const noexcept { return adjusted_dates_; }
    const std::vector<calculation_period>&         periods() const noexcept { return periods_; }
    const std::vector<payment_calculation_period>& payments() const noexcept { return payments_; }
    const std::vector<principal_exchange>&         principal_exchanges() const noexcept
    {
        return principal_exchanges_;
    }
    const std::vector<compounding_period>& compounding_periods() const noexcept
    {
        return compounding_periods_;
    }

private:
    std::vector<date>                       unadjusted_dates_;
    std::vector<date>                       adjusted_dates_;
    std::vector<calculation_period>         periods_;
    std::vector<payment_calculation_period> payments_;
    std::vector<principal_exchange>         principal_exchanges_;
    std::vector<compounding_period>         compounding_periods_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_SCHEDULE_H
