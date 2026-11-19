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

    /**< Adjust to the following business day unless it belongs to the next month, in which case adjust to the preceding business day. */
    MODIFIED_FOLLOWING,

    /**< Adjust to the preceding business day unless it belongs to the previous month, in which case adjust to the following business day. */
    MODIFIED_PRECEDING,

    /**< Adjust to the last day of the month. */
    LAST_DAY,

    /**< Adjust to the first day of the month. */
    FIRST_DAY,

    /**< Adjust to the last business day of the month. */
    LAST_BUSINESS_DAY,

    /**< Adjust to the first business day of the month. */
    FIRST_BUSINESS_DAY,

    /**< Adjust using MODIFIED_FOLLOWING convention except for non business Saturdays, use MODIFIED_PRECEDING. */
    KOREAN,

    /**< Add 1 day if the date is not a holiday, otherwise adjust PRECEDING. */
    ISRAELI,

    /**< FX forward (still under development). */
    FX_FORWARD,

    INVALID = -1
};

/**
 * @brief Parses a string into a business_day_convention_enum value.
 *
 * Accepts the enum name as a string (case-insensitive), e.g. "FOLLOWING",
 * "modified_following", "Preceding".
 *
 * @param str The string to parse.
 * @return The matching business_day_convention_enum value.
 * @throws std::invalid_argument if @p str does not match any known convention name.
 */
DATETIME_NODISCARD DATETIME_API business_day_convention_enum
from_string(std::string_view str, business_day_convention_enum /*tag*/ = {});

/**
 * @brief Returns the upper-case name of a business_day_convention_enum value.
 *
 * The result round-trips through from_string(), e.g.
 * `to_string(business_day_convention_enum::MODIFIED_FOLLOWING)` returns
 * `"MODIFIED_FOLLOWING"`.
 *
 * @param value The enum value to convert.
 * @return The enum name in upper case.
 * @throws std::invalid_argument if @p value is INVALID or out of range.
 */
DATETIME_NODISCARD DATETIME_API std::string_view to_string(business_day_convention_enum value);

enum class business_day_imm_enum : int
{
    /**< Adjust to the nearest International Monetary Market (IMM) date. */
    IMM,

    /**< Adjust to the nearest Canadian IMM date. */
    IMM_CAD,

    /**< Adjust to the next CDS IMM date, i.e., Datebump(date, city, IMM_CDS) = NextIMMDate(date, city). */
    IMM_CDS,

    /**< Adjust to the nearest Australian IMM date. */
    IMM_AUD,

    /**< Adjust to the nearest New Zealand IMM date. */
    IMM_NZD,

};
}  // namespace datetime
