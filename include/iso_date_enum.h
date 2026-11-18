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
 * @enum iso_date_enum
 * @brief Enumeration of ISO 8601 date and time formats.
 */
enum class iso_date_enum : int
{
    /**< ISO 8601 date and time format with milliseconds. */
    ISO8601_DATETIME_MILLIS = 0,

    /**< ISO 8601 date and time format. */
    ISO8601_DATETIME = 1,

    /**< ISO 8601 date format. */
    ISO8601_DATE = 2,

    /**< ISO 8601 time format with milliseconds. */
    ISO8601_TIME_MILLIS = 3,

    /**< ISO 8601 time format. */
    ISO8601_TIME = 4
};
}  // namespace datetime
