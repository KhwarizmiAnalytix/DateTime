/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#pragma once

#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar.h"
#include "date.h"
#include "day_count_fraction.h"
#include "tenor.h"

#include <cstddef>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace datetime
{
/// FpML AdjustableOrRelativeDate: an absolute date or a tenor relative to
/// schedule_parameters::anchor_date_.
using adjustable_or_relative_date = std::variant<date, tenor>;

enum class stub_period_type_enum : int
{
    NONE,
    SHORT_INITIAL,
    LONG_INITIAL,
    SHORT_FINAL,
    LONG_FINAL
};

enum class pay_relative_to_enum : int
{
    CALCULATION_PERIOD_START_DATE,
    CALCULATION_PERIOD_END_DATE
};

struct payment_dates
{
    /// Unspecified means the calculation frequency. A coarser frequency must be
    /// an integral multiple, with no accrual stubs or incomplete payment groups.
    std::optional<tenor> payment_frequency_;
    /// FpML paymentFrequency T: one payment covering the entire leg.
    bool                term_            = false;
    pay_relative_to_enum pay_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    /// Null means no offset. Use business_day_convention_shift for a business-day shift.
    ptr_const<business_day_convention> payment_days_offset_;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> payment_dates_adjustments_;
};

/// One reset per calculation period. Daily averaging and reset subperiods are
/// deliberately separate from this vanilla fixed/IBOR swap schedule API.
struct reset_dates
{
    pay_relative_to_enum               reset_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> reset_dates_adjustments_;
    /// Null means no offset. Use business_day_convention_shift for a business-day shift.
    ptr_const<business_day_convention> fixing_dates_;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> fixing_dates_adjustments_;
};

/// Resolved FpML swap-leg terms. XML parsing and href resolution belong to the
/// caller. Construct one schedule per fixed or floating leg.
struct schedule_parameters
{
    adjustable_or_relative_date effective_date_;
    adjustable_or_relative_date termination_date_;
    /// Required when either date is a tenor; the tenor is added to this anchor.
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
    /// Null means not set (falls back to effective_date_adjustments_).
    ptr_const<business_day_convention> effective_date_adjustments_;
    /// Null means not set.
    ptr_const<business_day_convention> termination_date_adjustments_;
    /// Null means not set (overrides effective_date_adjustments_ when first_period_start_date_ is set).
    ptr_const<business_day_convention> first_period_start_date_adjustments_;
    ptr_const<day_count_fraction>      day_count_fraction_;
    bool                               use_adjusted_dates_for_day_count_ = true;
    std::optional<payment_dates>       payments_;
    std::optional<reset_dates>         resets_;
    std::size_t                        max_periods_ = 100000;
};

struct calculation_period
{
    date                       unadjusted_start_date_;
    date                       unadjusted_end_date_;
    date                       adjusted_start_date_;
    date                       adjusted_end_date_;
    double                     year_fraction_ = 0.0;
    std::optional<std::size_t> payment_index_;
    std::optional<date>        reset_date_;
    std::optional<date>        fixing_date_;
};

struct payment_calculation_period
{
    std::size_t first_period_ = 0;
    std::size_t period_count_ = 0;
    /// Adjusted calculation boundary, before the payment offset/adjustment.
    date base_date_;
    date payment_date_;
};

/// Generates unadjusted rolls first, then independently adjusts accrual,
/// payment and reset dates. Invalid terms and collapsed adjusted accruals throw.
class schedule final
{
public:
    DATETIME_API explicit schedule(const schedule_parameters& parameters);

    DATETIME_NODISCARD DATETIME_API static std::vector<date> generate_unadjusted_dates(
        const schedule_parameters& parameters);

    const std::vector<date>& unadjusted_dates() const noexcept { return unadjusted_dates_; }
    const std::vector<date>& adjusted_dates() const noexcept { return adjusted_dates_; }
    const std::vector<calculation_period>&         periods() const noexcept { return periods_; }
    const std::vector<payment_calculation_period>& payments() const noexcept { return payments_; }

private:
    std::vector<date>                      unadjusted_dates_;
    std::vector<date>                      adjusted_dates_;
    std::vector<calculation_period>         periods_;
    std::vector<payment_calculation_period> payments_;
};
}  // namespace datetime
