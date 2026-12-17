// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/named_month.h"
#include "common/datetime_macros.h"

namespace datetime
{
date named_month::boundary(std::optional<int> floating_year) const
{
    const int y = year_ ? static_cast<int>(*year_) : floating_year.value_or(0);
    DATETIME_CHECK_VALUE(
        month_.ok() && y >= 1 && y <= 32767 &&
            (qualifier_ == month_qualifier::BEGINNING || qualifier_ == month_qualifier::END),
        "Invalid or unresolved named month");
    const date first(y, static_cast<int>(static_cast<unsigned>(month_)), 1);
    return qualifier_ == month_qualifier::BEGINNING ? first : first.end_of_month();
}
}  // namespace datetime
