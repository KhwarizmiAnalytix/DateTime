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
enum class frequency_enum : int
{
    INVALID     = -1,
    ANNUAL      = 1,
    SEMIANNUAL  = 2,
    FOURMONTHLY = 3,
    QUARTERLY   = 4,
    BIMONTHLY   = 6,
    MONTHLY     = 12,
    FOURWEEKLY  = 13,
    BIWEEKLY    = 14,
    WEEKLY      = 15,
    DAILY       = 16
};

enum class tenor_unit_enum : int
{
    INVALID      = -1,
    DAY          = 0,
    BUSINESS_DAY = 1,
    WEEK         = 2,
    MONTH        = 3,
    YEAR         = 4
};
}  // namespace datetime
