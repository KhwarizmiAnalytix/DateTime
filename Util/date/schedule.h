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

#include <algorithm>
#include <vector>

#include "UtilModule.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "common/wrapping_hints.h"
#include "date/business_day_convention_enum.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/day_count_convention_enum.h"
#include "date/schedule_parameters.h"
#include "date/stub.h"
#include "date/tenor.h"
#include "date/year_month_day.h"
#include "util/exception.h"

namespace quarisma
{
class business_day_convention;
class calendar;

class UTIL_VISIBILITY schedule
{
public:
    schedule(
        std::vector<datetime>&& accrual_dates,
        std::vector<datetime>&& payment_dates,
        std::vector<datetime>&& fixing_dates,
        std::vector<datetime>&& forcast_start_dates,
        std::vector<datetime>&& forcast_end_dates,
        std::vector<double>&&   dcf) noexcept
        : accrual_dates_(std::move(accrual_dates)),
          payment_dates_(std::move(payment_dates)),
          fixing_dates_(std::move(fixing_dates)),
          forcast_start_dates_(std::move(forcast_start_dates)),
          forcast_end_dates_(std::move(forcast_end_dates)),
          dcf_(std::move(dcf)) {};

    UTIL_API schedule(const ptr_const<schedule_parameters>& parameters, unsigned flag);

    UTIL_API static void generate_unadjusted_grid(
        std::vector<datetime>& output,
        const datetime&        from,
        const datetime&        to,
        const tenor&           period) noexcept;

    UTIL_API static void generate_unadjusted_grid(
        std::vector<datetime>& output,
        const datetime&        from,
        const datetime&        to,
        business_day_imm_enum  period) noexcept;

    UTIL_API static void adjust_grid(
        std::vector<datetime>&         output,
        const business_day_convention& adjustment,
        accrual_convention_enum        accrual_convention) noexcept;

    UTIL_API static void generate_payement_grid(
        std::vector<datetime>&         output,
        const std::vector<datetime>&   adjusted_grid,
        const business_day_convention& payement_adjustment,
        const tenor&                   payment_delay,
        bool                           pay_in_advance) noexcept;

    QUARISMA_NODISCARD const std::vector<datetime>& accrual_dates() const noexcept
    {
        return accrual_dates_;
    };
    QUARISMA_NODISCARD const std::vector<datetime>& payment_dates() const noexcept
    {
        return payment_dates_;
    };
    QUARISMA_NODISCARD const std::vector<datetime>& fixing_dates() const noexcept
    {
        return fixing_dates_;
    };
    QUARISMA_NODISCARD const std::vector<datetime>& forcast_start_dates() const noexcept
    {
        return forcast_start_dates_;
    };
    QUARISMA_NODISCARD const std::vector<datetime>& forcast_end_dates() const noexcept
    {
        return forcast_end_dates_;
    };
    QUARISMA_NODISCARD const std::vector<double>& day_count_fractions() const noexcept
    {
        return dcf_;
    };

private:
    // Default constructor for serialization
    schedule() = default;

    // Initialize method for serialization
    void initialize() {}

    std::vector<datetime> accrual_dates_;
    std::vector<datetime> payment_dates_;
    std::vector<datetime> fixing_dates_;
    std::vector<datetime> forcast_start_dates_;
    std::vector<datetime> forcast_end_dates_;
    std::vector<double>   dcf_;

    // Serialization support
    QUARISMA_SERIALIZATION_EXPORT(
        UTIL_API,
        schedule,
        accrual_dates_,
        payment_dates_,
        fixing_dates_,
        forcast_start_dates_,
        forcast_end_dates_,
        dcf_);
};
}  // namespace quarisma
