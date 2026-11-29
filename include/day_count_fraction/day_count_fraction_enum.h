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

#ifndef DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_ENUM_H
#define DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_ENUM_H

#include "common/datetime_export.h"
#include "common/datetime_macros.h"

#include <string_view>

namespace datetime
{
/**
 * @enum day_count_fraction_enum
 * @brief Enumeration of day count fractions.
 */
enum class DATETIME_EXPOSE day_count_fraction_enum : int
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

    /**< Actual/365A day count fraction: denominator is 366 when any Feb-29 falls in
         the period (start, end], otherwise 365. This is Strata ACT_365_ACTUAL /
         "Act/365 Actual". The FpML name "ACT/365L" describes a different rule
         (denominator 366 when end-date's year is a leap year) and is an alias only. */
    ACT_365_A = 11,

    /**< No leap year 365 day count fraction. */
    NL_365 = 12,

    /**< Actual/364 day count fraction. */
    ACT_364 = 13,

    /**< Legacy ISMA 30/360: 30E/360 (Eurobond), matching Strata THIRTY_E_360.
         Canonical name ISMA30E/360; ACT/ACT.ICMA now selects ACT_ACT_ICMA. */
    ISMA = 14,

    /**< 30E+/360: adjust a start day of 31 to 30; roll an end day of 31 to
         the first of the next month. February endpoints are unchanged. */
    B_30G_360 = 15,

    /**< Actual/360 day count fraction. */
    ACT_1230D = 16,

    /**< 30U/360 EOM (Strata THIRTY_U_360_EOM): Bond Basis plus the February EOM rule.
         If the start is the last day of February it counts as the 30th, and so does the
         end if it is also the last day of February. */
    B_30U_360 = 17,

    /**< 1/1: returns 1 for forward or equal dates, -1 for reversed dates. */
    B_1_1 = 18,

    /**< 1/2 day count fraction. */
    B_1_2 = 19,

    /**< 1/4 day count fraction. */
    B_1_4 = 20,

    /**< Actual/Actual AFB (Strata interpretation): count whole years backwards
         from the original end date, clamping February 29 only in non-leap target
         years. The remaining stub uses 366 when February 29 falls in [start, end),
         otherwise 365. Distinct from ACT/ACT ISDA, which splits at 1 January. */
    ACT_ACT_AFB = 21,

    /**< 30E/360 ISDA (ISDA 2006 §4.16(f)): like 30E/360 (Eurobond) but additionally
         treats the last day of February as 30 for both endpoints, unconditionally. */
    B_30E_360_ISDA = 22,

    /**< ACT/365L (FpML §4.16(i)): denominator is 366 when the end-date's year is a leap
         year, otherwise 365. Distinct from ACT_365_A, which uses 366 when any Feb-29
         falls in the period (start, end]. */
    ACT_365L = 23,

    /**< 30U/360 (Strata THIRTY_U_360, no EOM): identical to Bond Basis (ISDA US rules,
         ISDA 2006 §4.16(a)). No February end-of-month adjustment. */
    B_30U_360_NOEOM = 24,

    /**< NL/360: actual days excluding any Feb-29 in (start, end], denominator 360. */
    NL_360 = 25,

    /// Schedule-dependent ICMA actual/actual. Requires nominal coupon periods.
    ACT_ACT_ICMA = 26,

    /**< Actual/Actual Year (Strata): whole years forward from the original start,
         then actual remaining days divided by the year length from that anniversary.
         February 29 anniversaries clamp to February 28 in non-leap years. */
    ACT_ACT_YEAR = 27,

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
DATETIME_NODISCARD DATETIME_API day_count_fraction_enum from_string(std::string_view str);

/**
 * @brief Returns the canonical string for a day_count_fraction_enum value.
 *
 * FpML values return their FpML canonical name; non-FpML fractions return
 * a stable custom name that round-trips through from_string.
 * Throws std::invalid_argument for INVALID.
 */
DATETIME_NODISCARD DATETIME_API std::string_view to_string(day_count_fraction_enum e);

}  // namespace datetime

#endif  // DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_ENUM_H
