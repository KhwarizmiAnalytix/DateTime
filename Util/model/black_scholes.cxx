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

#include "black_scholes.h"

#include <cassert>
#include <cfloat>
#include <cmath>

#include "common/constants.h"
#include "distribution/normal_distribution.h"
#include "optimization_algorithm/root_finding_algorithms.h"
#include "util/exception.h"

#define N_1(x) quarisma::normal_distribution::inv_cdf((x))
#define N(x) quarisma::normal_distribution::cdf((x))
#define n(x) quarisma::normal_distribution::density((x))

namespace quarisma
{
namespace
{
//-----------------------------------------------------------------------------
inline double d_plus(double forward, double strike, double std_dev)
{
    return std::log(forward / strike) / std_dev + .5 * std_dev;
}

//-----------------------------------------------------------------------------
inline double d_minus(double forward, double strike, double std_dev)
{
    return std::log(forward / strike) / std_dev - .5 * std_dev;
}

//-----------------------------------------------------------------------------
inline double option_price(
    double forward, double strike, double moneyness, double stdev, double is_call)
{
    if (is_almost_zero(stdev))
    {
        return std::fmax(is_call * (forward - strike), 0.);
    }

    const auto v  = std::fabs(stdev);
    const auto d1 = moneyness / v + 0.5 * v;
    const auto n1 = N(is_call * d1);
    const auto n2 = N(is_call * (d1 - v));

    return is_call * (forward * n1 - strike * n2);
}

//-----------------------------------------------------------------------------
inline double halley_method(double f, double fp, double fpp_over_fp)
{
    const auto f_over_fp = -f / fp;
    return f_over_fp / (1. + 0.5 * f_over_fp * fpp_over_fp);
}

//-----------------------------------------------------------------------------
double cubic_interpolation_with_control_parameter(
    double x,
    double x_l,
    double x_r,
    double control_parameter,
    double f_l,
    double f_r,
    double fp_l,
    double fp_r)
{
    const auto h    = x_r - x_l;
    const auto slop = (x - x_l) / h;
    if (control_parameter == std::numeric_limits<double>::max())
    {
        return f_r * slop + f_l * (1 - slop);
    }

    const auto one_minus_slop = 1. - slop;
    return (slop * slop * (f_r * slop + (control_parameter * f_r - h * fp_r) * one_minus_slop) +
            one_minus_slop * one_minus_slop *
                (f_l * one_minus_slop + (control_parameter * f_l + h * fp_l) * slop)) /
           (1. + (control_parameter - 3.) * slop * one_minus_slop);
};

//-----------------------------------------------------------------------------
double minimum_volatility_control_parameter(
    double fp_l, double fp_r, double slop, const bool smoothness)
{
    const auto monotonic = fp_l * slop >= 0 && fp_r * slop >= 0;
    const auto convex    = fp_l <= slop && slop <= fp_r;
    const auto concave   = fp_l >= slop && slop >= fp_r;

    const auto d_fp             = fp_r - fp_l;
    const auto fp_r_minus_slope = fp_r - slop;
    const auto slope_minus_fp_l = slop - fp_l;

    double r1 = -1.;
    double r2 = -1.;

    if (monotonic)
    {
        r1 = std::numeric_limits<double>::max();
        if (!is_almost_zero(slop))
        {
            r1 = (fp_r + fp_l) / slop;
        }
    }

    if (convex || concave)
    {
        r2 = std::numeric_limits<double>::max();
        if (!(is_almost_zero(slope_minus_fp_l) || is_almost_zero(fp_r_minus_slope)))
        {
            r2 = std::fmax(std::fabs(d_fp / fp_r_minus_slope), std::fabs(d_fp / slope_minus_fp_l));
        }
    }
    else if (monotonic && smoothness)
    {
        r2 = std::numeric_limits<double>::max();
    }

    return std::fmax(r1, r2);
}

//-----------------------------------------------------------------------------
double volatility_control_parameter(
    double     x_l,
    double     x_r,
    double     f_l,
    double     f_r,
    double     fp_l,
    double     fp_r,
    double     fpp,
    const bool isleft,
    const bool smoothness)
{
    const auto h       = x_r - x_l;
    const auto fp_bump = (f_r - f_l) / h;
    const auto r     = (.5 * h * fpp + (fp_r - fp_l)) / (isleft ? fp_bump - fp_l : fp_r - fp_bump);
    const auto r_min = minimum_volatility_control_parameter(fp_l, fp_r, fp_bump, smoothness);

    return std::fmax(r, r_min);
};

//-----------------------------------------------------------------------------
//==============================================
// http://www.jaeckel.org/LetsBeRational.pdf
//==============================================
class jaeckel_implied_vol
{
public:
    jaeckel_implied_vol(double forward, double strike, double moneyness, double is_call)
        : forward_(forward), strike_(strike), moneyness_(moneyness), is_call_(is_call)
    {
        sqrt_forward_strike_ = std::sqrt(forward * strike);
    }

