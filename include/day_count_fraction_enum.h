/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#pragma once

#include "common/datetime_export.h"
#include "common/datetime_macros.h"

#include <string_view>

namespace datetime
{
/**
 * @enum day_count_fraction_enum
 * @brief Enumeration of day count fractions.
 */
enum class day_count_fraction_enum : int
{
    /**< Actual/365 day count fraction. */
    ACT_365 = 0,

    /**< Actual/360 day count fraction. */
    ACT_360 = 1,

    /**< Actual/Actual ISDA: the period is split at each 1 January and each part is
         divided by its own year length (365 or 366). This is not Act/Act ICMA, which
         needs coupon-schedule information. */
    ACT_ACT = 2,

    /**< 30/360 (Bond Basis) day count fraction. */
    B_30_360 = 3,

    /**< 30E/360 (Eurobond Basis) day count fraction. */
    B_30E_360 = 4,

    /**< Fixed 360 day count fraction. */
    FIXED_360 = 5,

    /**< 30/360 (U.S. Municipal) day count fraction. */
    B_30_360_1 = 6,

    /**< Actual/29 day count fraction. */
    ACT_29 = 7,

    /**< Actual/365.25 day count fraction. */
    ACT_3656 = 8,

    /**< Business/252 day count fraction. */
    BUS_252 = 9,

    /**< Actual/365.25 day count fraction. */
    ACT_365_25 = 10,

    /**< Actual/365A day count fraction. */
    ACT_365_A = 11,

    /**< No leap year 365 day count fraction. */
    NL_365 = 12,

    /**< Actual/364 day count fraction. */
    ACT_364 = 13,

    /**< ISMA 30/360 day count fraction. */
    ISMA = 14,

    /**< 30G/360 day count fraction. */
    B_30G_360 = 15,

    /**< Actual/360 day count fraction. */
    ACT_1230D = 16,

    /**< 30U/360 (Strata THIRTY_U_360, end-of-month): Bond Basis plus the February rule.
         If the start is the last day of February it counts as the 30th, and so does the
         end if it is also the last day of February. */
    B_30U_360 = 17,

    /**< 1/1 day count fraction. */
    B_1_1 = 18,

    /**< 1/2 day count fraction. */
    B_1_2 = 19,

    /**< 1/4 day count fraction. */
    B_1_4 = 20,

    INVALID = -1
};

/**
 * @brief Converts an FpML day count fraction string to its enum value.
 *
 * Accepted strings follow the FpML DayCountFraction enumeration
 * (e.g. "Actual365Fixed", "Actual360", "30/360", "30E/360").
 * Non-FpML fractions use stable custom names (e.g. "Fixed360", "Actual29",
 * "ACT/365.6", "ACT/1230D").
 * Throws std::invalid_argument for unrecognised strings.
 */
DATETIME_NODISCARD DATETIME_API day_count_fraction_enum
from_string(std::string_view str);

/**
 * @brief Returns the canonical string for a day_count_fraction_enum value.
 *
 * FpML values return their FpML canonical name; non-FpML fractions return
 * a stable custom name that round-trips through from_string.
 * Throws std::invalid_argument for INVALID.
 */
DATETIME_NODISCARD DATETIME_API std::string_view
to_string(day_count_fraction_enum e);

}  // namespace datetime
