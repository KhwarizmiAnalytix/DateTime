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

namespace datetime
{
/**
 * @enum day_count_convention_enum
 * @brief Enumeration of day count conventions.
 */
enum class day_count_convention_enum : int
{
    /**< Actual/365 day count convention. */
    ACT_365 = 0,

    /**< Actual/360 day count convention. */
    ACT_360 = 1,

    /**< Actual/Actual ISDA: the period is split at each 1 January and each part is
         divided by its own year length (365 or 366). This is not Act/Act ICMA, which
         needs coupon-schedule information. */
    ACT_ACT = 2,

    /**< 30/360 (Bond Basis) day count convention. */
    B_30_360 = 3,

    /**< 30E/360 (Eurobond Basis) day count convention. */
    B_30E_360 = 4,

    /**< Fixed 360 day count convention. */
    FIXED_360 = 5,

    /**< 30/360 (U.S. Municipal) day count convention. */
    B_30_360_1 = 6,

    /**< Actual/29 day count convention. */
    ACT_29 = 7,

    /**< Actual/365.25 day count convention. */
    ACT_3656 = 8,

    /**< Business/252 day count convention. */
    BUS_252 = 9,

    /**< Actual/365.25 day count convention. */
    ACT_365_25 = 10,

    /**< Actual/365A day count convention. */
    ACT_365_A = 11,

    /**< No leap year 365 day count convention. */
    NL_365 = 12,

    /**< Actual/364 day count convention. */
    ACT_364 = 13,

    /**< ISMA 30/360 day count convention. */
    ISMA = 14,

    /**< 30G/360 day count convention. */
    B_30G_360 = 15,

    /**< Actual/360 day count convention. */
    ACT_1230D = 16,

    /**< 30U/360 (Strata THIRTY_U_360, end-of-month): Bond Basis plus the February rule.
         If the start is the last day of February it counts as the 30th, and so does the
         end if it is also the last day of February. */
    B_30U_360 = 17,

    /**< 1/1 day count convention. */
    B_1_1 = 18,

    /**< 1/2 day count convention. */
    B_1_2 = 19,

    /**< 1/4 day count convention. */
    B_1_4 = 20,

    INVALID = -1
};
}  // namespace datetime