    double normalized_call_price(double stdev) const
    {
        if (is_almost_zero(stdev))
        {
            return std::fmax(is_call_ * (forward_ - strike_), 0.);
        }

        return option_price(forward_, strike_, moneyness_, stdev, is_call_) / sqrt_forward_strike_;
    }

    double normalized_vega(double stdev) const
    {
        const auto variance = stdev * stdev;

        if (is_almost_zero(moneyness_))
        {
            return constants::INVERSE_SQRT_2PI * exp(-0.125 * variance);
        }

        const auto m_2 = variance / (moneyness_ * moneyness_);
        /* if (is_almost_zero(m_2))
             return 0.;*/

        return constants::INVERSE_SQRT_2PI * exp(-0.5 / m_2 - 0.125 * variance);
    }

    double normalized_volga_over_vega(double stdev) const
    {
        // if (is_almost_zero(stdev))
        //    return -0.25 * stdev;

        const auto m = moneyness_ / stdev;
        return m * m / stdev - 0.25 * stdev;
    }

    void vol_derivatives_low(double stdev, double& f, double& fp, double& fpp) const
    {
        const auto z       = std::fabs(moneyness_) / (stdev * constants::SQRT_3);
        const auto z_2     = z * z;
        const auto Phi     = N(-z);
        const auto stdev_2 = stdev * stdev;
        const auto psi     = exp(z_2 + 0.125 * stdev_2);

        // if (!is_almost_zero(stdev))
        //{
        //    f = /*2. * constants::PI / std::sqrt(27.)*/ 1.20919957616 * std::fabs(moneyness_) *
        //        Phi * Phi * Phi;

        //    fp = 2. * constants::PI * z_2 * Phi * Phi * psi;
        //}
        // else
        //{
        //    f  = 0.;
        //    fp = 1.;
        //}

        f = /*2. * constants::PI / std::sqrt(27.)*/ 1.20919957616 * std::fabs(moneyness_) * Phi *
            Phi * Phi;
        auto tmp = 2. * constants::PI * z_2 * Phi * psi;

        fp  = tmp * Phi;
        fpp = 2. * tmp * psi / stdev *
              (z + (0.125 * stdev_2 - z_2 - 1.) * normal_distribution::cdf_over_density(-z));
    }

    void vol_derivatives_high(double stdev, double& f, double& fp, double& fpp) const
    {
        f = N(-0.5 * stdev);
        if (is_almost_zero(moneyness_))
        {
            fp  = -0.5;
            fpp = 0.;
        }
        else
        {
            const auto z   = std::fabs(moneyness_) / stdev;
            const auto z_2 = z * z;

            fp  = -0.5 * exp(0.5 * z_2);
            fpp = 0.5 * constants::PI * z_2 / stdev * exp(z_2 + 0.125 * stdev * stdev);
        }
    }

    double root_finder_low(
        double    target_price,
        double    initial_guess,
        double    lower_bound,
        double    upper_bound,
        double    tolerance,
        const int max_iterations)
    {
        const auto inverse_log_target_price = 1. / std::log(target_price);
        auto       root                     = initial_guess;
        auto       droot                    = root;
        auto       droot_prev               = 0.;
        int        direction_reversal_count = 0;

        for (int iter = 0; iter < max_iterations; ++iter)
        {
            auto price = normalized_call_price(root);
            if (root_finder_helper(
                    target_price,
                    price,
                    iter,
                    tolerance,
                    lower_bound,
                    upper_bound,
                    root,
                    droot,
                    droot_prev,
                    direction_reversal_count))
            {
                return root;
            }

            const auto vega = normalized_vega(root);
            if QUARISMA_UNLIKELY (price <= 0. || vega <= 0.)
            {
                droot = 0.5 * (lower_bound + upper_bound) - root;
            }
            else
            {
                const auto log_price = std::log(price);
                const auto f         = (1. / log_price - inverse_log_target_price);
                const auto fp        = -vega / (price * log_price * log_price);

                const auto fpp_over_fp =
                    normalized_volga_over_vega(root) - 2. * fp * log_price - vega / price;

                droot = halley_method(f, fp, fpp_over_fp);
            }
            droot = std::fmax(-.5 * root, droot);
            root += droot;
        }

        return root;
    };

