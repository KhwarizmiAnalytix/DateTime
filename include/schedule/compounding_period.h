/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#ifndef DATETIME_SCHEDULE_COMPOUNDING_PERIOD_H
#define DATETIME_SCHEDULE_COMPOUNDING_PERIOD_H

#include "date.h"

#include <cstddef>

namespace datetime
{
/// Date/weight input to caller-owned compounding calculations.
struct compounding_period
{
    date        unadjusted_start_date_;
    date        unadjusted_end_date_;
    date        adjusted_start_date_;
    date        adjusted_end_date_;
    std::size_t payment_index_ = 0;
    double      year_fraction_ = 0.0;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_COMPOUNDING_PERIOD_H
