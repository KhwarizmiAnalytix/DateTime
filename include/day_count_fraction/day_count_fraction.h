/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@date.co.uk
 * Website: https://www.date.co.uk
 */

#ifndef DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_H
#define DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_H

#include "common/datetime_export.h"
#include "day_count_fraction/day_count_context.h"
#include "day_count_fraction/day_count_fraction_enum.h"

namespace datetime
{
class calendar;
class date;
}  // namespace datetime

namespace datetime
{

class DATETIME_EXPOSE day_count_fraction final
{
public:
    DATETIME_API day_count_fraction(day_count_fraction_enum type = day_count_fraction_enum::ACT_365,
        ptr_const<calendar>                                 holiday_list = nullptr);

    ~day_count_fraction() = default;

    DATETIME_EXCEL("DT.YEARFRAC")
    DATETIME_API double fraction(const date& start, const date& end) const;
    DATETIME_API double fraction(
        const date& start, const date& end, const day_count_context& context) const;

    DATETIME_PROPERTY day_count_fraction_enum type() const noexcept { return type_; }

    DATETIME_HIDE const ptr_const<calendar>& holiday_list() const { return calendar_; };

private:
    DATETIME_API void validate() const;

    DATETIME_API void initialize();

    double days_between_dates(const date& start_date, const date& end_date) const;

    day_count_fraction_enum type_;
    ptr_const<calendar>     calendar_ = nullptr;

    double denominator_;
};
}  // namespace datetime

#endif  // DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_H
