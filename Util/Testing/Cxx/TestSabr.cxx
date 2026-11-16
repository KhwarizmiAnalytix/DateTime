#include <cmath>
#include <functional>
#include <iostream>
#include <vector>

#include "AnalyticsHelper.h"
#include "common/constants.h"
#include "common/discretization.h"
#include "common/pointer.h"
#include "common/runge_kutta_solver.h"
#include "common/tridiagonal_operations.h"
#include "model/bachelier.h"
#include "model/black_scholes.h"
#include "model/sabr_analytics.h"
#include "volatility/volatility_model/pde/volatility_model_pde_classic.h"
#include "volatility/volatility_model/volatility_model_sabr.h"
#include "volatility/volatility_model/zabr/volatility_model_zabr_classic.h"
#include "volatility/volatility_model/zabr/volatility_model_zabr_mixture.h"
#include "quarismaTest.h"

using namespace quarisma;

namespace
{
double sabr_price(
    double fwd,
    double strike,
    double expiry,
    double alpha,
    double beta,
    double nu,
    double rho,
    double shift,
    bool   is_skew_dampening)
{
    volatility_model_sabr obj(alpha, beta, rho, nu, shift, is_skew_dampening);
    return obj.price(fwd, strike, expiry, 1., 1.);
}

double implied_volatility(
    double fwd,
    double strike,
    double expiry,
    double alpha,
    double beta,
    double nu,
    double rho,
    double shift,
    bool   is_skew_dampening,
    bool   bachelier = false)
{
    volatility_model_sabr obj(alpha, beta, rho, nu, shift, is_skew_dampening);

    const auto p = obj.price(fwd, strike, expiry, 1., 1.);
    if (bachelier)
    {
        return p > 0. ? quarisma::bachelier::implied_volatility(fwd, strike, expiry, p, 1., 1.) : 0.;
    }
    return p > 0. ? quarisma::black_scholes::implied_volatility(fwd, strike, expiry, p, 1., 1.) : 0.;
}
}  // namespace

QUARISMATEST_VOID(SABR, pde_ref)
{
#if 0


    double forward   = 1.0;
    double T         = 30.0;
    double alpha     = 0.35;
    double beta      = 0.25;
    double nu        = 1.0;
    double rho       = -0.1;
    int    N         = 500;
    int    timesteps = 5;
    int    nd        = 3;

#else

    int    N = 100, timesteps = 5;
    double nd      = 5.0;
    double beta    = 0.25;
    double nu      = 1.5;
    double rho     = -0.1;
    double forward = 1.0;
    double T       = 5.0;
    double alpha   = 0.35;

#endif  // 0

    double shift = -0.0;
    double p;
    {
        const auto stdev = forward * nd * sqrt(T);
        const auto obj   = std::make_unique<volatility_model_pde_classic>(
            forward,
            T,
            alpha,
            beta,
            rho,
            nu,
            shift,
            N,
            timesteps,
            std::max(forward - stdev, shift),
            forward + stdev);

        p = obj->price(forward, forward, T, 1., 1.);

        EXPECT_LT(std::fabs(p - 0.45485016480648932), 1.e-5);
    }

    //adjust alpha

    //tex:
    //\[
    // dF_t=\sigma(F)F_t^{\beta}dW_t\\
    // \frac{dF_t}{F_0}=\sigma(F)F^{\beta-1}_0(\frac{F_t}{F_0})^{\beta}dW_t\\
    //  dS_t=\sigma(F)F^{\beta-1}_0S_t^{\beta}dW_t
    //\]

    {
        forward = 0.02;
        alpha *= pow(forward - shift, 1.0 - beta);

        const auto stdev = forward * nd * sqrt(T);
        const auto obj   = std::make_unique<volatility_model_pde_classic>(
            forward,
            T,
            alpha,
            beta,
            rho,
            nu,
            shift,
            N,
            timesteps,
            std::max(forward - stdev, shift),
            forward + stdev);

        auto p2 = obj->price(forward, forward, T, 1., 1.);
        EXPECT_LT(std::fabs(p - p2 / (forward - shift)), 1.e-10);
    }
}

