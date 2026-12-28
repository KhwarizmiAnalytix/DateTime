// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RELATIVE_DATE_CONVENTION_H
#define DATETIME_SCHEDULE_RELATIVE_DATE_CONVENTION_H

#include "business_day_convention/business_day_convention.h"
#include "date.h"

#include <optional>
#include <string>

namespace datetime
{
/// A date stated relative to another one: FpML RelativeDateOffset and AdjustedRelativeDateOffset.
/// The date is reference_, moved by offset_roll_convention_, then by
/// relative_date_roll_convention_.
struct relative_date_convention
{
    /// The date to start from, as FpML dateRelativeTo names it.
    std::string reference_;
    /// How far to move and the adjustment that follows, as one rule: a
    /// business_day_convention_offset composed with its businessDayConvention. Null does not move.
    ptr_const<business_day_convention> offset_roll_convention_;
    /// FpML relativeDateAdjustments, applied last. Separate because adjusted_date_ comes before it.
    ptr_const<business_day_convention> relative_date_roll_convention_;
    /// Optional FpML cached result, checked against the date that offset_roll_convention_ gives,
    /// before relative_date_roll_convention_; contradictory cached dates are rejected.
    std::optional<date> adjusted_date_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RELATIVE_DATE_CONVENTION_H
