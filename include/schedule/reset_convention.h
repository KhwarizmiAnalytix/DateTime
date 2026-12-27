// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RESET_CONVENTION_H
#define DATETIME_SCHEDULE_RESET_CONVENTION_H

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"

#include <optional>
#include <vector>

namespace datetime
{
/// Interest-rate observation dates. Amount averaging/compounding remains caller-owned.
struct reset_convention
{
    pay_relative_to_enum reset_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    /// FpML resetDatesAdjustments. Null means UNADJUSTED.
    ptr_const<business_day_convention> reset_dates_adjustments_;
    /// FpML fixingDates: offset from the adjusted reset date followed by its date
    /// adjustment, as one convention (business_day_convention_sequence::compose).
    /// Null means no offset and UNADJUSTED.
    ptr_const<business_day_convention> fixing_dates_;
    /// Absent means one reset per calculation period; term_ means one for the leg.
    std::optional<tenor> reset_frequency_;
    bool                 term_ = false;
    /// The day a daily or weekly reset lands on, as roll_convention_ is for the accruals.
    /// Required with such a reset_frequency_ unless explicit dates are supplied; otherwise null.
    /// Weekly: one day per week, "(NEXT_MON)" or TBILL on the New York calendar.
    /// Daily: PRECEDING on the calendar whose business days are the resets.
    ptr_const<business_day_convention> reset_roll_convention_;
    /// Resolved reset dates, including TBILL auction dates, before reset adjustment.
    std::vector<date> explicit_reset_dates_;
    /// A fully resolved initialFixingDate or a replacement first fixing rule.
    /// The rule is offset-then-adjustment relative to the first reset date, like fixing_dates_.
    std::optional<date>                initial_fixing_date_;
    ptr_const<business_day_convention> initial_fixing_dates_;
    /// From the adjusted end of the last accrual of each payment back to its rate cut-off, such
    /// as a business_day_convention_offset of tenor("-2B"). Null means no cut-off.
    ptr_const<business_day_convention> rate_cut_off_days_offset_;
    /// Strata ResetSchedule, instead of one observation grid for the leg: each accrual is
    /// divided from its own unadjusted start by reset_frequency_, with any short period last
    /// (SchedulePeriod.subSchedule). An initial or final stub accrual (is_stub_), an accrual
    /// whose frequency equals reset_frequency_ and a leg without reset_frequency_ are observed
    /// once over the adjusted accrual. Dividing boundaries roll like the accruals, except that
    /// day- or week-based resets of a month-based accrual take no roll and boundaries that
    /// adjust to one date are combined. Excludes term_, explicit_reset_dates_ and weekly rolls.
    /// reset_dates_adjustments_ adjusts every dividing boundary, including the accrual's own
    /// ends, as FpML has no separate boundary adjustment.
    bool per_calculation_period_ = false;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RESET_CONVENTION_H
