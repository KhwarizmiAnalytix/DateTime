
#include <cmath>
#include <functional>
#include <iostream>
#include <vector>

#include "AnalyticsHelper.h"
#include "common/constants.h"
#include "common/discretization.h"
#include "common/runge_kutta_solver.h"
#include "common/tridiagonal_operations.h"
#include "model/black_scholes.h"
#include "quarismaTest.h"
/*
using namespace quarisma;

constexpr double TOLERANCE = 2.e-4;

void setupSabrPdeAnalytics(
    quarisma::sabr_pde_analytics*& sabr,
    double&                      expiry,
    double&                      forward,
    double&                      alpha,
    double&                      beta,
    double&                      nu,
    double&                      rho,
    double&                      shift,
    size_t&                      N,
    size_t&                      timesteps,
    size_t&                      nd)
{
    expiry    = 5.0;
    forward   = 1.0;
    alpha     = 0.2;
    beta      = 0.5;
    nu        = 0.3;
    rho       = -0.2;
    shift     = 0.0;
    N         = 100;
    timesteps = 5;
    nd        = 4;

    sabr = new quarisma::sabr_pde_analytics_classic(
        expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);
}

void testOptionPricing(
    quarisma::density_smoothing_type smoothing_type,
    double                         expected_price,
    bool                           is_call,
    double                         strike_multiplier = 1.0)
{
    quarisma::sabr_pde_analytics* sabr;
    double                      expiry, forward, alpha, beta, nu, rho, shift;
    size_t                      N, timesteps, nd;
    setupSabrPdeAnalytics(sabr, expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);

    double              strike = forward * strike_multiplier;
    std::vector<double> smoothing_parameters(N, 0.0);
    double              price = sabr->price(strike, is_call, smoothing_type, smoothing_parameters);

    QUARISMA_LOG(
        INFO,
        "PDE Sabr price: " << price << " expected " << expected_price << " tolerance "
                           << TOLERANCE);
    EXPECT_NEAR(price, expected_price, TOLERANCE);

    delete sabr;
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, InitializationTest)
{
    quarisma::sabr_pde_analytics* sabr;
    double                      expiry, forward, alpha, beta, nu, rho, shift;
    size_t                      N, timesteps, nd;
    setupSabrPdeAnalytics(sabr, expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);

    EXPECT_EQ(sabr->density().size(), N);
    EXPECT_EQ(sabr->strikes().size(), N);

    delete sabr;
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, ValidationTest)
{
    // Test invalid expiry
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(-1.0, 1.0, 0.2, 0.5, 0.3, -0.2, 0.0, 100, 5, 4));

    // Test invalid forward rate
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, -1.0, 0.2, 0.5, 0.3, -0.2, 0.0, 100, 5, 4));

    // Test invalid alpha
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, -0.2, 0.5, 0.3, -0.2, 0.0, 100, 5, 4));

    // Test invalid beta
    //ASSERT_ANY_THROW(quarisma::sabr_pde_analytics(5.0, 1.0, 0.2, 1.5, 0.3, -0.2, 0.0, 100, 5, 4));

    // Test invalid nu
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, 0.2, 0.5, -0.3, -0.2, 0.0, 100, 5, 4));

    // Test invalid rho
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, 0.2, 0.5, 0.3, -1.5, 0.0, 100, 5, 4));

    // Test invalid shift
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, 0.2, 0.5, 0.3, -0.2, -0.1, 100, 5, 4));

    // Test invalid N
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, 0.2, 0.5, 0.3, -0.2, 0.0, 0, 5, 4));

    // Test invalid timesteps
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, 0.2, 0.5, 0.3, -0.2, 0.0, 100, 0, 4));

    // Test invalid nd
    ASSERT_ANY_THROW(
        quarisma::sabr_pde_analytics_classic(5.0, 1.0, 0.2, 0.5, 0.3, -0.2, 0.0, 100, 5, 0));
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceAtTheMoneyCallOptionMidpoint)
{
    testOptionPricing(quarisma::density_smoothing_type::MIDPOINT, 0.181930, true);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepInTheMoneyCallOptionMidpoint)
{
    testOptionPricing(quarisma::density_smoothing_type::MIDPOINT, 0.52969384890349325, true, 0.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyCallOptionMidpoint)
{
    testOptionPricing(quarisma::density_smoothing_type::MIDPOINT, 0.044445399626708820, true, 1.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceAtTheMoneyCallOptionLinear)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEAR, 0.181930, true);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepInTheMoneyCallOptionLinear)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEAR, 0.52969384918332696, true, 0.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyCallOptionLinear)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEAR, 0.044445399626708820, true, 1.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceAtTheMoneyCallOptionLinearC0)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEARC0, 0.19482978062364403, true);
}
QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepInTheMoneyCallOptionLinearC0)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEARC0, 0.55133885353183021, true, 0.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyCallOptionLinearC0)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEARC0, 0.048990489813568391, true, 1.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceAtTheMoneyPutOptionLinearC0)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEARC0, 0.19482978062364403, false);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceAtTheMoneyPutOptionLinear)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEAR, 0.181930, false);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceAtTheMoneyPutOptionMidpoint)
{
    testOptionPricing(quarisma::density_smoothing_type::MIDPOINT, 0.18193000726269781, false);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepInTheMoneyPutOption)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEARC0, 0.54899048981356835, false, 1.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyPutOption)
{
    testOptionPricing(quarisma::density_smoothing_type::LINEARC0, 0.051338853531830209, false, 0.5);
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, DensityAndDiscretizationTest)
{
    quarisma::sabr_pde_analytics* sabr;
    double                      expiry, forward, alpha, beta, nu, rho, shift;
    size_t                      N, timesteps, nd;
    setupSabrPdeAnalytics(sabr, expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);

    const auto& density = sabr->density();
    const auto& strikes = sabr->strikes();

    EXPECT_EQ(density.size(), N);
    EXPECT_EQ(strikes.size(), N);

    double density_sum = std::accumulate(density.begin(), density.end(), 0.0);
    EXPECT_NEAR(density_sum, 0.96993784835023511, TOLERANCE);

    delete sabr;
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, ZeroVolatilityTest)
{
    quarisma::sabr_pde_analytics* sabr;
    double                      expiry    = 5.0;
    double                      forward   = 1.0;
    double                      alpha     = 0.000000001;
    double                      beta      = 0.5;
    double                      nu        = 0.000000001;
    double                      rho       = -0.2;
    double                      shift     = 0.0;
    size_t                      N         = 100;
    size_t                      timesteps = 5;
    size_t                      nd        = 4;

    sabr = new quarisma::sabr_pde_analytics_classic(
        expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);

    double              strike  = forward;
    bool                is_call = true;
    std::vector<double> smoothing_parameters(N, 0.0);
    double              price = sabr->price(
        strike, is_call, quarisma::density_smoothing_type::LINEARC0, smoothing_parameters);

    EXPECT_NEAR(price, std::max(forward - strike, 0.0), TOLERANCE);

    delete sabr;
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, EdgeRhoTest)
{
    quarisma::sabr_pde_analytics* sabr;
    double                      expiry    = 5.0;
    double                      forward   = 1.;
    double                      alpha     = 0.2;
    double                      beta      = 0.5;
    double                      nu        = 0.3;
    double                      rho       = 0.9999;
    double                      shift     = 0.0;
    size_t                      N         = 100;
    size_t                      timesteps = 5;
    size_t                      nd        = 4;

    sabr = new quarisma::sabr_pde_analytics_classic(
        expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);

    double              strike  = forward;
    bool                is_call = true;
    std::vector<double> smoothing_parameters(N, 0.0);
    double              price = sabr->price(
        strike, is_call, quarisma::density_smoothing_type::LINEARC0, smoothing_parameters);

    EXPECT_NEAR(price, 0.29038069294091551, TOLERANCE);

    delete sabr;
}

QUARISMATEST_VOID(SabrPdeAnalyticsTest, EdgeBetaTest)
{
    quarisma::sabr_pde_analytics* sabr;
    double                      expiry    = 5.0;
    double                      forward   = 1.0;
    double                      alpha     = 0.2;
    double                      beta      = 1.0;
    double                      nu        = 0.3;
    double                      rho       = -0.2;
    double                      shift     = 0.0;
    size_t                      N         = 100;
    size_t                      timesteps = 5;
    size_t                      nd        = 4;

    sabr = new quarisma::sabr_pde_analytics_classic(
        expiry, forward, alpha, beta, nu, rho, shift, N, timesteps, nd);

    double              strike  = forward;
    bool                is_call = true;
    std::vector<double> smoothing_parameters(N, 0.0);
    double              price = sabr->price(
        strike, is_call, quarisma::density_smoothing_type::LINEARC0, smoothing_parameters);

    EXPECT_NEAR(price, 0.19462039904271003, TOLERANCE);  // rough estimate for ATM price

    delete sabr;
}*/

QUARISMATEST(Util, SabrPDE)
{
#if 0
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, InitializationTest)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, ValidationTest)

    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceAtTheMoneyCallOptionLinear)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepInTheMoneyCallOptionLinear)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyCallOptionLinear)

    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceAtTheMoneyCallOptionMidpoint)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepInTheMoneyCallOptionMidpoint)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyCallOptionMidpoint)

    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceAtTheMoneyCallOptionLinearC0)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepInTheMoneyCallOptionLinearC0)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyCallOptionLinearC0)

    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceAtTheMoneyPutOptionLinearC0)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceAtTheMoneyPutOptionLinear)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceAtTheMoneyPutOptionMidpoint)

    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepInTheMoneyPutOption)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, PriceDeepOutOfTheMoneyPutOption)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, DensityAndDiscretizationTest)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, ZeroVolatilityTest)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, EdgeRhoTest)
    QUARISMATEST_CALL(SabrPdeAnalyticsTest, EdgeBetaTest)

#endif

    END_TEST();
}
