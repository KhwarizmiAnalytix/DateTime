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

#include <limits>  // for numeric_limits

#include "UtilModule.h"     // for UTIL_API
#include "common/macros.h"  // for QUARISMA_DELETE_CLASS
#include "model/option_types.h"

namespace quarisma
{
class black_scholes
{
public:
    UTIL_API static double implied_volatility(
        double forward,
        double strike,
        double expiry,
        double price,
        double numeraire,
        double call_or_put,
        double tolerance     = std::numeric_limits<double>::epsilon(),
        int    max_iteration = 20);

    UTIL_API static double price(
        double forward,
        double strike,
        double expiry,
        double volatility,
        double numeraire,
        double is_call);

    UTIL_API static double strike_from_delta(
        double           delta,
        double           forward,
        double           expiry,
        double           volatility,
        double           is_call,
        delta_quote_enum type);

    UTIL_API static double delta(
        double forward, double strike, double expiry, double volatility, double is_call);

    UTIL_API static double gamma(double forward, double strike, double expiry, double volatility);

    UTIL_API static double vega(double forward, double strike, double expiry, double volatility);

    UTIL_API static double density(
        double forward,
        double strike,
        double expiry,
        double volatility,
        double dvol_dK,
        double d2vol_dK2);

    UTIL_API static double probability(
        double forward, double strike, double expiry, double volatility, double dvol_dK);

private:
    QUARISMA_DELETE_CLASS(black_scholes);
};
}  // namespace quarisma
