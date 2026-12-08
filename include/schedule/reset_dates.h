// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RESET_DATES_H
#define DATETIME_SCHEDULE_RESET_DATES_H

#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar.h"
#include "schedule/schedule_enums.h"

#include <optional>
#include <vector>

namespace datetime
{
/// Interest-rate observation dates. Amount averaging/compounding remains caller-owned.
struct reset_dates
{
    pay_relative_to_enum reset_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    /// Null means UNADJUSTED.
    ptr_const<business_day_convention> reset_dates_adjustments_;
    /// FpML fixingDates: offset from the adjusted reset date followed by its date
    /// adjustment, as one convention (business_day_convention_sequence::compose).
    /// Null means no offset and UNADJUSTED.
    ptr_const<business_day_convention> fixing_dates_;
    /// Absent means one reset per calculation period; term_ means one for the leg.
    std::optional<tenor> reset_frequency_;
    bool                 term_ = false;
    /// Required for daily business-day resets and rate cut-off offsets.
    ptr_const<calendar> reset_calendar_;
    /// ISO weekday 1..7, required for weekly resets unless explicit dates are supplied.
    std::optional<unsigned> weekly_roll_day_;
    /// Resolved reset dates, including TBILL auction dates, before reset adjustment.
    std::vector<date> explicit_reset_dates_;
    /// A fully resolved initialFixingDate or a replacement first fixing rule.
    /// The rule is offset-then-adjustment relative to the first reset date, like fixing_dates_.
    std::optional<date>                initial_fixing_date_;
    ptr_const<business_day_convention> initial_fixing_dates_;
    /// Negative business-day count; applies only to the last accrual of each payment.
    int rate_cut_off_days_offset_ = 0;
    /// FpML weeklyRollConvention TBILL; requires reset_calendar_ for New York holidays.
    bool weekly_tbill_ = false;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RESET_DATES_H