QUARISMATEST_VOID(SABR, pde)
{
    double gamma     = 1.;
    double beta      = 0.25;
    double nu        = 1.0;
    double rho       = -0.1;
    double shift     = -0.001;
    int    N         = 100;
    int    timesteps = 5;
    double nd        = 2.0;
    double T         = 30.0;
    double forward   = 0.02;
    double sigma_atm = 0.004641966;

    double alpha = sabr_analytics::alpha(sigma_atm, forward, T, beta, nu, rho);

    const auto stdev = forward * nd * sqrt(T);

    auto model_sabr_pde_ptr = util::make_ptr_mutable<quarisma::volatility_model_pde_classic>(
        forward,
        T,
        alpha,
        beta,
        rho,
        nu,
        shift,
        N,
        timesteps,
        std::max(forward - stdev, shift),
        stdev);

    //=================================================== Calibration ===================================================//
    {
        std::vector<double> calib_strikes = {0.0051, 0.0099, 0.015, 0.02, 0.03, 0.0399, 0.0999};

        std::vector<double> market_vols = {
            0.004653372,
            0.00462834,
            0.004641966,
            0.004701461,
            0.004958582,
            0.005357513,
            0.008505604};

        quarisma::matrix<double> results_calib(3, calib_strikes.size());

        auto model_ptr = volatility_model_pde_classic::calibrate(
            market_vols, calib_strikes, model_sabr_pde_ptr, true, false, false);

        int i = 0;
        for (const auto& K : calib_strikes)
        {
            const double is_call = forward < K ? 1. : -1.0;

            auto p = model_ptr->price(forward, K, T, 1., is_call);

            EXPECT_GT(p, 0.);

            const auto vol = bachelier::implied_volatility(forward, K, T, p, 1.0, is_call);

            QUARISMA_UNUSED auto p_2 = bachelier::price(forward, K, T, vol, 1.0, is_call);

            results_calib[0][i] = K;
            results_calib[1][i] = market_vols[i];
            results_calib[2][i] = vol;
            i++;
        }

        quarisma::TestingSimulation::print_matrix_scaling(
            "SABR calibration (bps)",
            {" strikes ", " targets ", " model "},
            {1., 10000., 10000.},
            results_calib);
    }

    //=================================================== Density ===================================================//
    quarisma::matrix<double> results(3, N);
    quarisma::vector<double> K = results[0];

    K.deepcopy(model_sabr_pde_ptr->strikes());
    std::vector<double> strikes(K.begin(), K.end());

    quarisma::vector<double> density_sabr_pde = results[1];
    density_sabr_pde.deepcopy(model_sabr_pde_ptr->density());

    auto zabr_ptr = std::make_unique<quarisma::volatility_model_zabr_classic>(
        forward,
        T,
        volatility_model_zabr_output_enum::DENSITY,
        interpolation_enum::LINEAR,
        N,
        nd,
        alpha,
        beta,
        rho,
        nu,
        shift,
        gamma);

    quarisma::vector<double> density_zabr = results[2];

    density_zabr = zabr_ptr->model_output()->y();

#if TRANSFORMED_PDE
    //-----------------------------------------------------------------------------
    //tex:
    //\[
    //hdx = \frac{K^{-\beta}dK}{\sqrt{\alpha^2 + 2 \rho \alpha\nu z(K) + \nu^2z^2(K)}}\\
//\]

    auto dx_dK = [K, model_sabr_pde_ptr, forward](vector<double>& output)
    {
        std::transform(
            K.begin(),
            K.end(),
            output.begin(),
            [model_sabr_pde_ptr, forward](double s)
            { return model_sabr_pde_ptr->integral_inverse_volatility(forward, s); });

        output =
            fma(model_sabr_pde_ptr->vol_of_vol(),
                output,
                model_sabr_pde_ptr->rho() * model_sabr_pde_ptr->alpha());
        output = sqrt(
            model_sabr_pde_ptr->alpha() * model_sabr_pde_ptr->alpha() *
                (1 - model_sabr_pde_ptr->rho() * model_sabr_pde_ptr->rho()) +
            sqr(output));
        output = pow(K, -model_sabr_pde_ptr->beta()) / (model_sabr_pde_ptr->h() * output);
    };

    density_zabr[0]     = 0.;
    density_zabr[N - 1] = 0.;

    quarisma::vector<double> dz_dK(N);
    dx_dK(dz_dK);
    density_sabr_pde *= dz_dK;
    density_zabr *= forward;
    density_sabr_pde *= forward;
    density_sabr_pde[0] = 0.;
#else
    density_zabr *= (K[2] - K[1]);
#endif

    quarisma::TestingSimulation::print_matrix_scaling(
        "SABR density", {"strike", "SABR PDE", " ZABR "}, {100., 1., 1.}, results);

    //=================================================== Implied Vol ===================================================//
    quarisma::matrix<double> results_implied(4, N);
    results_implied[0].deepcopy(strikes);

    quarisma::vector<double> implied_vol_pde   = results_implied[1];
    quarisma::vector<double> implied_vol_zabr  = results_implied[2];
    quarisma::vector<double> implied_vol_hagan = results_implied[3];

    size_t i = 0;
    for (auto k : K)
    {
        const double is_call = forward < k ? 1. : -1.;

        //implied volatility for SABR pde
        auto&      vol = implied_vol_pde[i];
        const auto p   = model_sabr_pde_ptr->price(forward, k, T, 1, is_call);
        vol            = bachelier::implied_volatility(forward, k, T, p, 1.0, is_call);

        //implied volatility for ZABR
        const auto p_zabr   = zabr_ptr->price(forward, k, T, 1, is_call);
        implied_vol_zabr[i] = bachelier::implied_volatility(forward, k, T, p_zabr, 1.0, is_call);

        //implied volatility Hagan fomulas
        implied_vol_hagan[i] =
            sabr_analytics::normal_volatility(k, forward, T, alpha, beta, nu, rho);

        i++;
    }
    implied_vol_hagan[0] = 0.;
    quarisma::TestingSimulation::print_matrix_scaling(
        "implied normal vol",
        {"strike", "SABR PDE", " ZABR ", " Hagan "},
        {1., 10000., 10000., 10000.},
        results_implied);
}

