// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RATE_PERIOD_H
#define DATETIME_SCHEDULE_RATE_PERIOD_H

#include "date.h"

namespace datetime
{
/// One benchmark observation. Its projection interval can differ from the
/// coupon accrual and, for lookback or lockout, from its daily weight interval.
struct rate_period
{
    date   fixing_date_;
    date   publication_date_;
    date   start_date_;
    date   end_date_;
    double year_fraction_ = 0;
    date   effective_date_;
    date   maturity_date_;
    double fixing_year_fraction_ = 0;

    bool operator==(const rate_period&) const = default;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RATE_PERIOD_H
