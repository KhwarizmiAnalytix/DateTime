// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_SCHEDULE_SCHEDULE_DETAIL_H
#define DATETIME_SRC_SCHEDULE_SCHEDULE_DETAIL_H

#include "schedule/schedule.h"

#include "src/date_range.h"

#include <utility>

namespace datetime::schedule_detail
{
/// A midnight in the supported range: the same test as a civil-date round trip.
inline bool valid(const date& value) noexcept
{
    const auto day = value.to_sys_days();
    return day >= detail::first_day && day <= detail::last_day && date(day) == value;
}

/// The payment or reset rule @p stated_roll_convention, else the accrual rule. A stated NONE is not
/// null and so is kept.
inline const business_day_convention* inherited_roll_convention(
    const ptr_const<business_day_convention>& stated_roll_convention,
    const calculation_period_convention&      period_rules)
{
    return stated_roll_convention ? stated_roll_convention.get()
                                  : period_rules.calculation_period_dates_roll_convention_.get();
}

/// The stub type in force: stated regular boundaries already place the stubs, so they win over it.
inline stub_period_type_enum stub_period_type(
    const calculation_period_convention& period_rules, const schedule_dates& stated_dates)
{
    return stated_dates.first_regular_period_start_date_ ||
                   stated_dates.last_regular_period_end_date_
               ? stub_period_type_enum::NONE
               : period_rules.stub_period_type_;
}

/// One unadjusted grid between resolved dates. The accruals, payments, resets and compounding
/// periods each have their own; frequency_ and roll_convention_ are borrowed for the call.
struct grid_terms
{
    date                           start_;
    date                           end_;
    std::optional<date>            regular_start_;
    std::optional<date>            regular_end_;
    const tenor*                   frequency_       = nullptr;
    const business_day_convention* roll_convention_ = nullptr;
    stub_period_type_enum          stub_            = stub_period_type_enum::NONE;
    std::size_t                    max_periods_     = 0;
};
/// Throws std::invalid_argument for terms that do not give an ordered grid.
std::vector<date> generate_grid(const grid_terms& terms);

std::pair<date, date> resolve_endpoints(
    const calculation_period_convention& period_rules, const schedule_dates& stated_dates);
double year_fraction(const day_count_fraction& counter,
    const calculation_period_convention&       period_rules,
    const schedule_dates&                      stated_dates,
    std::size_t                                max_periods,
    const std::optional<tenor>&                step,
    const calculation_period&                  period,
    bool                                       initial,
    const date&                                maturity);
/// The accruals of each payment, as {first, count} in @p periods. @p dates are the boundaries the
/// terms generate and @p kept the index in @p periods' boundaries that each one became when equal
/// adjusted dates were combined; empty when none were.
std::vector<std::pair<std::size_t, std::size_t>> payment_groups(const payment_convention& payment,
    const calculation_period_convention&   period_rules,
    const schedule_dates&                  stated_dates,
    std::size_t                            max_periods,
    const std::vector<date>&               dates,
    const std::vector<std::size_t>&        kept,
    const std::vector<calculation_period>& periods);
void                                             build_resets(const reset_convention& reset,
                                                bool                                  has_payments,
                                                const calculation_period_convention&  period_rules,
                                                const schedule_dates&                 stated_dates,
                                                std::size_t                           max_periods,
                                                std::vector<calculation_period>&      periods);
/// The rate cut-off and FX fixing of each period; a null rule leaves its part alone.
void                            finish_observations(const reset_convention* reset_rules,
                               const fx_reset_convention*                   fx_reset_rules,
                               bool                                         initial_notional_known,
                               std::vector<calculation_period>&             periods,
                               std::vector<payment_calculation_period>&     payments);
std::vector<principal_exchange> build_principal(const principal_exchange_convention& terms,
    const fx_reset_convention*                                                       fx_reset_rules,
    const schedule_dates&                                                            stated_dates,
    const std::vector<calculation_period>&                                           periods,
    const std::vector<payment_calculation_period>&                                   payments);
/// Without @p compounding_frequency the accrual frequency applies.
std::vector<compounding_period> build_compounding(const std::optional<tenor>& compounding_frequency,
    const day_count_fraction*                                                 day_count,
    const calculation_period_convention&                                      period_rules,
    const schedule_dates&                                                     stated_dates,
    std::size_t                                                               max_periods,
    const std::vector<calculation_period>&                                    periods,
    const std::vector<payment_calculation_period>&                            payments);
}  // namespace datetime::schedule_detail

#endif  // DATETIME_SRC_SCHEDULE_SCHEDULE_DETAIL_H
