// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_PARAMETERS_H
#define DATETIME_SCHEDULE_SCHEDULE_PARAMETERS_H

#include "calendar/calendar.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/fx_reset_convention.h"
#include "schedule/payment_convention.h"
#include "schedule/principal_exchange_convention.h"
#include "schedule/relative_date_convention.h"
#include "schedule/reset_convention.h"
#include "tenor/tenor.h"

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace datetime
{
class schedule_parameters_builder;

/// An absolute date, a convenience relative tenor, or an FpML reference/offset.
using adjustable_or_relative_date = std::variant<date, tenor, relative_date_convention>;

/// Resolved FpML swap-leg terms. XML parsing and href resolution belong to the
/// caller. Construct one schedule per fixed or floating leg.
struct schedule_parameters
{
    DATETIME_NODISCARD DATETIME_API static schedule_parameters_builder builder();

    adjustable_or_relative_date effective_date_;
    adjustable_or_relative_date termination_date_;
    /// Anchor for a tenor effective date or an external tenor reference.
    /// A tenor termination date is relative to the resolved effective date.
    std::optional<date> anchor_date_;
    /// Unspecified means FpML frequency T (one calculation period).
    std::optional<tenor> calculation_period_frequency_;
    /// Null means no rolling (NONE). Use business_day_convention::from_string for EOM, IMM, etc.
    ptr_const<business_day_convention> roll_convention_;
    stub_period_type_enum              stub_period_type_ = stub_period_type_enum::NONE;
    std::optional<date>                first_period_start_date_;
    std::optional<date>                first_regular_period_start_date_;
    std::optional<date>                last_regular_period_end_date_;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> calculation_period_dates_adjustments_;
    /// Null means not set (falls back to calculation_period_dates_adjustments_).
    ptr_const<business_day_convention> effective_date_adjustments_;
    /// Null means not set.
    ptr_const<business_day_convention> termination_date_adjustments_;
    /// Null means not set (overrides effective_date_adjustments_ when first_period_start_date_ is
    /// set).
    ptr_const<business_day_convention> first_period_start_date_adjustments_;
    ptr_const<day_count_fraction>      day_count_fraction_;
    bool                               use_adjusted_dates_for_day_count_ = true;
    std::optional<payment_convention>  payments_;
    std::optional<reset_convention>    resets_;
    std::size_t                        max_periods_ = 100000;
    /// Both optional extensions require payments_. Existing schedules are unchanged.
    std::optional<fx_reset_convention>           fx_resets_;
    std::optional<principal_exchange_convention> principal_exchanges_;
    /// External FpML IDs. Values may reference other IDs. effectiveDate and
    /// terminationDate are reserved references to this leg's input dates.
    std::map<std::string, adjustable_or_relative_date> reference_dates_;
    /// Explicit cashflow boundaries for schedules not defined parametrically.
    std::vector<date> explicit_unadjusted_dates_;
    std::vector<date> explicit_adjusted_dates_;
    /// Date-only compounding schedule; requires payments_ and a frequency.
    bool                 compounding_ = false;
    std::optional<tenor> compounding_frequency_;
    std::optional<date>  first_compounding_period_end_date_;
    /// Optional caller-supplied nominal coupon grid; otherwise derived from the leg.
    std::optional<day_count_context> day_count_context_;
    /// Strata combinePeriodsIfNecessary: of two consecutive boundaries that adjust to one date
    /// the earlier is dropped, so a period that adjusts to nothing joins its neighbour, and a
    /// stated regular boundary dropped that way no longer marks a stub. Off by default: a
    /// collapsed adjusted period is rejected.
    bool combine_equal_adjusted_dates_ = false;
    /// Strata SchedulePeriod.isRegular: a period whose length is one regular frequency step in
    /// both directions is not a stub. Off by default: a period a stated regular boundary names
    /// is a stub whatever its length.
    bool stub_by_period_length_ = false;
    /// Stated metadata. Neither date participates in rolling the schedule.
    std::optional<date> trade_date_;
    std::optional<date> value_date_;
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

    schedule_parameters_builder& with_roll_convention(ptr_const<business_day_convention> value)
    {
        parameters_.roll_convention_ = std::move(value);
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

    schedule_parameters_builder& with_calculation_period_dates_adjustments(
        ptr_const<business_day_convention> value)
    {
        parameters_.calculation_period_dates_adjustments_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_effective_date_adjustments(
        ptr_const<business_day_convention> value)
    {
        parameters_.effective_date_adjustments_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_termination_date_adjustments(
        ptr_const<business_day_convention> value)
    {
        parameters_.termination_date_adjustments_ = std::move(value);
        return *this;
    }

    schedule_parameters_builder& with_first_period_start_date_adjustments(
        ptr_const<business_day_convention> value)
    {
        parameters_.first_period_start_date_adjustments_ = std::move(value);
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
    schedule_parameters_builder& with_combine_equal_adjusted_dates(bool value)
    {
        parameters_.combine_equal_adjusted_dates_ = value;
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
