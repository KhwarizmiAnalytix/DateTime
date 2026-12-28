// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_DATES_H
#define DATETIME_SCHEDULE_SCHEDULE_DATES_H

#include "date.h"
#include "day_count_fraction/day_count_context.h"
#include "schedule/relative_date_convention.h"
#include "tenor/tenor.h"

#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace datetime
{
/// An absolute date, a convenience relative tenor, or an FpML reference/offset.
using adjustable_or_relative_date = std::variant<date, tenor, relative_date_convention>;

/// Every dated term of one trade leg. The rules applied to these dates are static data and belong
/// to the conventions. Dates of payments, resets or principal exchanges are rejected on a schedule
/// without the convention that uses them.
struct schedule_dates
{
    adjustable_or_relative_date effective_date_;
    adjustable_or_relative_date termination_date_;
    /// Anchor for a tenor effective date or an external tenor reference.
    /// A tenor termination date is relative to the resolved effective date.
    std::optional<date> anchor_date_;
    /// External FpML IDs. Values may reference other IDs. effectiveDate and
    /// terminationDate are reserved references to this leg's input dates.
    std::map<std::string, adjustable_or_relative_date> reference_dates_;
    std::optional<date>                                first_period_start_date_;
    std::optional<date>                                first_regular_period_start_date_;
    std::optional<date>                                last_regular_period_end_date_;
    /// Explicit cashflow boundaries for schedules not defined parametrically.
    std::vector<date> explicit_unadjusted_dates_;
    std::vector<date> explicit_adjusted_dates_;
    /// Unadjusted payment anchors identifying initial/final payment stubs.
    std::optional<date> first_payment_date_;
    std::optional<date> last_regular_payment_date_;
    /// Resolved valuation/pricing reference, one anchor per payment group.
    /// RESET_DATE can use these too; otherwise it uses the last reset in the group.
    std::vector<date> payment_reference_dates_;
    /// Resolved reset dates, including TBILL auction dates, before reset adjustment.
    std::vector<date> explicit_reset_dates_;
    /// A fully resolved initialFixingDate. Excludes
    /// reset_convention::initial_fixing_roll_convention_.
    std::optional<date> initial_fixing_date_;
    /// Resolved principal overrides; otherwise the original initial/final anchors are used.
    std::optional<date> initial_exchange_date_;
    std::optional<date> final_exchange_date_;
    /// Non-FX notional-change dates. Emit paired return/reset events at these
    /// adjusted calculation boundaries; amounts and netting belong to the caller.
    std::vector<date>   notional_change_dates_;
    std::optional<date> first_compounding_period_end_date_;
    /// Optional caller-supplied nominal coupon grid; otherwise derived from the leg.
    std::optional<day_count_context> day_count_context_;
    /// Stated metadata. Neither date participates in rolling the schedule.
    std::optional<date> trade_date_;
    std::optional<date> value_date_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_SCHEDULE_DATES_H
