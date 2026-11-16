/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#pragma once

#include "UtilModule.h"
#include "common/macros.h"

namespace quarisma
{
class bachelier
{
public:
    UTIL_API
    static double implied_volatility(
        double forward,
        double strike,
        double expiry,
        double price,
        double numeraire,
        double is_call);

    UTIL_API static double price(
        double forward,
        double strike,
        double expiry,
        double volatility,
        double numerair,
        double is_call);

    UTIL_API static double delta(
        double forward,
        double strike,
        double expiry,
        double volatility,
        double numeraire,
        double is_call);

    UTIL_API static double gamma(
        double forward, double strike, double expiry, double volatility, double numeraire);

    UTIL_API static double vega(
        double forward, double strike, double expiry, double volatility, double numeraire);

private:
    QUARISMA_DELETE_CLASS(bachelier);
};
}  // namespace quarisma
