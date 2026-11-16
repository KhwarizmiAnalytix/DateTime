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

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "model/black_scholes.h"
#include "util/logger.h"
#include "quarismaTest.h"

namespace quarisma
{
class AmericanOptionPricer
{
public:
    /**
     * Constructor for American option pricer
     * @param S0 Initial stock price
     * @param K Strike price
     * @param r Risk-free rate
     * @param sigma Volatility
     * @param T Time to maturity in years
     * @param dividends Vector of dividend amounts and times
     */
    struct Dividend
    {
        double amount;
        double time;
    };

    AmericanOptionPricer(
        double                       S0,
        double                       K,
        double                       r,
        double                       sigma,
        double                       T,
        const std::vector<Dividend>& dividends = {})
        : S0_(S0), K_(K), r_(r), sigma_(sigma), T_(T), dividends_(dividends)
    {
    }

    /**
     * Price American option using Binomial Tree method
     * @param isCall true for call option, false for put option
     * @param steps number of time steps in tree
     * @return option price
     */
    double priceBinomial(bool isCall, size_t steps = 1000)
    {
        double dt = T_ / steps;
        double u  = std::exp(sigma_ * std::sqrt(dt));
        double d  = 1.0 / u;
        double p  = (std::exp(r_ * dt) - d) / (u - d);

        // Initialize stock price tree
        std::vector<std::vector<double>> S(steps + 1, std::vector<double>(steps + 1));
        S[0][0] = S0_;

        // Build stock price tree
        for (size_t i = 1; i <= steps; ++i)
        {
            for (size_t j = 0; j <= i; ++j)
            {
                S[i][j] = S0_ * std::pow(u, i - j) * std::pow(d, j);

                // Apply dividends
                for (const auto& div : dividends_)
                {
                    if (i * dt >= div.time)
                    {
                        S[i][j] -= div.amount * std::exp(-r_ * (div.time - i * dt));
                    }
                }
            }
        }

        // Initialize option value tree
        std::vector<std::vector<double>> V(steps + 1, std::vector<double>(steps + 1));

        // Terminal payoff
        for (size_t j = 0; j <= steps; ++j)
        {
            V[steps][j] =
                isCall ? std::max(0.0, S[steps][j] - K_) : std::max(0.0, K_ - S[steps][j]);
        }

        // Backward induction
        double df = std::exp(-r_ * dt);
        for (size_t i = steps - 1; i != size_t(-1); --i)
        {
            for (size_t j = 0; j <= i; ++j)
            {
                // Expected value (European component)
                double continuation = df * (p * V[i + 1][j] + (1 - p) * V[i + 1][j + 1]);

                // Early exercise value
                double exercise =
                    isCall ? std::max(0.0, S[i][j] - K_) : std::max(0.0, K_ - S[i][j]);

                // American option value is max of continuation and early exercise
                V[i][j] = std::max(continuation, exercise);
            }
        }

        return V[0][0];
    }

