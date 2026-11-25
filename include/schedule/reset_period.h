/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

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
