// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RELATIVE_DATE_OFFSET_H
#define DATETIME_SCHEDULE_RELATIVE_DATE_OFFSET_H

#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar.h"
#include "tenor/tenor.h"

#include <optional>
#include <string>

namespace datetime
{
/// FpML dateRelativeTo identifier plus offset and adjustment rules. BUSINESS_DAY
/// requires calendar_. The second adjustment models AdjustedRelativeDateOffset.
struct relative_date_offset
{
    std::string                        reference_;
    tenor                              offset_{0, tenor_unit_enum::DAY};
    ptr_const<calendar>                calendar_;
    ptr_const<business_day_convention> date_adjustments_;
    ptr_const<business_day_convention> relative_date_adjustments_;
    /// Optional FpML cached result, checked against the derived date before
    /// relativeDateAdjustments; contradictory cached dates are rejected.
    std::optional<date> adjusted_date_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RELATIVE_DATE_OFFSET_H
