// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_POLICY_BANKS_H
#define DATETIME_TENOR_POLICY_BANKS_H

#include <array>
#include <string_view>

namespace datetime::tenor_detail
{
// One-based identifiers are stable. Append new banks without reordering.
inline constexpr std::array<std::string_view, 10> banks = {
    "FOMC", "ECB", "BOE", "BOJ", "SNB", "BOC", "RBA", "RBNZ", "NOB", "RIKS"};
}  // namespace datetime::tenor_detail
#endif
