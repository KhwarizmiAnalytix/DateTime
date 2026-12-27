// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_PAYMENT_CONVENTION_H
#define DATETIME_SCHEDULE_PAYMENT_CONVENTION_H

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule_enums.h"
#include "tenor/tenor.h"

#include <optional>
#include <vector>

namespace datetime
{
struct payment_convention
{
    /// Unspecified means the calculation frequency. A coarser frequency must be
    /// an integral multiple. Payment stubs must identify calculation boundaries.
    std::optional<tenor> payment_frequency_;
    /// FpML paymentFrequency T: one payment covering the entire leg.
    bool                 term_            = false;
    pay_relative_to_enum pay_relative_to_ = pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    /// paymentDaysOffset followed by paymentDatesAdjustments, as one convention.
    /// Build it with business_day_convention_sequence::compose(offset, adjustment).
    /// Null means no offset and UNADJUSTED.
    ptr_const<business_day_convention> payment_days_offset_;
    /// Unadjusted payment anchors identifying initial/final payment stubs.
    std::optional<date> first_payment_date_;
    std::optional<date> last_regular_payment_date_;
    /// Resolved valuation/pricing reference, one anchor per payment group.
    /// RESET_DATE can use these too; otherwise it uses the last reset in the group.
    std::vector<date> reference_dates_;
    /// Strata PaymentSchedule, instead of a generated payment grid: the existing calculation
    /// periods are grouped. An initial or final stub (is_stub_) is paid alone, and a partial
    /// regular group comes first after an initial stub, otherwise last (Schedule.mergeRegular).
    /// Stated first_payment_date_ and last_regular_payment_date_ select calculation
    /// boundaries, unadjusted or adjusted, and must enclose whole groups (Schedule.merge).
    bool group_calculation_periods_ = false;
    /// A calendar-period offset such as 1M, added to the payment anchor before
    /// payment_days_offset_ (FpML paymentDaysOffset in calendar periods).
    std::optional<tenor> payment_calendar_offset_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_PAYMENT_CONVENTION_H
