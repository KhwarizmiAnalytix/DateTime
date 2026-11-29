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

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ENUM_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ENUM_H

#include "common/datetime_export.h"
#include "common/datetime_macros.h"

#include <string_view>

namespace datetime
{
/**
 * @enum business_day_convention_enum
 * @brief Enumeration of business day conventions.
 */
enum class business_day_convention_enum : int
{
    /**< No adjustment is made. */
    UNADJUSTED,

    /**< Adjust to the following business day. */
    FOLLOWING,

    /**< Adjust to the preceding business day. */
    PRECEDING,

    /**< Adjust to the following business day unless it belongs to the next month, in which case
       adjust to the preceding business day. */
    MODIFIED_FOLLOWING,

    /**< Adjust to the preceding business day unless it belongs to the previous month, in which case
       adjust to the following business day. */
    MODIFIED_PRECEDING,

    /**< Strata NEAREST: leave business days unchanged; move non-business Sundays
         and Mondays forward, and other weekdays backward. The selected business
         day is not necessarily the closest by distance. */
    NEAREST_FOLLOWING,

    /**< Adjust to the nearest business day. If equidistant, adjust to the preceding business day.
         Matches GS Quant NearestPreceding. */
    NEAREST_PRECEDING,

    /**< Adjust to the last day of the month. */
    LAST_DAY,

    /**< Adjust to the first day of the month. */
    FIRST_DAY,

    /**< Adjust to the last business day of the month. */
    LAST_BUSINESS_DAY,

    /**< Adjust to the first business day of the month. */
    FIRST_BUSINESS_DAY,

    /**< FpML IMM: the third Wednesday of the date's month. */
    IMM,

    /**< FpML IMMCAD: the second London (GBLO) business day before the third Wednesday of the
         date's month, then preceding-or-same on Toronto (CATO) and Montreal (CAMO) combined. */
    IMMCAD,

    /**< Adjust to the next CDS IMM date, i.e., Datebump(date, city, IMM_CDS) = NextIMMDate(date,
       city). */
    IMM_CDS,

    /**< FpML IMMAUD: the Sydney (AUSY) business day before the second Friday of the date's month.
     */
    IMMAUD,

    /**< FpML IMMNZD: the first Wednesday strictly after the 9th of the date's month. */
    IMMNZD,

    /**< FpML FRN (ISDA 2000 §4.11, Eurodollar convention): adjusts as MODIFIED_FOLLOWING, but
         business_day_convention_from_convention::advance keeps a last-business-day-of-month date
         on the last business day of every later month. Requires a calendar. */
    FRN,

    /**< FpML SFE: the second Friday of the date's month (Sydney Futures Exchange). */
    SFE,

    /**< FpML TBILL: the Monday of the date's ISO week, or the Tuesday when that Monday is a
         holiday. Requires the USNY calendar. */
    TBILL,

    /**< Following unless it crosses month end or moves a date from days 1-15
         to day 16 or later; then use Preceding from the original date.
         Strata ModifiedFollowingBiMonthly; no FpML equivalent. */
    MODIFIED_FOLLOWING_BI_MONTHLY = 19,

    INVALID = -1,

};
}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ENUM_H
