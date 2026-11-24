/*
 * XSigma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of XSigma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@xsigma.co.uk
 * Website: https://www.xsigma.co.uk
 */
#ifndef DATETIME_COMMON_CONSTANTS_H
#define DATETIME_COMMON_CONSTANTS_H

#include <cmath>
#include <cstddef>
#include <limits>

namespace datetime
{
namespace time
{
inline constexpr int MONTHS_PER_YEAR    = 12;
inline constexpr int MAX_DAYS_PER_MONTH = 31;
inline constexpr int DAYS_PER_WEEK      = 7;
inline constexpr int HOURS_PER_DAY      = 24;
inline constexpr int MINUTES_PER_HOUR   = 60;
inline constexpr int SECONDS_PER_MINUTE = 60;
inline constexpr int MILLIS_PER_SECOND  = 1000;
}  // namespace time
}  // namespace datetime
#endif  // DATETIME_COMMON_CONSTANTS_H
