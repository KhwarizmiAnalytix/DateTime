// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_IMM_TENOR_H
#define DATETIME_TENOR_IMM_TENOR_H

#include "tenor/tenor.h"

namespace datetime
{
/// An IMM date reached by a month offset from a reference date.
///
/// This is the `IMM` alternative of `market_tenor`. It is a value only and computes
/// no date: business_day_convention::roll(date, market_tenor) does, using the
/// convention's own IMM rule or the third Wednesday of the target month.
struct imm_tenor
{
    /// Offset from the reference date, in months.
    int months_;

    /// The month offset as a `tenor`.
    tenor months() const { return tenor(months_, tenor_unit_enum::MONTH); }

    /// Equal when the month offsets match.
    bool operator==(const imm_tenor&) const = default;
};
}  // namespace datetime

#endif  // DATETIME_TENOR_IMM_TENOR_H
