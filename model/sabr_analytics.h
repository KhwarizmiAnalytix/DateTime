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

#include <cmath>

#include "UtilModule.h"
#include "common/macros.h"

namespace quarisma
{
template <typename T>
class vector;

class sabr_analytics
{
public:
    UTIL_API static double normal_volatility(
        double forward,
        double strike,
        double expiryTime,
        double alpha,
        double beta,
        double nu,
        double rho);

    UTIL_API static double alpha(
        double sigma_atm, double forward, double T, double beta, double nu, double rho);

    //-----------------------------------------------------------------------------
    //tex:
    //\[
    //    x(\xi) = \log \left( \frac{\sqrt{1 - \rho ^ 2 + \left( \rho - \xi \right) ^ 2} -
    //                   (\rho - \xi)} { 1 - \rho } \right)
    //\]
    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE static double x_sabr(double rho, double xi)
    {
        auto tmp = (1 + rho) / (sqrt(1. - 2. * rho * xi + xi * xi) + rho - xi);
        return std::log(tmp);
    }

    //-----------------------------------------------------------------------------
    //tex:
    //\[
    //\xi = \left( \sinh(x) + \rho(1-\cosh(x) ) \right)
    // \]

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE static double invers_x_sabr(double rho, double x)
    {
        return (sinh(x) + rho * (1. - cosh(x)));
    }

    UTIL_API static void build_strike_transformed_grid(
        double* output,
        int&    j0,
        double& h,
        double  alpha,
        double  rho,
        double  vol_of_vol,
        size_t  N,
        double  z_min,
        double  z_max);

    UTIL_API static void build_strike_grid_uniform(
        double* strikes, int& j0, double forward, size_t N, double min_strike, double max_strike);

private:
    QUARISMA_DELETE_CLASS(sabr_analytics);
};
}  // namespace quarisma
