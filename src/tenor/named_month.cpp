// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/named_month.h"
#include "common/datetime_macros.h"

namespace datetime
{
date named_month::boundary(int year) const
{
    DATETIME_CHECK_VALUE(
        month_.ok() && year >= 1 && year <= 32767 &&
            (qualifier_ == month_qualifier_enum::BEGINNING || qualifier_ == month_qualifier_enum::END),
        "Invalid named month or year");
    const date first(year, static_cast<int>(static_cast<unsigned>(month_)), 1);
    return qualifier_ == month_qualifier_enum::BEGINNING ? first : first.end_of_month();
}
}  // namespace datetime
