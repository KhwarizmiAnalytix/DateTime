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

#include <array>
#include <cmath>
#include <limits>

#include "model/bachelier.h"
#include "util/logger.h"
#include "quarismaTest.h"
#include "quarismaTesting.h"

namespace
{
int test_bachelier()
{
    const double spot      = 1.;
    const double expiry    = 5.;
    const double vol       = 0.1;
    const double numeraire = 1.;

    EXPECT_EQ(quarisma::bachelier::implied_volatility(spot, spot, expiry, 0.0, numeraire, 1.), 0);

    quarisma::bachelier::price(spot, spot, expiry, vol, numeraire, 1);
    quarisma::bachelier::price(spot, spot, expiry, vol, numeraire, -1);

    quarisma::bachelier::delta(spot, spot, expiry, vol, numeraire, 1);
    quarisma::bachelier::delta(spot, spot, expiry, vol, numeraire, -1);

    quarisma::bachelier::gamma(spot, spot, expiry, vol, numeraire);
    quarisma::bachelier::vega(spot, spot, expiry, vol, numeraire);

    return quarisma::quarismaTesting::PASSED;
}

int test_bachelier_implied_volatility()
{
    const double spot = 1.;

    std::array<double, 9> strikes_ratios = {0.10, 0.25, 0.50, 0.75, 1., 1.10, 1.25, 1.50, 2.};

    std::array<double, 18> expiries = {
        1. / 365.,
        7. / 365.,
        30. / 365.,
        0.25,
        0.50,
        0.75,
        1.,
        2.,
        3.,
        5.,
        7.,
        10.,
        15.,
        20,
        25.,
        30.,
        40.,
        60};

    std::array<double, 13> volatilities = {
        0.0001, 0.005, 0.001, 0.05, 0.01, 0.05, 0.1, 0.25, 0.5, 0.75, 0.8, 0.9, 1.};

    const double numeraire = 1.;

    double max_error_call = 0;
    double max_error_put  = 0.;
    for (const auto sigma : volatilities)
        for (const auto expiry : expiries)
            for (const auto strike_ratio : strikes_ratios)
            {
                const auto k = spot * strike_ratio;
                {
                    const auto p = quarisma::bachelier::price(spot, k, expiry, sigma, numeraire, 1.);

                    const auto sigma_implied =
                        quarisma::bachelier::implied_volatility(spot, k, expiry, p, numeraire, 1.);

                    const auto p_implied =
                        quarisma::bachelier::price(spot, k, expiry, sigma_implied, numeraire, 1.);

                    max_error_call = std::fmax(std::fabs(p - p_implied), max_error_call);
                }
                {
                    const auto p = quarisma::bachelier::price(spot, k, expiry, sigma, numeraire, -1.);
                    const auto sigma_implied =
                        quarisma::bachelier::implied_volatility(spot, k, expiry, p, numeraire, -1.);

                    const auto p_implied =
                        quarisma::bachelier::price(spot, k, expiry, sigma_implied, numeraire, -1.);

                    max_error_put = std::fmax(std::fabs(p - p_implied), max_error_put);
                }
            }

    EXPECT_LT(max_error_call, 10. * std::numeric_limits<double>::epsilon());
    EXPECT_LT(max_error_put, 10. * std::numeric_limits<double>::epsilon());

    if (max_error_call > 4. * std::numeric_limits<double>::epsilon())
        QUARISMA_LOGF(INFO, "max error for call price: %.1e", max_error_call);

    if (max_error_put > 4. * std::numeric_limits<double>::epsilon())
        QUARISMA_LOGF(INFO, "max error for put price: %.1e", max_error_put);

    return quarisma::quarismaTesting::PASSED;
}

}  // namespace

QUARISMATEST(Util, Bachelier)
{
    START_LOG_TO_FILE_NAME(Bachelier);

    test_bachelier();
    test_bachelier_implied_volatility();

    END_LOG_TO_FILE_NAME(Bachelier);

    END_TEST();
}