    /**
     * Price American option using Finite Difference method
     * @param isCall true for call option, false for put option
     * @param S_steps number of stock price steps
     * @param T_steps number of time steps
     * @return option price
     */
    double priceFiniteDifference(bool isCall, size_t S_steps = 100, size_t T_steps = 100)
    {
        double dS = 4.0 * S0_ / S_steps;  // Stock price step
        double dt = T_ / T_steps;         // Time step

        // Initialize grid
        std::vector<std::vector<double>> V(S_steps + 1, std::vector<double>(T_steps + 1));
        std::vector<double>              S(S_steps + 1);

        // Set up stock price grid
        for (size_t i = 0; i <= S_steps; ++i)
        {
            S[i] = i * dS;
        }

        // Terminal conditions
        for (size_t i = 0; i <= S_steps; ++i)
        {
            V[i][T_steps] = isCall ? std::max(0.0, S[i] - K_) : std::max(0.0, K_ - S[i]);
        }

        // Boundary conditions
        for (size_t j = 0; j <= T_steps; ++j)
        {
            if (isCall)
            {
                V[0][j]       = 0;
                V[S_steps][j] = S[S_steps] - K_ * std::exp(-r_ * (T_ - j * dt));
            }
            else
            {
                V[0][j]       = K_ * std::exp(-r_ * (T_ - j * dt));
                V[S_steps][j] = 0;
            }
        }

        // Interior points - backward in time
        for (size_t j = T_steps - 1; j != size_t(-1); --j)
        {
            for (size_t i = 1; i < S_steps; ++i)
            {
                double a = 0.5 * dt * (sigma_ * sigma_ * i * i + r_ * i);
                double b = 0.25 * dt * sigma_ * sigma_ * i * i;
                double c = 1.0 - dt * (sigma_ * sigma_ * i * i + r_);

                // Explicit finite difference
                V[i][j] =
                    a * V[i + 1][j + 1] + b * (V[i + 1][j + 1] - 2 * V[i][j + 1] + V[i - 1][j + 1]);

                // Handle early exercise
                double exercise = isCall ? std::max(0.0, S[i] - K_) : std::max(0.0, K_ - S[i]);
                V[i][j]         = std::max(V[i][j], exercise);

                // Apply dividend adjustments
                for (const auto& div : dividends_)
                {
                    if (j * dt <= div.time && (j + 1) * dt > div.time)
                    {
                        V[i][j] -= div.amount * std::exp(-r_ * (div.time - j * dt));
                    }
                }
            }
        }

        // Interpolate to get price at S0
        size_t i      = static_cast<size_t>(S0_ / dS);
        double weight = (S0_ - i * dS) / dS;
        return (1 - weight) * V[i][0] + weight * V[i + 1][0];
    }

private:
    double                S0_;         // Initial stock price
    double                K_;          // Strike price
    double                r_;          // Risk-free rate
    double                sigma_;      // Volatility
    double                T_;          // Time to maturity
    std::vector<Dividend> dividends_;  // Vector of dividends
};

// Example usage:
void example()
{
    // Parameters
    double S0    = 100.0;  // Initial stock price
    double K     = 100.0;  // Strike price
    double r     = 0.05;   // Risk-free rate
    double sigma = 0.20;   // Volatility
    double T     = 1.0;    // Time to maturity (1 year)

    // Create dividend schedule
    std::vector<AmericanOptionPricer::Dividend> dividends = {
        {2.0, 0.25},  // $2 dividend in 3 months
        {2.0, 0.75}   // $2 dividend in 9 months
    };

    // Create pricer
    AmericanOptionPricer pricer(S0, K, r, sigma, T, dividends);

    // Price using both methods
    bool   isCall         = true;
    double price_binomial = pricer.priceBinomial(isCall);
    double price_fd       = pricer.priceFiniteDifference(isCall);
}
}  // namespace quarisma

