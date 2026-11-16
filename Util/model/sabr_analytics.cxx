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

#include "model/sabr_analytics.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "common/constants.h"
#include "common/discretization.h"
#include "common/polynomial_solver.h"
#include "model/bachelier.h"
#include "model/black_scholes.h"
#include "terminals/vector.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
double sabr_analytics::normal_volatility(
    const double forward,
    const double strike,
    const double expiryTime,
    const double alpha,
    const double beta,
    const double nu,
    const double rho)
{
    // Precompute common terms
    constexpr double ONE_24TH   = 1.0 / 24.0;
    constexpr double ONE_1920TH = 1.0 / 1920.0;

    const double oneMinusBeta       = 1.0 - beta;
    const double forwardTimesStrike = forward * strike;
    const double A                  = std::pow(forwardTimesStrike, oneMinusBeta);
    const double sqrtA              = std::sqrt(A);

    // Compute logM with better numerical stability
    const double epsilon = (forward - strike) / strike;
    const double logM =
        std::abs(epsilon) < 1e-4 ? epsilon - 0.5 * epsilon * epsilon : std::log(forward / strike);

    // Optimize z calculation
    const double nuOverAlpha = nu / alpha;
    const double z           = nuOverAlpha * sqrtA * logM;

    // Optimize B calculation
    const double zSquared = z * z;
    const double B        = 1.0 + zSquared - 2.0 * rho * z;

    // Precompute squares
    const double logMSquared         = logM * logM;
    const double oneMinusBetaSquared = oneMinusBeta * oneMinusBeta;
    const double C                   = oneMinusBetaSquared * logMSquared;

    // Optimize E calculation using precomputed squares
    const double E = (1.0 + logMSquared * ONE_24TH + logMSquared * logMSquared * ONE_1920TH) /
                     (1.0 + C * ONE_24TH + C * C * ONE_1920TH);

    // Optimize d calculation
    const double rhoSquared   = rho * rho;
    const double nuSquared    = nu * nu;
    const double alphaSquared = alpha * alpha;

    const double d = 1.0 + expiryTime * ((-beta * (2.0 - beta) * alphaSquared) / (24.0 * A) +
                                         (0.25 * rho * beta * nu * alpha) / sqrtA +
                                         ((2.0 - 3.0 * rhoSquared) * nuSquared * ONE_24TH));

    // Optimize multiplier calculation
    const double multiplier =
        (zSquared > std::numeric_limits<double>::epsilon() * 10.0)
            ? z / std::log((std::sqrt(B) + z - rho) / (1.0 - rho))
            : 1.0 - 0.5 * rho * z - (3.0 * rhoSquared - 2.0) * zSquared * (1.0 / 12.0);

    // Final calculation
    return alpha * std::pow(forwardTimesStrike, beta * 0.5) * E * multiplier * d;
}

//-----------------------------------------------------------------------------
double sabr_analytics::alpha(
    double sigma_atm, double forward, double expiry, double beta, double nu, double rho)
{  // Derived constants
    double tmp = 1.0 - beta;
    double a   = expiry * tmp * tmp / (24.0 * std::pow(forward, 2.0 * tmp));
    double b   = expiry * rho * nu * tmp / (4. * std::pow(forward, tmp));
    double c   = 1.0 + expiry * (2.0 - 3.0 * rho * rho) * nu * nu / 24.0;
    double x   = -sigma_atm / std::pow(forward, beta);

    b /= a;
    c /= a;
    x /= a;

    return std::max(polynomial_solver::third_degree_polynomial_solver(b, c, x), 0.00001);
}

//-----------------------------------------------------------------------------
void sabr_analytics::build_strike_transformed_grid(
    double* output,
    int&    j0,
    double& h,
    double  alpha,
    double  rho,
    double  vol_of_vol,
    size_t  N,
    double  z_min,
    double  z_max)
{
    vol_of_vol /= alpha;

    QUARISMA_CHECK_DEBUG(z_min < z_max);

    double x_min = -sabr_analytics::x_sabr(rho, -vol_of_vol * z_min);
    double x_max = -sabr_analytics::x_sabr(rho, -vol_of_vol * z_max);

    if (-z_min > 10. * z_max)  // for very small beta
    {
        x_min = std::max(x_min, -x_max);
    }

    const auto h0 = (x_max - x_min) / static_cast<double>(N - 2);

    j0 = static_cast<int>(std::ceil(-x_min / h0));

    h = -x_min / (static_cast<double>(j0) - 0.5);

    x_max = static_cast<double>(N - 1) * h + x_min;

    const auto tmp = 1. / vol_of_vol;

    for (int i = 0; i < N; ++i)
    {
        output[i] = -tmp * invers_x_sabr(rho, -(x_min + (i - 0.5) * h));

#ifndef NDEBUG
        auto x = -x_sabr(rho, -output[i] / tmp);
        QUARISMA_CHECK_DEBUG(
            is_almost_zero(x, 1e-9) || is_almost_zero((x_min + (i - 0.5) * h) / x - 1., 1e-8));
#endif  // !NDEBUG
    }

    h /= (vol_of_vol * alpha);

    output[0]     = -tmp * invers_x_sabr(rho, -x_min);
    output[N - 1] = -tmp * invers_x_sabr(rho, -x_max);

    auto x = -x_sabr(rho, -output[N - 1] * vol_of_vol);
    x += 0.;
}

//-----------------------------------------------------------------------------
void sabr_analytics::build_strike_grid_uniform(
    double* strikes, int& j0, double forward, size_t N, double min_strike, double max_strike)
{
    QUARISMA_CHECK_DEBUG(min_strike < max_strike);

    const auto f_max = max_strike;
    const auto f_min = min_strike;
    const auto h0    = (f_max - f_min) / static_cast<double>(N - 2);

    j0 = static_cast<int>(std::ceil((forward - f_min) / h0));

    discretization::uniform(strikes, N, f_min, f_max, forward, j0, true);
    strikes[j0] = forward;
}

}  // namespace quarisma
