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
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#pragma once

#include "common/datetime_export.h"
#include "datetime_enums.h"
#include "day_count_convention_enum.h"

namespace datetime
{
class calendar;
class datetime;
}  // namespace datetime

namespace datetime
{

class day_count_convention final
{
public:
    DATETIME_API day_count_convention(
        day_count_convention_enum type         = day_count_convention_enum::ACT_365,
        ptr_const<calendar>               holiday_list = nullptr);

    ~day_count_convention() = default;

    DATETIME_API double fraction(const datetime& start, const datetime& end) const;

    const ptr_const<calendar>& holiday_list() const { return calendar_; };

private:
    DATETIME_API void validate() const;

    DATETIME_API void initialize();

    double days_between_dates(const datetime& start_date, const datetime& end_date) const;


    day_count_convention_enum type_;
    ptr_const<calendar>       calendar_ = nullptr;

    double denominator_;
};
}  // namespace datetime
