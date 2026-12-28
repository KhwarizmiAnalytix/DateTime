// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_PARAMETERS_H
#define DATETIME_SCHEDULE_SCHEDULE_PARAMETERS_H

#include "calendar/calendar.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/calculation_period_convention.h"
#include "schedule/fx_reset_convention.h"
#include "schedule/payment_convention.h"
#include "schedule/principal_exchange_convention.h"
#include "schedule/reset_convention.h"
#include "schedule/schedule_dates.h"
#include "tenor/tenor.h"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace datetime
{
class schedule_parameters_builder;

/// Resolved FpML swap-leg terms, owned by value: the accrual rules and the trade's dates,
/// inherited, with the optional conventions. XML parsing and href resolution belong to the caller.
/// Construct one schedule per fixed or floating leg. A caller that already holds the conventions
/// can pass schedule_inputs instead, which copies none of them; the fields here have the same
/// meaning.
struct schedule_parameters : calculation_period_convention, schedule_dates
{
    DATETIME_NODISCARD DATETIME_API static schedule_parameters_builder builder();

    ptr_const<day_count_fraction>     day_count_fraction_;
    std::optional<payment_convention> payments_;
    std::optional<reset_convention>   resets_;
    std::size_t                       max_periods_ = 100000;
    /// Both optional extensions require payments_. Existing schedules are unchanged.
    std::optional<fx_reset_convention>           fx_resets_;
    std::optional<principal_exchange_convention> principal_exchanges_;
    /// Requires fx_resets_: the first notional is stated, so it needs no FX observation.
    bool initial_notional_known_ = false;
    /// Date-only compounding schedule; requires payments_ and a frequency.
    bool                 compounding_ = false;
    std::optional<tenor> compounding_frequency_;
    /// See schedule_inputs.
    bool combine_equal_adjusted_periods_ = false;
    /// See schedule_inputs.
    bool stub_by_period_length_ = false;
};

/// Fluent parameter assembly. Each setter replaces one field. create() returns
/// an independent value snapshot without consuming the builder; on an rvalue
/// (std::move(builder).create()) it moves the parameters out. Convention and
/// calendar pointers retain their existing shared ownership. Validation and date
/// generation occur when the parameters are passed to schedule.
class schedule_parameters_builder final
{
public:
    schedule_parameters_builder() = default;
    /// Start from an existing configuration without modifying it.
    DATETIME_API explicit schedule_parameters_builder(schedule_parameters parameters);

    schedule_parameters_builder& with_effective_date(adjustable_or_relative_date value)
    {
        parameters_.effective_date_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_termination_date(adjustable_or_relative_date value)
    {
        parameters_.termination_date_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_anchor_date(std::optional<date> value)
    {
        parameters_.anchor_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_calculation_period_frequency(std::optional<tenor> value)
    {
        parameters_.calculation_period_frequency_ = value;
        return *this;
    }

    schedule_parameters_builder& with_roll_convention(
        ptr_const<business_day_convention> roll_convention)
    {
        parameters_.roll_convention_ = std::move(roll_convention);
        return *this;
    }

    schedule_parameters_builder& with_stub_period_type(stub_period_type_enum value)
    {
        parameters_.stub_period_type_ = value;
        return *this;
    }

    schedule_parameters_builder& with_first_period_start_date(std::optional<date> value)
    {
        parameters_.first_period_start_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_first_regular_period_start_date(std::optional<date> value)
    {
        parameters_.first_regular_period_start_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_last_regular_period_end_date(std::optional<date> value)
    {
        parameters_.last_regular_period_end_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_calculation_period_dates_roll_convention(
        ptr_const<business_day_convention> roll_convention)
    {
        parameters_.calculation_period_dates_roll_convention_ = std::move(roll_convention);
        return *this;
    }

    schedule_parameters_builder& with_effective_date_roll_convention(
        ptr_const<business_day_convention> roll_convention)
    {
        parameters_.effective_date_roll_convention_ = std::move(roll_convention);
        return *this;
    }

    schedule_parameters_builder& with_termination_date_roll_convention(
        ptr_const<business_day_convention> roll_convention)
    {
        parameters_.termination_date_roll_convention_ = std::move(roll_convention);
        return *this;
    }

    schedule_parameters_builder& with_first_period_start_date_roll_convention(
        ptr_const<business_day_convention> roll_convention)
    {
        parameters_.first_period_start_date_roll_convention_ = std::move(roll_convention);
        return *this;
    }

    schedule_parameters_builder& with_day_count_fraction(ptr_const<day_count_fraction> value)
    {
        parameters_.day_count_fraction_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_use_adjusted_dates_for_day_count(bool value)
    {
        parameters_.use_adjusted_dates_for_day_count_ = value;
        return *this;
    }

    schedule_parameters_builder& with_payments(std::optional<payment_convention> value)
    {
        parameters_.payments_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_resets(std::optional<reset_convention> value)
    {
        parameters_.resets_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_max_periods(std::size_t value)
    {
        parameters_.max_periods_ = value;
        return *this;
    }

    schedule_parameters_builder& with_fx_resets(std::optional<fx_reset_convention> value)
    {
        parameters_.fx_resets_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_principal_exchanges(
        std::optional<principal_exchange_convention> value)
    {
        parameters_.principal_exchanges_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_initial_notional_known(bool value)
    {
        parameters_.initial_notional_known_ = value;
        return *this;
    }

    schedule_parameters_builder& with_first_payment_date(std::optional<date> value)
    {
        parameters_.first_payment_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_last_regular_payment_date(std::optional<date> value)
    {
        parameters_.last_regular_payment_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_payment_reference_dates(std::vector<date> value)
    {
        parameters_.payment_reference_dates_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_explicit_reset_dates(std::vector<date> value)
    {
        parameters_.explicit_reset_dates_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_initial_fixing_date(std::optional<date> value)
    {
        parameters_.initial_fixing_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_initial_exchange_date(std::optional<date> value)
    {
        parameters_.initial_exchange_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_final_exchange_date(std::optional<date> value)
    {
        parameters_.final_exchange_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_notional_change_dates(std::vector<date> value)
    {
        parameters_.notional_change_dates_ = std::move(value);
        return *this;
    }

    DATETIME_NODISCARD DATETIME_API schedule_parameters create() const&;
    DATETIME_NODISCARD DATETIME_API schedule_parameters create() &&;

    schedule_parameters_builder& with_reference_dates(
        std::map<std::string, adjustable_or_relative_date> value)
    {
        parameters_.reference_dates_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_explicit_unadjusted_dates(std::vector<date> value)
    {
        parameters_.explicit_unadjusted_dates_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_explicit_adjusted_dates(std::vector<date> value)
    {
        parameters_.explicit_adjusted_dates_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_compounding(bool value)
    {
        parameters_.compounding_ = value;
        return *this;
    }

    schedule_parameters_builder& with_compounding_frequency(std::optional<tenor> value)
    {
        parameters_.compounding_frequency_ = value;
        return *this;
    }

    schedule_parameters_builder& with_first_compounding_period_end_date(std::optional<date> value)
    {
        parameters_.first_compounding_period_end_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_day_count_context(std::optional<day_count_context> value)
    {
        parameters_.day_count_context_ = std::move(value);
        return *this;
    }
    schedule_parameters_builder& with_combine_equal_adjusted_periods(bool value)
    {
        parameters_.combine_equal_adjusted_periods_ = value;
        return *this;
    }
    schedule_parameters_builder& with_trade_date(std::optional<date> value)
    {
        parameters_.trade_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_value_date(std::optional<date> value)
    {
        parameters_.value_date_ = value;
        return *this;
    }

    schedule_parameters_builder& with_stub_by_period_length(bool value)
    {
        parameters_.stub_by_period_length_ = value;
        return *this;
    }

private:
    schedule_parameters parameters_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_SCHEDULE_PARAMETERS_H
