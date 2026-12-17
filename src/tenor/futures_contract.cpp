// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/futures_contract.h"
#include "common/datetime_macros.h"

namespace datetime
{
futures_contract::futures_contract(int year, int month) : year_(year), month_(month)
{
    DATETIME_CHECK_VALUE(
        year >= 2000 && year <= 2099 && month >= 1 && month <= 12, "Invalid futures contract");
}
}  // namespace datetime