    double root_finder(
        double    target_price,
        double    initial_guess,
        double    lower_bound,
        double    upper_bound,
        double    tolerance,
        const int max_iterations)
    {
        auto root                     = initial_guess;
        auto droot                    = root;
        auto droot_prev               = 0.;
        int  direction_reversal_count = 0;

        for (int iter = 0; iter < max_iterations; ++iter)
        {
            auto price = normalized_call_price(root);
            if (root_finder_helper(
                    target_price,
                    price,
                    iter,
                    tolerance,
                    lower_bound,
                    upper_bound,
                    root,
                    droot,
                    droot_prev,
                    direction_reversal_count))
            {
                return root;
            }

            const auto f           = price - target_price;
            const auto fp          = normalized_vega(root);
            const auto fpp_over_fp = normalized_volga_over_vega(root);
            droot                  = std::fmax(-.5 * root, halley_method(f, fp, fpp_over_fp));
            root += droot;
        }

        return root;
    };

    double root_finder_high(
        double    target_price,
        double    max_price,
        double    initial_guess,
        double    lower_bound,
        double    upper_bound,
        double    tolerance,
        const int max_iterations)
    {
        auto root                     = initial_guess;
        auto droot                    = root;
        auto droot_prev               = 0.;
        int  direction_reversal_count = 0;

        for (int iter = 0; iter < max_iterations; ++iter)
        {
            auto price = normalized_call_price(root);
            if (root_finder_helper(
                    target_price,
                    price,
                    iter,
                    tolerance,
                    lower_bound,
                    upper_bound,
                    root,
                    droot,
                    droot_prev,
                    direction_reversal_count))
            {
                return root;
            }

            const auto vega = normalized_vega(root);
            if (price >= max_price || is_almost_zero(vega))
            {
                droot = 0.5 * (lower_bound + upper_bound) - root;
            }
            else
            {
                const auto f           = std::log((max_price - target_price) / (max_price - price));
                const auto fp          = vega / (max_price - price);
                const auto fpp_over_fp = normalized_volga_over_vega(root) + fp;

                droot = halley_method(f, fp, fpp_over_fp);
            }
            root += droot;
        }

        return root;
    };

private:
    bool root_finder_helper(
        double    target_price,
        double&   price,
        const int iter,
        double    tolerance,
        double&   lower_bound,
        double&   upper_bound,
        double&   root,
        double&   droot,
        double&   droot_prev,
        int&      direction_reversal_count) const
    {
        if (is_almost_zero(price / target_price - 1., tolerance) || is_almost_zero(droot / root))
        {
            return true;
        }

        if (droot * droot_prev < 0)
        {
            ++direction_reversal_count;
        }

        if (target_price < price && root < upper_bound)
        {
            upper_bound = root;
        }
        else if (target_price > price && root > lower_bound)
        {
            lower_bound = root;
        }

        if (iter > 0 &&
            (direction_reversal_count == 3 || root <= lower_bound || root >= upper_bound))
        {
            if (is_almost_zero((upper_bound - lower_bound) / root))
            {
                return true;
            }

            const auto root_tmp  = 0.5 * (lower_bound + upper_bound);
            auto       price_tmp = normalized_call_price(root_tmp);

            if (std::fabs(price_tmp - target_price) < std::fabs(price - target_price))
            {
                root  = root_tmp;
                price = price_tmp;
            }
            direction_reversal_count = 0;
            droot                    = 0.;
        }

        droot_prev = droot;

        return false;
    };

