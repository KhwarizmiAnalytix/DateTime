// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_NAMED_MONTH_H
#define DATETIME_TENOR_NAMED_MONTH_H

#include "date.h"
#include <chrono>
#include <optional>

namespace datetime
{
/// A named calendar month boundary such as "beginning of March" or "end of Oct 2027".
///
/// This is the `NAMED_MONTH` alternative of `market_tenor`. The year is optional: a
/// label without a year is "floating" and the caller supplies the year at resolution.
struct named_month
{
    /// Which boundary of the month the label refers to.
    enum class month_qualifier : int
    {
        BEGINNING = 1,  ///< First day of the month.
        END       = 2   ///< Last day of the month.
    };

    std::chrono::month               month_;      ///< Calendar month.
    month_qualifier                  qualifier_;  ///< Beginning or end of the month.
    std::optional<std::chrono::year> year_;       ///< Fixed year, or empty for a floating label.

    /// Calendar boundary before holiday adjustments.
    /// @param floating_year Year to use when `year_` is empty; ignored otherwise.
    /// @throws std::invalid_argument if the month, qualifier or resolved year (1-32767)
    ///         is invalid, or the label is floating and no year is supplied.
    DATETIME_API date boundary(std::optional<int> floating_year = std::nullopt) const;

    /// Equal when month, qualifier and year all match.
    bool operator==(const named_month&) const = default;
};

using month_qualifier = named_month::month_qualifier;
}  // namespace datetime

#endif  // DATETIME_TENOR_NAMED_MONTH_H