QUARISMATEST_VOID(SABR, approximation_1)
{
    double alpha       = 0.01;
    double beta        = 0.5;
    double rho         = 0.3;
    double nu          = 0.1;
    double shift       = -0.005;
    double expiry      = 1.5;
    double fwd         = 0.015;
    double strike_up   = 0.02;
    double strike_down = 0.01;

    // negatif expiry
    {
        double negatif_expiry = -1.5;

        double vol = sabr_price(fwd, strike_up, negatif_expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_EQ(vol, 0.);

        vol = sabr_price(fwd, strike_down, negatif_expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_TRUE(quarisma::is_almost_zero(vol - (fwd - strike_down)));
    }

    // negatif fwd
    {
        double vol = sabr_price(-fwd, -strike_up, expiry, alpha, beta, nu, rho, shift, false);
        vol -= sabr_price(fwd, strike_up, expiry, alpha, beta, nu, rho, -shift, false);

        EXPECT_TRUE(quarisma::is_almost_zero(vol - (fwd - strike_down)));

        vol = sabr_price(-fwd, strike_up, expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_EQ(vol, 0.);
    }

    // normal case
    {
        double beta_normal = 0.0;

        double vol = sabr_price(fwd, strike_up, expiry, alpha, beta_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0028278636808796), 1.e-10);

        vol = sabr_price(fwd, fwd + 0.000005, expiry, alpha, beta_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0048888452269889), 1.e-10);

        vol = sabr_price(fwd, strike_down, expiry, alpha, beta_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0077604071249636), 1.e-10);

        double alpha_normal = 0.1e-10;

        vol = sabr_price(fwd, fwd, expiry, alpha_normal, beta_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.), 1.e-10);

        double nu_normal = 0.1e-5;

        vol =
            sabr_price(fwd, strike_down, expiry, alpha, beta_normal, nu_normal, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0077876316247274), 1.e-10);
    }

    // lognormal case
    // beta =1.
    {
        double beta_log_normal = 1.0;
        double nu_log_normal   = 0.0;

        double vol =
            sabr_price(fwd, fwd, expiry, alpha, beta_log_normal, nu_log_normal, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0000977198916309), 1.e-10);

        vol = sabr_price(fwd, fwd, expiry, alpha, beta_log_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0000977135933751), 1.e-10);

        vol =
            sabr_price(fwd, fwd + 0.0000001, expiry, alpha, beta_log_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0000976645787884), 1.e-10);

        vol = sabr_price(fwd, strike_up, expiry, alpha, beta_log_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol), 1.e-10);

        vol = sabr_price(fwd, strike_down, expiry, alpha, beta_log_normal, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - (fwd - strike_down)), 1.e-10);

        vol = sabr_price(fwd, fwd, expiry, alpha, beta_log_normal, nu, rho, shift, true);
        EXPECT_TRUE(std::isnan(vol));

        vol =
            sabr_price(fwd, fwd + 0.0000001, expiry, alpha, beta_log_normal, nu, rho, shift, true);
        EXPECT_TRUE(vol == 0.);

        vol = sabr_price(fwd, strike_up, expiry, alpha, beta_log_normal, nu, rho, shift, true);
        EXPECT_TRUE(is_almost_zero(vol));

        vol = sabr_price(fwd, strike_down, expiry, alpha, beta_log_normal, nu, rho, shift, true);
        EXPECT_TRUE(is_almost_zero(vol - 0.005));
    }
    // beta !=1.
    {
        double vol = sabr_price(fwd, fwd, expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0006907915387504), 1.e-10);

        vol -= sabr_price(fwd, fwd, expiry, alpha, beta, nu, rho, shift, true);
        EXPECT_LT(std::fabs(vol), 1.e-10);

        vol = sabr_price(fwd, fwd + 0.0000001, expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0006907431366311), 1.e-10);

        vol -= sabr_price(fwd, fwd + 0.0000001, expiry, alpha, beta, nu, rho, shift, true);
        EXPECT_LT(std::fabs(vol), 1.e-10);

        vol = sabr_price(fwd, strike_up, expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0000032139801407), 1.e-10);

        vol = sabr_price(fwd, strike_up, expiry, alpha, beta, nu, rho, shift, true);
        EXPECT_LT(std::fabs(vol - 0.0000032138285594), 1.e-10);

        vol = sabr_price(fwd, strike_down, expiry, alpha, beta, nu, rho, shift, false);
        EXPECT_LT(std::fabs(vol - 0.0050002856520424), 1.e-10);

        vol = sabr_price(fwd, strike_down, expiry, alpha, beta, nu, rho, shift, true);
        EXPECT_LT(std::fabs(vol - 0.0050002856291383), 1.e-10);
    }
}

