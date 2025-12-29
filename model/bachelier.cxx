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

#include "model/bachelier.h"

#include <cassert>
#include <cmath>
#include <limits>

#include "common/constants.h"
#include "distribution/normal_distribution.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
double bachelier::price(
    double forward,
    double strike,
    double expiry,
    double volatility,
    double numerair,
    double is_call)
{
    // QUARISMA_LOGF(INFO, "First stage");

    QUARISMA_CHECK(
        forward > 0 || numerair > 0 || strike > 0 || expiry > 0 || volatility > 0,
        " forward is negative ",
        forward,
        strike,
        expiry,
        volatility,
        numerair);

    assert(is_call == 1 || is_call == -1);

    const auto sqrt_variance = volatility * std::sqrt(expiry);
    if (quarisma::is_almost_zero(sqrt_variance))
    {
        return std::fmax(is_call * (forward - strike), 0.);
    }

    const auto x = is_call * (forward - strike) / sqrt_variance;

    return numerair * sqrt_variance *
           (normal_distribution::density(x) + x * normal_distribution::cdf(x));
}

//-----------------------------------------------------------------------------
double bachelier::delta(
    double forward,
    double strike,
    double expiry,
    double volatility,
    double numeraire,
    double is_call)
{
    assert(is_call == 1. || is_call == -1.);

    const auto sqrt_variance = volatility * std::sqrt(expiry);
    const auto x             = is_call * (forward - strike) / sqrt_variance;
    return is_call * numeraire * normal_distribution::cdf(x);
}

//-----------------------------------------------------------------------------
double bachelier::gamma(
    double forward, double strike, double expiry, double volatility, double numeraire)
{
    const auto sqrt_variance = volatility * std::sqrt(expiry);
    const auto x             = (forward - strike) / sqrt_variance;
    return numeraire / sqrt_variance * normal_distribution::density(x);
}

//-----------------------------------------------------------------------------
double bachelier::vega(
    double forward, double strike, double expiry, double volatility, double numeraire)
{
    const auto sqrt_variance = volatility * std::sqrt(expiry);
    const auto x             = (forward - strike) / sqrt_variance;
    return numeraire * std::sqrt(expiry) * normal_distribution::density(x);
}

//-----------------------------------------------------------------------------
//============================================================
// http://www.jaeckel.org/ImpliedNormalVolatility.pdf
// price=var*(n(x)+sign*x*normal_distribution::cdf(sign*x));
//============================================================
double bachelier::implied_volatility(
    double forward, double strike, double expiry, double price, double numeraire, double is_call)
{
    assert(is_call == 1. || is_call == -1.);
    if (quarisma::is_almost_zero(price))
    {
        return 0.;
    }

    auto y = (forward - strike);
    if (quarisma::is_almost_zero(y))
    {
        return constants::SQRT_2PI * price / (sqrt(expiry) * numeraire);
    }

    auto p = (price / numeraire - fmax(is_call * y, 0.));
    if (quarisma::is_almost_zero(p))
    {
        return 0.;
    }

    QUARISMA_CHECK(p > 0., "Call-put parity broken ", p);

    p = -fabs(p / y);

    double root = 0.;
    if (p < -0.001882039271)
    {
        const auto h   = 1. / (p - 0.5);
        const auto h_2 = h * h;

        root = h * (constants::INVERSE_SQRT_2PI +
                    h_2 *
                        (0.032114372355 -
                         h_2 * (0.016969777977 - h_2 * (2.6207332461E-3 - 9.6066952861E-5 * h_2))) /
                        (1 - h_2 * (0.6635646938 - h_2 * (0.14528712196 - 0.010472855461 * h_2))));
    }
    else
    {
        const auto h = sqrt(-log(-p));
        root = (9.4883409779 - h * (9.6320903635 - h * (0.58556997323 + 2.1464093351 * h))) /
               (1. - h * (0.65174820867 + h * (1.5120247828 + 6.6437847132E-5 * h)));
    }

    const auto q =
        root * (normal_distribution::cdf(root) - p) / normal_distribution::density(root) + 1.;

    const auto root2 = root * root;

    root *=
        (1. +
         q * (2. - q * (2. + root2)) /
             (2. + q * (-4. + (2. * q + root2 * (-2. + q * (1. + constants::ONE_THIRD * root2))))));

    return fabs(y / (root * sqrt(expiry)));
}
}  // namespace quarisma
