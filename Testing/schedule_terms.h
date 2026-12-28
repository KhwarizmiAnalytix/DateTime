// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TESTING_SCHEDULE_TERMS_H
#define DATETIME_TESTING_SCHEDULE_TERMS_H

#include "schedule/schedule.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace datetime::testing
{
/// The arguments of schedule's constructor, for tests that change one of them at a time.
struct schedule_terms : calculation_period_convention, schedule_dates
{
    ptr_const<day_count_fraction>                day_count_fraction_;
    std::optional<payment_convention>            payments_;
    std::optional<reset_convention>              resets_;
    std::optional<fx_reset_convention>           fx_resets_;
    std::optional<principal_exchange_convention> principal_exchanges_;
    bool                                         initial_notional_known_         = false;
    bool                                         combine_equal_adjusted_periods_ = false;
    bool                                         stub_by_period_length_          = false;
    bool                                         compounding_                    = false;
    std::optional<tenor>                         compounding_frequency_;
    std::size_t                                  max_periods_ = 100000;
};

inline schedule make_schedule(const schedule_terms& terms)
{
    const auto part = [](const auto& rules) { return rules ? &*rules : nullptr; };
    return schedule(terms,
        terms,
        terms.day_count_fraction_.get(),
        part(terms.payments_),
        part(terms.resets_),
        part(terms.fx_resets_),
        part(terms.principal_exchanges_),
        terms.initial_notional_known_,
        terms.combine_equal_adjusted_periods_,
        terms.stub_by_period_length_,
        terms.compounding_,
        terms.compounding_frequency_,
        terms.max_periods_);
}
}  // namespace datetime::testing

#endif  // DATETIME_TESTING_SCHEDULE_TERMS_H
