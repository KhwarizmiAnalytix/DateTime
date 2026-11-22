/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#pragma once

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
    CALCULATION_PERIOD_END_DATE
};

enum class principal_exchange_type_enum : int
{
    INITIAL,
    INTERMEDIATE_RETURN,
    INTERMEDIATE_RESET,
    FINAL
};
}  // namespace datetime
