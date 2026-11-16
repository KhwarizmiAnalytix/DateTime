/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#pragma once

#include "UtilModule.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "date/datetime_enums.h"
#include "date/day_count_convention_enum.h"

namespace quarisma
{
class calendar;
class datetime;
}  // namespace quarisma

namespace quarisma
{

class day_count_convention final
{
public:
    UTIL_API day_count_convention(
        quarisma::day_count_convention_enum type         = day_count_convention_enum::ACT_365,
        ptr_const<calendar>               holiday_list = nullptr);

    ~day_count_convention() = default;

    UTIL_API double fraction(const quarisma::datetime& start, const quarisma::datetime& end) const;

    const ptr_const<calendar>& holiday_list() const { return calendar_; };

private:
    UTIL_API void validate() const;

    UTIL_API void initialize();

    double days_between_dates(const datetime& start_date, const datetime& end_date) const;

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, day_count_convention, type_, calendar_);

    day_count_convention_enum type_;
    ptr_const<calendar>       calendar_ = nullptr;

    double denominator_;
};
}  // namespace quarisma
