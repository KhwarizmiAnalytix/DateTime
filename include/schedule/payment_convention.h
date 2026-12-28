// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_PAYMENT_CONVENTION_H
#define DATETIME_SCHEDULE_PAYMENT_CONVENTION_H

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"
#include "tenor/tenor.h"

#include <optional>

namespace datetime
{
/// Static payment rules (FpML paymentDates without its dates, which are in schedule_dates).
struct payment_convention
{
    /// Unspecified means the calculation frequency. A coarser frequency must be
    /// an integral multiple. Payment stubs must identify calculation boundaries.
    std::optional<tenor> payment_frequency_;
    /// FpML paymentFrequency T: one payment covering the entire leg.
    bool                 payment_term_    = false;
    pay_relative_to_enum pay_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    /// paymentDaysOffset followed by paymentDatesAdjustments, as one convention.
    /// Build it with business_day_convention_sequence::compose(offset, adjustment).
    /// Null means no offset and the leg's calculation_period_dates_roll_convention_; a stated NONE
    /// means UNADJUSTED. A stated offset without an adjustment is complete and inherits nothing.
    ptr_const<business_day_convention> payment_dates_roll_convention_;
    /// Strata PaymentSchedule, instead of a generated payment grid: the existing calculation
    /// periods are grouped. An initial or final stub (is_stub_) is paid alone, and a partial
    /// regular group comes first after an initial stub, otherwise last (Schedule.mergeRegular).
    /// The first_payment_date_ and last_regular_payment_date_ of schedule_dates select
    /// calculation boundaries, unadjusted or adjusted, and must enclose whole groups
    /// (Schedule.merge).
    bool group_calculation_periods_ = false;
    /// A calendar-period offset such as 1M, added to the payment anchor before
    /// payment_dates_roll_convention_ (FpML paymentDaysOffset in calendar periods).
    std::optional<tenor> payment_calendar_offset_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_PAYMENT_CONVENTION_H