QUARISMATEST_VOID(SABR, approximation_2)
{
    double alpha  = 0.01;
    double beta   = 0.4;
    double rho    = 0.3;
    double nu     = 1.e-9;
    double shift  = -0.005;
    double expiry = 1.5;
    double fwd    = 0.015;
    double strike = 0.02;

    double vol1 = implied_volatility(fwd, strike, expiry, alpha, beta, nu, rho, shift, true);
    double vol2 =
        implied_volatility(fwd, fwd + 0.0000001, expiry, alpha, beta, nu, rho, shift, true);

    EXPECT_LT(std::fabs(vol1 - 0.12583504614593555), 1.e-10);
    EXPECT_LT(std::fabs(vol2 - 0.13924128677433412), 1.e-10);
}

QUARISMATEST_VOID(SABR, zabr)
{
    {
        double               shift  = .0;
        double               alpha  = 0.1;
        double               beta   = 0.5;  // SABR params
        double               rho    = -0.0;
        double               nu     = 1.;  // SABR params
        double               fwd    = 0.0201;
        double               expiry = 10;  // asset params
        QUARISMA_UNUSED double Kl     = 0.000001;
        QUARISMA_UNUSED double Ku     = 0.12;
        QUARISMA_UNUSED double delta  = 0.0025;  // params for k range
        double               gamma  = 1.0;

        size_t n = 401;

        quarisma::matrix<double> reuts_zabr(3, n);
        quarisma::vector<double> strikes = reuts_zabr[0];
        std::vector<double>    K(strikes.begin(), strikes.end());

        ptr_mutable<quarisma::volatility_model_zabr> obj =
            std::make_unique<quarisma::volatility_model_zabr_classic>(
                fwd,
                expiry,
                volatility_model_zabr_output_enum::DENSITY,
                interpolation_enum::LINEAR,
                n,
                5.,
                alpha,
                beta,
                rho,
                nu,
                shift,
                gamma);

        std::vector<double> calib_strikes = {0.0051, 0.0099, 0.015, 0.0201, 0.03, 0.0399, 0.0999};

        std::vector<double> market_vols = {
            0.004653372,
            0.00462834,
            0.004641966,
            0.004701461,
            0.004958582,
            0.005357513,
            0.008505604};

        size_t N = n;

        //auto sabr_pde_ptr = std::make_unique<quarisma::volatility_model_pde_classic>(
        //   alpha, beta,  rho, nu, shift, N, 1., 5.);

        strikes = vector<double>(0.0001, 0.12, N);

        std::vector<double> strikes_grid(strikes.begin(), strikes.end());

        for (auto& k : calib_strikes)
        {
            int i = std::upper_bound(strikes_grid.begin(), strikes_grid.end(), k) -
                    strikes_grid.begin();
            k = strikes_grid[i];
        }

        auto obj2 = volatility_model_zabr::calibrate(
            market_vols, calib_strikes, obj.get(), true, false, false, true);

        quarisma::vector<double> iv = reuts_zabr[2];

        for (size_t i = 0; i < n; ++i)
        {
            iv[i] = obj2->implied_volatility(fwd, strikes[i], expiry, volatility_type::NORMAL);
            reuts_zabr[0][i] = strikes[i];
        }

        quarisma::TestingSimulation::print_matrix_scaling(
            "implied normal vol",
            {" strike ", " ZABR ", " SABR HAGAN "},
            {1., 10000., 10000.},
            reuts_zabr);
    }

    double expiry = 30.;
    double fwd    = 0.02;
    size_t n      = 400;
    /*auto v_l = 0.1;
    auto s_v = 1.0;
    auto s_f = 12.0;
    auto v_g = 1.2;
    auto F_r = 0.01;
    auto f_0 = fwd + (1.0 - exp(-s_f * expiry)) * (F_r - fwd);

    double nu_grid = v_l + v_g * (1.0 - exp(-2 * s_v * expiry)) / (2 * s_v * expiry);

    auto sabr_ptr = std::make_unique<quarisma::sabr_pde_analytics>(
        expiry, fwd, 0.01, 0.5, nu_grid, 0.0, 0.0, n, 1, 4);

    quarisma::vector<double> K = sabr_ptr->strikes();*/

    QUARISMA_UNUSED double alpah = 0.0132;
    QUARISMA_UNUSED double beta1 = 0.2;
    QUARISMA_UNUSED double beta2 = 1.25;
    QUARISMA_UNUSED double rho   = -0.444;
    QUARISMA_UNUSED double nu    = 0.1978;
    QUARISMA_UNUSED double d     = 0.2;
    QUARISMA_UNUSED double v_low = 0.0001;
    QUARISMA_UNUSED double x_U   = 0.3;
    QUARISMA_UNUSED double x_0   = 0.02;
    QUARISMA_UNUSED double C     = 0.02;
    QUARISMA_UNUSED double S     = 0.001;

    QUARISMA_UNUSED double alpha_grid            = 0.01;
    QUARISMA_UNUSED double beta_grid             = 0.5;
    QUARISMA_UNUSED double rho_grid              = 0.0;
    QUARISMA_UNUSED double vol_of_vol_grid       = 1.2;
    QUARISMA_UNUSED double vol_of_vol_lower_grid = 0.1;
    QUARISMA_UNUSED double vol_of_vol_decay_grid = 1.0;
    QUARISMA_UNUSED double vol_of_vol_power_grid = 1.0;
    QUARISMA_UNUSED double displacement_grid     = -0.02;
    QUARISMA_UNUSED double fwd_ref_grid          = 0.1;
    QUARISMA_UNUSED double fwd_decay_grid        = -12.0;
    QUARISMA_UNUSED double p_min_grid            = 0.01;
    QUARISMA_UNUSED double p_max_grid            = 0.9999;

#if 0
     quarisma::vector<double> strikes(-0.05, 0.15, n);
    auto  i = std::lower_bound(strikes.begin(), strikes.end(), fwd) - strikes.begin();
    auto& k = strikes[i];
    k       = fwd;
#else
    std::vector<double> strikes =
        quarisma::volatility_model_zabr_mixture::strike_grid(expiry, fwd, n);
#endif

    double gamma = 1.0;

    n = strikes.size();

    auto obj1 = util::make_ptr_const<quarisma::volatility_model_zabr_mixture>(
        fwd,
        expiry,
        volatility_model_zabr_output_enum::DENSITY,
        interpolation_enum::LINEAR,
        n,
        5.0,
        0.0132,
        0.2,
        1.25,
        0.2,
        0.0002,
        0.197,
        -0.444);

    std::vector<double> vols;
    for (const auto& k : strikes)
    {
        vols.push_back(obj1->sigma(k));
    }

    quarisma::vector<double> density_mix = obj1->model_output()->y();

    std::vector<double> calib_strikes = {0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 5.0};

    for (auto& k : calib_strikes)
    {
        k *= fwd;
    }

    std::vector<double> market_vols = {
        0.004653372, 0.00462834, 0.004641966, 0.004701461, 0.004958582, 0.005357513, 0.008505604};

    auto obj2 = volatility_model_zabr::calibrate(
        market_vols, calib_strikes, obj1.get(), true, false, false, false);

    auto i = std::lower_bound(strikes.begin(), strikes.end(), displacement_grid) - strikes.begin();

    std::vector<double> ks(strikes.begin() + i, strikes.end());

    auto sabr2_ptr = std::make_unique<quarisma::volatility_model_zabr_classic>(
        fwd,
        expiry,
        volatility_model_zabr_output_enum::DENSITY,
        interpolation_enum::LINEAR,
        n,
        5.0,
        beta_grid,
        displacement_grid,
        alpha_grid,
        vol_of_vol_lower_grid,
        rho_grid,
        gamma);

    quarisma::vector<double> density_sabr = sabr2_ptr->model_output()->y();
}

QUARISMATEST(Util, Sabr)
{
    INITIALIZE_REGRESSION_TEST(Sabr);

    QUARISMATEST_CALL(SABR, pde_ref);
    QUARISMATEST_CALL(SABR, pde);
    QUARISMATEST_CALL(SABR, approximation_1);
    QUARISMATEST_CALL(SABR, approximation_2);
    QUARISMATEST_CALL(SABR, zabr);

    REGRESSION_TEST(Sabr);
    END_TEST();
}
