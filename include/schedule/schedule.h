// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_H
#define DATETIME_SCHEDULE_SCHEDULE_H

#include "day_count_fraction/day_count_fraction.h"
#include "schedule/calculation_period.h"
#include "schedule/calculation_period_convention.h"
#include "schedule/compounding_period.h"
#include "schedule/fx_reset_convention.h"
#include "schedule/payment_calculation_period.h"
#include "schedule/payment_convention.h"
#include "schedule/principal_exchange.h"
#include "schedule/principal_exchange_convention.h"
#include "schedule/rate_schedule.h"
#include "schedule/reset_convention.h"
#include "schedule/schedule_dates.h"
#include "tenor/tenor.h"

#include <cstddef>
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
    /// Reads its arguments during the call only and copies no convention. Throws
    /// std::invalid_argument for invalid terms, and for a stated date without the convention
    /// that reads it.
    /// @param day_count Null leaves every year fraction at zero.
    /// @param payment_rules Null generates accruals only. FX resets, principal exchanges and
    ///   compounding require payments.
    /// @param reset_rules Null for a leg without rate resets.
    /// @param fx_reset_rules Null for a leg whose notional has no FX reset.
    /// @param exchange_rules Null for a leg without principal exchanges.
    /// @param initial_notional_known A supplied initial notional needs no FX observation in the
    ///   first payment period; requires @p fx_reset_rules. The amount itself belongs to the caller,
    ///   as do currencies and the FX rate source.
    /// @param combine_equal_adjusted_periods Strata combinePeriodsIfNecessary: of two consecutive
    ///   boundaries that adjust to one date the earlier is dropped, so a period that adjusts to
    ///   nothing joins its neighbour, and a stated regular boundary dropped that way no longer
    ///   marks a stub. False rejects a collapsed adjusted period.
    /// @param stub_by_period_length Strata SchedulePeriod.isRegular: a period whose length is one
    ///   regular frequency step in both directions is not a stub. False makes a period a stated
    ///   regular boundary names a stub whatever its length.
    /// @param compounding Also generates the date-only compounding schedule.
    /// @param compounding_frequency Requires @p compounding; absent uses the accrual frequency.
    /// @param max_periods The most periods, resets or compounding periods to generate.
    DATETIME_API schedule(const calculation_period_convention& period_rules,
        const schedule_dates&                                  stated_dates,
        const day_count_fraction*                              day_count,
        const payment_convention*                              payment_rules,
        const reset_convention*                                reset_rules,
        const fx_reset_convention*                             fx_reset_rules,
        const principal_exchange_convention*                   exchange_rules,
        bool                                                   initial_notional_known,
        bool                                                   combine_equal_adjusted_periods,
        bool                                                   stub_by_period_length,
        bool                                                   compounding,
        const std::optional<tenor>&                            compounding_frequency,
        std::size_t                                            max_periods = 100000);

    DATETIME_NODISCARD DATETIME_API static std::vector<date> generate_unadjusted_dates(
        const calculation_period_convention& period_rules,
        const schedule_dates&                stated_dates,
        std::size_t                          max_periods = 100000);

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
    /// @throws std::invalid_argument if there is not one schedule per coupon, or a row has an
    ///   invalid date, an empty or reversed interval or a year fraction that is not finite.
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
