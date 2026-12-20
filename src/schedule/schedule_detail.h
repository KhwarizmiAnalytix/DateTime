// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_SCHEDULE_SCHEDULE_DETAIL_H
#define DATETIME_SRC_SCHEDULE_SCHEDULE_DETAIL_H

#include "schedule/schedule.h"

#include <utility>

namespace datetime::schedule_detail
{
std::pair<date, date> resolve_endpoints(const schedule_parameters& parameters);
double                year_fraction(const schedule_parameters& parameters,
                   const calculation_period&                   period,
                   bool                                        initial,
                   const date&                                 maturity);
std::vector<std::pair<std::size_t, std::size_t>> payment_groups(
    const schedule_parameters&             parameters,
    const std::vector<date>&               dates,
    const std::vector<calculation_period>& periods);
void build_resets(const schedule_parameters& parameters, std::vector<calculation_period>& periods);
void finish_observations(const schedule_parameters& parameters,
    std::vector<calculation_period>&                periods,
    std::vector<payment_calculation_period>&        payments);
std::vector<principal_exchange> build_principal(const schedule_parameters& parameters,
    const std::vector<calculation_period>&                                 periods,
    const std::vector<payment_calculation_period>&                         payments);
std::vector<compounding_period> build_compounding(const schedule_parameters& parameters,
    const std::vector<calculation_period>&                                   periods,
    const std::vector<payment_calculation_period>&                           payments);
}  // namespace datetime::schedule_detail

#endif  // DATETIME_SRC_SCHEDULE_SCHEDULE_DETAIL_H
