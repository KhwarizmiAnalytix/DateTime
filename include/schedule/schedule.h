// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_H
#define DATETIME_SCHEDULE_SCHEDULE_H

#include "schedule/calculation_period.h"
#include "schedule/compounding_period.h"
#include "schedule/payment_calculation_period.h"
#include "schedule/principal_exchange.h"
#include "schedule/rate_schedule.h"
#include "schedule/schedule_inputs.h"
#include "schedule/schedule_parameters.h"

#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace datetime
{
/// Generates unadjusted rolls first, then independently adjusts accrual,
/// payment and reset dates. Invalid terms and collapsed adjusted accruals throw.
class schedule final
{
public:
    /// Reads @p inputs during the call only. Throws std::invalid_argument for invalid terms.
    DATETIME_API explicit schedule(const schedule_inputs& inputs);
    DATETIME_API explicit schedule(const schedule_parameters& parameters);

    DATETIME_NODISCARD DATETIME_API static std::vector<date> generate_unadjusted_dates(
        const schedule_inputs& inputs);
    DATETIME_NODISCARD DATETIME_API static std::vector<date> generate_unadjusted_dates(
        const schedule_parameters& parameters);

    /// The boundaries of periods(): each start, then the last end. Built on every call.
    DATETIME_NODISCARD DATETIME_API std::vector<date> unadjusted_dates() const;
    DATETIME_NODISCARD DATETIME_API std::vector<date> adjusted_dates() const;
    const std::vector<calculation_period>&            periods() const noexcept { return periods_; }
    /// One coupon accrual per calculation period. A payment may group several.
    const std::vector<calculation_period>& coupon_periods() const noexcept { return periods_; }
    std::span<const calculation_period>    coupon_periods(std::size_t payment) const
    {
        const auto& group = payments_.at(payment);
        return std::span(periods_).subspan(group.first_period_, group.period_count_);
    }

    /// Complete a generated schedule with one benchmark schedule per coupon.
    /// The caller resolves the benchmark on its captured index calendars.
    DATETIME_NODISCARD DATETIME_API schedule with_rate_periods(std::vector<rate_schedule> rates) &&;
    /// The immutable observations of one coupon, also usable by detached pricing requests.
    const rate_schedule& coupon_rates(std::size_t payment, std::size_t accrual) const
    {
        const auto& group = payments_.at(payment);
        if (accrual >= group.period_count_)
        {
            throw std::out_of_range("Accrual outside the scheduled payment");
        }
        return rates_.at(group.first_period_ + accrual);
    }
    std::span<const rate_period> rate_periods(std::size_t coupon) const
    {
        return rates_.at(coupon).periods();
    }

    std::optional<date> trade_date() const noexcept { return trade_date_; }
    std::optional<date> value_date() const noexcept { return value_date_; }

    const std::vector<payment_calculation_period>& payments() const noexcept { return payments_; }
    const std::vector<principal_exchange>&         principal_exchanges() const noexcept
    {
        return principal_exchanges_;
    }
    const std::vector<compounding_period>& compounding_periods() const noexcept
    {
        return compounding_periods_;
    }

private:
    std::optional<date>             trade_date_;
    std::optional<date>             value_date_;
    std::vector<calculation_period> periods_;
    /// Resolved benchmark dates, one entry per element of periods_ in the same order.
    /// An entry is empty for a fixed or known amount, and until with_rate_periods().
    std::vector<rate_schedule>              rates_;
    std::vector<payment_calculation_period> payments_;
    std::vector<principal_exchange>         principal_exchanges_;
    std::vector<compounding_period>         compounding_periods_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_SCHEDULE_H