    double forward_;
    double strike_;
    double moneyness_;
    double is_call_;
    double sqrt_forward_strike_;
};
}  // namespace

//-----------------------------------------------------------------------------
double black_scholes::price(
    double forward,
    double strike,
    double expiry,
    double volatility,
    double numeraire,
    double is_call)
{
    QUARISMA_CHECK(forward > 0, " forward is negative ", forward);

    assert(is_call == 1. || is_call == -1.);

    const auto stdev     = volatility * std::sqrt(expiry);
    const auto moneyness = std::log(forward / strike);

    return numeraire * option_price(forward, strike, moneyness, stdev, is_call);
}

//-----------------------------------------------------------------------------
double black_scholes::strike_from_delta(
    double           delta,
    double           forward,
    double           expiry,
    double           volatility,
    double           is_call,
    delta_quote_enum type)
{
    QUARISMA_CHECK_DEBUG(expiry > 0, "expiry is not strictly positif");
    QUARISMA_CHECK_DEBUG(volatility > 0, "volatility is not strictly positif");
    QUARISMA_CHECK_DEBUG(forward > 0, "forward is not strictly positif");

    const auto sqrt_expiry = std::sqrt(expiry);
    const auto std_dev     = volatility * sqrt_expiry;

    switch (type)
    {
    case delta_quote_enum::DOMESTIC_FOREING:
    {
        //tex:
        //$$\delta=\phi N(\phi d_{plus})$$
        //
        const auto arg = is_call * N_1(is_call * delta) * std_dev - 0.5 * std_dev * std_dev;
        return forward * std::exp(-arg);
    }
    case delta_quote_enum::FOREING_FOREING:
    {
        //tex:
        //$$\delta=\phi\frac{K}{F}N(\phi d_{minus})$$
        //

        const auto alpah = is_call / forward;

        auto delta_from_strike = [is_call, forward, std_dev, alpah](double x)
        { return alpah * x * N(is_call * d_minus(forward, x, std_dev)); };

        auto delta_from_strike_aad = [is_call, forward, std_dev, alpah](double x)
        {
            const auto d = is_call * d_minus(forward, x, std_dev);
            return alpah * x * (N(d) - n(d) * is_call / std_dev);
        };

        auto root = strike_from_delta(
            delta, forward, expiry, volatility, is_call, delta_quote_enum::FOREING_DOMESTIC);

        double log_root = log(root);
        for (size_t i = 0; i < 50; ++i)
        {
            const auto f = delta_from_strike(root) - delta;
            if (is_almost_zero(f, 1.E-10))
            {
                return root;
            }

            const auto droot = f / delta_from_strike_aad(root);
            if (is_almost_zero(droot, 1.E-10))
            {
                return root;
            }

            log_root -= droot;

            root = exp(log_root);
        }

        return root;
    }
    case delta_quote_enum::DOMESTIC_DOMESTIC:
    {
        //tex:
        //$$\delta=\phi\frac{F}{K}N(\phi d_{plus})$$
        //
        const auto alpah = is_call * forward;

        auto func = [is_call, forward, std_dev, alpah](double x)
        { return alpah / x * N(is_call * d_plus(forward, x, std_dev)); };

        auto dfunc_d_log_x = [is_call, forward, std_dev, alpah](double x)
        {
            const auto d = is_call * d_plus(forward, x, std_dev);
            return alpah / x * (-N(d) - n(d) * is_call / std_dev);
        };

        auto root = strike_from_delta(
            delta, forward, expiry, volatility, is_call, delta_quote_enum::DOMESTIC_FOREING);

        auto log_root = log(root);

        for (size_t i = 0; i < 50; ++i)
        {
            const auto f = func(root) - delta;
            if (is_almost_zero(f, 1.E-10))
            {
                return root;
            }

            const auto droot = f / dfunc_d_log_x(root);
            if (is_almost_zero(droot, 1.E-10))
            {
                return root;
            }
            log_root -= droot;

            root = exp(log_root);
        }

        return root;
    }
    case delta_quote_enum::FOREING_DOMESTIC:
    {
        //tex:
        //$$\delta=\phi N(\phi d_{minus})$$
        //
        const auto arg = is_call * N_1(is_call * delta) * std_dev + 0.5 * std_dev * std_dev;
        return forward * std::exp(-arg);
    }

    default:
        QUARISMA_THROW("invalid delta type");
    }
}

//-----------------------------------------------------------------------------
double black_scholes::delta(
    double forward, double strike, double expiry, double volatility, double is_call)
{
    const auto std_dev = volatility * std::sqrt(expiry);
    const auto d1      = is_call * d_plus(forward, strike, std_dev);
    return is_call * N(d1);
}

//-----------------------------------------------------------------------------
double black_scholes::gamma(double forward, double strike, double expiry, double volatility)
{
    const auto std_dev = volatility * std::sqrt(expiry);
    const auto d1      = d_plus(forward, strike, std_dev);

    return n(d1) / (forward * std_dev);
}

//-----------------------------------------------------------------------------
double black_scholes::vega(double forward, double strike, double expiry, double volatility)
{
    const auto sqrt_expiry = std::sqrt(expiry);
    const auto std_dev     = volatility * sqrt_expiry;
    const auto d1          = d_plus(forward, strike, std_dev);

    return forward * sqrt_expiry * n(d1);
}

//-----------------------------------------------------------------------------
double black_scholes::implied_volatility(
    double    forward,
    double    strike,
    double    expiry,
    double    price,
    double    numeraire,
    double    call_or_put,
    double    tolerance,
    const int max_iteration)
{
    if (is_almost_zero(expiry))
    {
        return 0.;
    }
    QUARISMA_CHECK(forward > 0, " forward is negative ", forward);

    assert(call_or_put == 1 || call_or_put == -1);
    assert(forward >= 0. && strike >= 0.0);

    const auto moneyness        = std::log(forward / strike);
    const auto intrinsic_value  = std::fmax(call_or_put * (forward - strike), 0.);
    auto       normalised_price = price / numeraire;

    if (is_almost_zero(normalised_price - intrinsic_value))
    {
        return 0.;
    }

    auto is_call = call_or_put;

    if (is_call * moneyness > 0.)
    {
        normalised_price = std::fmax(normalised_price - intrinsic_value, 0.);
        is_call          = -is_call;
    }

    normalised_price /= std::sqrt(forward * strike);

    if (is_almost_zero(normalised_price))
    {
        return 0.;
    }

    jaeckel_implied_vol obj(forward, strike, moneyness, is_call);

    const auto stdev_inflextion = std::sqrt(2. * std::fabs(moneyness));
    const auto price_inflextion = obj.normalized_call_price(stdev_inflextion);
    const auto vega_inflextion  = obj.normalized_vega(stdev_inflextion);

    double lower_bound = DBL_MIN;
    double upper_bound = std::numeric_limits<double>::max();
    if (normalised_price < price_inflextion)
    {
        auto stdev_low = stdev_inflextion - price_inflextion / vega_inflextion;

        const auto price_low = obj.normalized_call_price(stdev_low);
        if (normalised_price < price_low)
        {
            double f;
            double fp;
            double fpp;
            obj.vol_derivatives_low(stdev_low, f, fp, fpp);

            const auto control_parameter =
                volatility_control_parameter(0.0, price_low, 0.0, f, 1.0, fp, fpp, false, true);

            auto initial_guess = cubic_interpolation_with_control_parameter(
                normalised_price, 0., price_low, control_parameter, 0., f, 1., fp);

            initial_guess = constants::SQRT_3 *
                            std::cbrt(initial_guess / (2. * constants::PI * std::fabs(moneyness)));
            initial_guess = std::fabs(
                moneyness / (constants::SQRT_3 * normal_distribution::inv_cdf(initial_guess)));

            const auto price_initial_guess = obj.normalized_call_price(initial_guess);
            if (price_initial_guess > normalised_price)
            {
                const auto price_half = obj.normalized_call_price(0.5 * initial_guess);
                upper_bound           = initial_guess;
                if (price_half < normalised_price)
                {
                    lower_bound = 0.5 * initial_guess;
                }
            }
            else
            {
                upper_bound = stdev_low;
                lower_bound = initial_guess;
            }

            return obj.root_finder_low(
                       normalised_price,
                       initial_guess,
                       lower_bound,
                       upper_bound,
                       tolerance,
                       max_iteration) /
                   std::sqrt(expiry);
        }
        const auto stdev_low_p        = 1. / obj.normalized_vega(stdev_low);
        const auto stdev_inflextion_p = 1 / vega_inflextion;
        const auto control_parameter  = volatility_control_parameter(
            price_low,
            price_inflextion,
            stdev_low,
            stdev_inflextion,
            stdev_low_p,
            stdev_inflextion_p,
            0.0,
            false,
            false);

        auto initial_guess = cubic_interpolation_with_control_parameter(
            normalised_price,
            price_low,
            price_inflextion,
            control_parameter,
            stdev_low,
            stdev_inflextion,
            stdev_low_p,
            stdev_inflextion_p);

        upper_bound = stdev_inflextion;
        lower_bound = stdev_low;
        return obj.root_finder(
                   normalised_price,
                   initial_guess,
                   lower_bound,
                   upper_bound,
                   tolerance,
                   max_iteration) /
               std::sqrt(expiry);
    }

    {
        const auto price_max = exp(0.5 * is_call * moneyness);
        const auto stdev_up  = stdev_inflextion + (price_max - price_inflextion) / vega_inflextion;
        const auto price_up  = obj.normalized_call_price(stdev_up);
        if (normalised_price <= price_up)
        {
            const auto stdev_up_p         = 1. / obj.normalized_vega(stdev_up);
            const auto stdev_inflextion_p = 1. / vega_inflextion;
            const auto control_parameter  = volatility_control_parameter(
                price_inflextion,
                price_up,
                stdev_inflextion,
                stdev_up,
                stdev_inflextion_p,
                stdev_up_p,
                0.0,
                true,
                false);

            auto initial_guess = cubic_interpolation_with_control_parameter(
                normalised_price,
                price_inflextion,
                price_up,
                control_parameter,
                stdev_inflextion,
                stdev_up,
                stdev_inflextion_p,
                stdev_up_p);

            upper_bound = stdev_up;
            lower_bound = stdev_inflextion;
            return obj.root_finder(
                       normalised_price,
                       initial_guess,
                       lower_bound,
                       upper_bound,
                       tolerance,
                       max_iteration) /
                   std::sqrt(expiry);
        }

        double f;
        double fp;
        double fpp;
        obj.vol_derivatives_high(stdev_up, f, fp, fpp);

        const auto control_parameter =
            volatility_control_parameter(price_up, price_max, f, 0.0, fp, -0.5, fpp, true, true);

        auto initial_guess = cubic_interpolation_with_control_parameter(
            normalised_price, price_up, price_max, control_parameter, f, 0.0, fp, -0.5);
        if (initial_guess <= 0.0)
        {
            const auto h    = price_max - price_up;
            const auto slop = (normalised_price - price_up) / h;
            initial_guess   = (f * (1 - slop) + 0.5 * h * slop) * (1 - slop);
        }
        initial_guess = -2.0 * normal_distribution::inv_cdf(initial_guess);
        lower_bound   = stdev_up;
        if (normalised_price <= 0.5 * price_max)
        {
            return obj.root_finder(
                       normalised_price,
                       initial_guess,
                       lower_bound,
                       upper_bound,
                       tolerance,
                       max_iteration) /
                   std::sqrt(expiry);
        }

        return obj.root_finder_high(
                   normalised_price,
                   price_max,
                   initial_guess,
                   lower_bound,
                   upper_bound,
                   tolerance,
                   max_iteration) /
               std::sqrt(expiry);
    }
}

//-----------------------------------------------------------------------------
// P(S >= k) = -dC_dK
double black_scholes::probability(
    double forward, double strike, double expiry, double volatility, double dvol_dK)
{
    const auto sqrt_expiry = std::sqrt(expiry);
    const auto std_dev     = volatility * sqrt_expiry;
    const auto d2          = d_minus(forward, strike, std_dev);

    return (N(-d2) + sqrt_expiry * strike * n(d2) * dvol_dK);
}

//-----------------------------------------------------------------------------
// d2C_dK2
double black_scholes::density(
    double forward,
    double strike,
    double expiry,
    double volatility,
    double dvol_dK,
    double d2vol_dK2)
{
    const auto sqrt_expiry = std::sqrt(expiry);
    const auto std_dev     = volatility * sqrt_expiry;
    const auto d1          = d_plus(forward, strike, std_dev);
    const auto d2          = d1 - std_dev;
    const auto alpha       = strike * sqrt_expiry;

    return (1. +
            alpha * (d1 * dvol_dK * (2. + alpha * d2 * dvol_dK) + alpha * volatility * d2vol_dK2)) *
           n(d2) / (strike * std_dev);
}
}  // namespace quarisma

#undef N_1
#undef N
#undef n