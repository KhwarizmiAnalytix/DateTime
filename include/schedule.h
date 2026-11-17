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

#include <algorithm>
#include <vector>

#include "common/datetime_export.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "datetime.h"
#include "datetime_enums.h"
#include "day_count_convention_enum.h"
#include "schedule_parameters.h"
#include "stub.h"
#include "tenor.h"
#include "year_month_day.h"

namespace datetime
{
class business_day_convention;
class calendar;

class DATETIME_VISIBILITY schedule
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

    DATETIME_API schedule(const ptr_const<schedule_parameters>& parameters, unsigned flag);

    DATETIME_API static void generate_unadjusted_grid(std::vector<datetime>& output,
        const datetime&                                                      from,
        const datetime&                                                      to,
        const tenor&                                                         period);

    DATETIME_API static void generate_unadjusted_grid(std::vector<datetime>& output,
        const datetime&                                                      from,
        const datetime&                                                      to,
        business_day_imm_enum                                                period);

    DATETIME_API static void adjust_grid(std::vector<datetime>& output,
        const business_day_convention&                          adjustment,
        accrual_convention_enum                                 accrual_convention);

    DATETIME_API static void generate_payement_grid(std::vector<datetime>& output,
        const std::vector<datetime>&                                       adjusted_grid,
        const business_day_convention&                                     payement_adjustment,
        const tenor&                                                       payment_delay,
        bool                                                               pay_in_advance);

    DATETIME_NODISCARD const std::vector<datetime>& accrual_dates() const noexcept
    {
        return accrual_dates_;
    };
    DATETIME_NODISCARD const std::vector<datetime>& payment_dates() const noexcept
    {
        return payment_dates_;
    };
    DATETIME_NODISCARD const std::vector<datetime>& fixing_dates() const noexcept
    {
        return fixing_dates_;
    };
    DATETIME_NODISCARD const std::vector<datetime>& forcast_start_dates() const noexcept
    {
        return forcast_start_dates_;
    };
    DATETIME_NODISCARD const std::vector<datetime>& forcast_end_dates() const noexcept
    {
        return forcast_end_dates_;
    };
    DATETIME_NODISCARD const std::vector<double>& day_count_fractions() const noexcept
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
};
}  // namespace datetime
