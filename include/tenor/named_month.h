// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_NAMED_MONTH_H
#define DATETIME_TENOR_NAMED_MONTH_H

#include "date.h"
#include <chrono>

namespace datetime
{
/// A month boundary without a year, such as BOCT or EOCT.
/// Parse fixed labels such as BOCT27 with date::start_fwd.
struct named_month
{
    /// Which boundary of the month the label refers to.
    enum class month_qualifier_enum : int
    {
        BEGINNING = 1,  ///< First day of the month.
        END       = 2   ///< Last day of the month.
    };

    std::chrono::month month_;
    month_qualifier_enum    qualifier_;

    /// Resolve the calendar boundary in the supplied year before holiday adjustments.
    /// @throws std::invalid_argument for an invalid month, qualifier or year outside 1-32767.
    DATETIME_API date boundary(int year) const;

    bool operator==(const named_month&) const = default;
};

using month_qualifier_enum = named_month::month_qualifier_enum;
}  // namespace datetime

#endif  // DATETIME_TENOR_NAMED_MONTH_H
