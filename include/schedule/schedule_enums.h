// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_SCHEDULE_ENUMS_H
#define DATETIME_SCHEDULE_SCHEDULE_ENUMS_H

namespace datetime
{
enum class stub_period_type_enum : int
{
    NONE,
    SHORT_INITIAL,
    LONG_INITIAL,
    SHORT_FINAL,
    LONG_FINAL
};

enum class pay_relative_to_enum : int
{
    CALCULATION_PERIOD_START_DATE,
    CALCULATION_PERIOD_END_DATE,
    RESET_DATE,
    VALUATION_DATE,
    LAST_PRICING_DATE
};

enum class fx_reset_frequency_enum : int
{
    PAYMENT_PERIOD,
    CALCULATION_PERIOD
};

enum class principal_exchange_type_enum : int
{
    INITIAL,
    INTERMEDIATE_RETURN,
    INTERMEDIATE_RESET,
    FINAL
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_SCHEDULE_ENUMS_H