QUARISMATEST(Util, BlackScholes)
{
    START_LOG_TO_FILE_NAME(BlackScholes);

    quarisma::example();

    const double spot      = 1.;
    const double strike    = 1.01;
    const double expiry    = 5.;
    const double vol       = 0.1;
    const double numeraire = 1.;

    {
        EXPECT_EQ(
            quarisma::black_scholes::implied_volatility(spot, strike, expiry, 0.0, numeraire, 1.), 0);

        quarisma::black_scholes::price(spot, spot, expiry, vol, numeraire, 1);
        quarisma::black_scholes::price(spot, spot, expiry, vol, numeraire, -1);

        QUARISMA_UNUSED const auto p_1 =
            quarisma::black_scholes::price(spot, strike, expiry, vol, numeraire, 1);

        const auto p = quarisma::black_scholes::price(spot, strike, expiry, vol, numeraire, -1);

        quarisma::black_scholes::delta(spot, strike, expiry, vol, 1);
        quarisma::black_scholes::delta(spot, strike, expiry, vol, -1);

        quarisma::black_scholes::gamma(spot, strike, expiry, vol);
        quarisma::black_scholes::vega(spot, strike, expiry, vol);

        quarisma::black_scholes::probability(spot, spot, expiry, vol, 1.);
        quarisma::black_scholes::density(spot, spot, expiry, vol, 1., 1.);

        // special cases:
        constexpr double epsilon = std::numeric_limits<double>::epsilon();

        quarisma::black_scholes::implied_volatility(epsilon, spot, expiry, p, numeraire, -1.);
        quarisma::black_scholes::implied_volatility(epsilon, epsilon, expiry, p, numeraire, -1.);
        quarisma::black_scholes::implied_volatility(epsilon, epsilon, epsilon, p, numeraire, -1.);
        quarisma::black_scholes::implied_volatility(spot, epsilon, expiry, p, numeraire, -1.);
        quarisma::black_scholes::implied_volatility(spot, epsilon, epsilon, p, numeraire, -1.);
        quarisma::black_scholes::implied_volatility(spot, spot, epsilon, p, numeraire, -1.);
    }
    {
        std::array<double, 10> strikes_ratios = {
            std::numeric_limits<double>::epsilon(),
            0.10,
            0.25,
            0.50,
            0.75,
            1.,
            1.10,
            1.25,
            1.50,
            200.0};

        std::array<double, 19> expiries = {
            std::numeric_limits<double>::epsilon(),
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

        std::array<double, 14> volatilities = {
            std::numeric_limits<double>::epsilon(),
            0.0001,
            0.005,
            0.001,
            0.05,
            0.01,
            0.05,
            0.1,
            0.25,
            0.5,
            0.75,
            0.8,
            0.9,
            1.};

        const double numeraire = 1.;

        double max_error_call = 0;
        double max_error_put  = 0.;
        for (const auto sigma : volatilities)
            for (const auto e : expiries)
                for (const auto strike_ratio : strikes_ratios)
                {
                    double k = spot * strike_ratio;
                    {
                        double p = quarisma::black_scholes::price(spot, k, e, sigma, numeraire, 1.);

                        double sigma_implied =
                            quarisma::black_scholes::implied_volatility(spot, k, e, p, numeraire, 1.);

                        double p_implied =
                            quarisma::black_scholes::price(spot, k, e, sigma_implied, numeraire, 1.);

                        if (strike_ratio < strikes_ratios.back())
                            max_error_call = std::fmax(std::fabs(p - p_implied), max_error_call);
                    }
                    {
                        double p = quarisma::black_scholes::price(spot, k, e, sigma, numeraire, -1.);
                        double sigma_implied = quarisma::black_scholes::implied_volatility(
                            spot, k, e, p, numeraire, -1., 0.);

                        double p_implied =
                            quarisma::black_scholes::price(spot, k, e, sigma_implied, numeraire, -1.);

                        if (strike_ratio < strikes_ratios.back())
                            max_error_put = std::fmax(std::fabs(p - p_implied), max_error_put);
                    }
                }

        EXPECT_LE(max_error_call, 4. * std::numeric_limits<double>::epsilon());
        EXPECT_LE(max_error_put, 4. * std::numeric_limits<double>::epsilon());

        if (max_error_call > 4. * std::numeric_limits<double>::epsilon())
            QUARISMA_LOGF(INFO, "max error for call price: %.1e", max_error_call);

        if (max_error_put > 4. * std::numeric_limits<double>::epsilon())
            QUARISMA_LOGF(INFO, "max error for put price: %.1e", max_error_put);
    }

    auto k0 = quarisma::black_scholes::strike_from_delta(
        0.10, spot, expiry, 0.12, 1, quarisma::delta_quote_enum::DOMESTIC_DOMESTIC);

    auto k1 = quarisma::black_scholes::strike_from_delta(
        0.10, spot, expiry, 0.12, 1, quarisma::delta_quote_enum::DOMESTIC_FOREING);

    auto k2 = quarisma::black_scholes::strike_from_delta(
        0.10, spot, expiry, 0.12, 1, quarisma::delta_quote_enum::FOREING_DOMESTIC);

    auto k3 = quarisma::black_scholes::strike_from_delta(
        0.10, spot, expiry, 0.12, 1, quarisma::delta_quote_enum::FOREING_FOREING);

    END_LOG_TO_FILE_NAME(BlackScholes);

    END_TEST();
}
