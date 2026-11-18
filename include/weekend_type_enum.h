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
enum class weekend_type_enum : int
{
    /**< No weekends (all days are business days). */
    NONE = 0,

    /**< Only Saturday is considered a weekend. */
    SATURDAY = 1,

    /**< Only Sunday is considered a weekend. */
    SUNDAY = 2,

    /**< Both Saturday and Sunday are considered weekends. */
    SATURDAY_SUNDAY = 3,

    FRIDAY_SATURDAY = 4,

    THURSDAY_FRIDAY = 5,

    FRIDAY_SATURDAY_SUNDAY          = 6,
    THURSDAY_FRIDAY_SATURDAY        = 7,
    THURSDAY_FRIDAY_SUNDAY          = 8,
    THURSDAY_FRIDAY_SATURDAY_SUNDAY = 9,

    INVALID = -1
};
}  // namespace datetime
