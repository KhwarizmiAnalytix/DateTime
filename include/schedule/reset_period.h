// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RESET_PERIOD_H
#define DATETIME_SCHEDULE_RESET_PERIOD_H

#include "date.h"

namespace datetime
{
/// An observation and the interval over which its rate applies. Cut-offs repeat
/// fixing_date_ without removing reset dates or changing interval weights.
struct reset_period
{
    date start_date_;
    date end_date_;
    date reset_date_;
    date fixing_date_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RESET_PERIOD_H
