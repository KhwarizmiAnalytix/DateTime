/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#ifndef DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_CONTEXT_H
#define DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_CONTEXT_H

#include "common/datetime_export.h"
#include "date.h"

#include <optional>
#include <utility>
#include <vector>

namespace datetime
{
/// Nominal coupon periods covering the accrual interval, in the same adjusted
/// or unadjusted date basis as the fraction inputs. Required by ACT/ACT ICMA.
struct DATETIME_EXPOSE day_count_context
{
    std::vector<std::pair<date, date>> reference_periods_;
    double                             coupons_per_year_ = 0.0;
    std::optional<date>                maturity_date_;
    std::optional<date>                coupon_end_date_;
};
}  // namespace datetime

#endif  // DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_CONTEXT_H
