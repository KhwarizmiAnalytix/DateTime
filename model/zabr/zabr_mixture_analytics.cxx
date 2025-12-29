#include "model/zabr/zabr_mixture_analytics.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include "common/constants.h"
#include "common/discretization.h"
#include "distribution/normal_distribution.h"
#include "model/bachelier.h"
#include "model/black_scholes.h"
#include "model/sabr_analytics.h"
#include "optimization_algorithm/levenberg_marquardt.h"
#include "optimization_algorithm/root_finding_algorithms.h"
#include "util/exception.h"

namespace quarisma
{
namespace
{
constexpr double SCALING_FACTOR    = 0.1;
constexpr double ONE_MINUS_EPSILON = 0.999999;

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double map_to_R(
    const double x, const double lower_bound, const double upper_bound)
{
    auto y = (2. * x - upper_bound - lower_bound) / (upper_bound - lower_bound);
    return 0.5 * log((1. + y) / (1. - y)) / SCALING_FACTOR;
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double map_from_R(
    const double y, const double lower_bound, const double upper_bound)
{
    return 0.5 *
           (tanh(SCALING_FACTOR * y) * (upper_bound - lower_bound) + upper_bound + lower_bound);
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double map_from_R_aad(
    const double ret_aad, const double y, const double lower_bound, const double upper_bound)
{
    auto x = tanh(SCALING_FACTOR * y);
    return ret_aad * 0.5 * SCALING_FACTOR * (1. - x * x) * (upper_bound - lower_bound);
}
//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double smooth_step_function(double x)
{
    return x * x * x * ((6.0 * x - 15.0) * x + 10.0);
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double smooth_step_function_aad(double x)
{
    //AAD: x * x * x * ((6.0 * x - 15.0) * x + 10.0);
    return 30. * x * x * ((x - 2.) * x + 1.);
}
//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double sigma_helper(
    double x, double alpha, double beta1, double beta, double w)
{
    return alpha * std::pow(x + w * std::pow(x, beta), beta1);
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double sigma_helper_prim(
    double x, double alpha, double beta1, double beta, double w)
{
    const double tmp = std::pow(x, beta - 1.0);
    return alpha * beta1 * std::pow(x * (1.0 + w * tmp), beta1 - 1.0) * (1.0 + w * beta * tmp);
}
//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double sigma_helper_second(
    double x, double alpha, double beta1, double beta, double w)
{
    const double tmp = std::pow(x, beta - 1.0);
    const double y1  = x * (1 + w * tmp);
    const double y2  = 1.0 + w * beta * tmp;

    return alpha * (beta1 - 1.0) * beta1 * std::pow(y1, beta1 - 2.0) *
           (y2 * y2 + (1 + w * tmp) * w * beta * tmp);
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ void sigma_helper_aad(
    double  value_aad,
    double  x,
    double  alpha,
    double  beta1,
    double  beta,
    double  weight,
    double& x_aad,
    double& alpha_aad,
    double& beta1_aad,
    double& beta_aad,
    double& weight_aad)
{
    const auto x_pow_beta = std::pow(x, beta);
    const auto tmp        = x + weight * x_pow_beta;
    const auto vol        = alpha * std::pow(tmp, beta1);

    //alpha* std::pow(x + weight_ * std::pow(x, beta_), beta1_);

    alpha_aad += value_aad * vol / alpha;

    beta1_aad += value_aad * vol * log(tmp);

    value_aad *= beta1 * vol / (tmp);
    weight_aad += value_aad * x_pow_beta;
    beta_aad += value_aad * weight * log(x);
    x_aad += sigma_helper_prim(x, alpha, beta1, beta, weight);
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ void sigma_helper_prim_aad(
    double  value_aad,
    double  x,
    double  alpha,
    double  beta1,
    double  beta,
    double  weight,
    double& x_aad,
    double& alpha_aad,
    double& beta1_aad,
    double& beta_aad,
    double& weight_aad)
{
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ void sigma_helper_second_aad(
    double  value_aad,
    double  x,
    double  alpha,
    double  beta1,
    double  beta,
    double  weight,
    double& x_aad,
    double& alpha_aad,
    double& beta1_aad,
    double& beta_aad,
    double& weight_aad)
{
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ double f(double forward, double C, double S)
{
    if (forward > C + S)
    {
        return forward;
    }
    if (forward < C)
    {
        return C;
    }
    const double w = smooth_step_function((forward - C) / S);
    return (1.0 - w) * C + forward * w;
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ void f_aad(
    double  value_aad,
    double  forward,
    double  C,
    double  S,
    double& forward_aad,
    double& C_aad,
    double& S_aad)
{
    if (forward > C + S)
    {
        forward_aad += value_aad;
        return;
    }
    if (forward < C)
    {
        C_aad += value_aad;
        return;
    }
    const auto   x = (forward - C) / S;
    const double w = smooth_step_function(x);

    //AAD: return (1.0 - w) * C + forward * w;
    C_aad += value_aad * (1. - w);
    forward_aad += value_aad * w;
    auto w_aad = value_aad * (forward - C);

    //AAD: w = smooth_step_function(x);
    auto x_aad = w_aad * smooth_step_function_aad(x);

    //AAD: x = (forward - C) / S;
    x_aad /= S;
    S_aad -= x_aad * x;
    forward_aad += x_aad;
    C_aad -= x_aad;
}
}  // namespace

//------------------------------------------------------------------------------
zabr_mixture_analytics::zabr_mixture_analytics(
    double expiry,
    double forward,
    double alpha,
    double beta1,
    double beta2,
    double d,
    double asymptotic_volatilty_low,
    double vol_of_vol,
    double rho,
    double gamma,
    bool   use_vol_adjustement,
    double high_strike_transition,
    double low_strike_transition,
    double forward_cut_off,
    double smothing_factor,
    double low_volatility_cap,
    double exponent,
    double delta)
    : zabr_analytics(expiry, forward, vol_of_vol, rho, gamma, use_vol_adjustement),
      alpha_(alpha),
      beta1_(beta1),
      beta2_(beta2),
      d_(d),
      asymptotic_volatilty_low_(asymptotic_volatilty_low),
      high_strike_transition_(high_strike_transition),
      low_strike_transition_(low_strike_transition),
      forward_cut_off_(forward_cut_off),
      smothing_factor_(smothing_factor),
      low_volatility_cap_(low_volatility_cap),
      exponent_(exponent),
      delta_(delta)
{
    initialize();
}

//------------------------------------------------------------------------------
double zabr_mixture_analytics::sigma(double strike) const
{
    if (strike >= high_strike_transition_)
    {
        return asymptotic_volatilty_high_;
    }

    if (strike > high_strike_threshold_)
    {
        const double w = smooth_step_function(
            (smothing_factor_ + strike - high_strike_transition_) / smothing_factor_);

        return sigma_helper(std::tanh(strike), alpha_, beta1_, beta_, weight_) * (1.0 - w) +
               asymptotic_volatilty_high_ * w;
    }

    if (strike >= low_strike_transition_)
    {
        return sigma_helper(std::tanh(strike), alpha_, beta1_, beta_, weight_);
    }

    const double x = strike - low_strike_transition_;
    return asymptotic_volatilty_low_ + p_ * std::exp((B_ * x + A_ * x * x));
}

//-----------------------------------------------------------------------------
void zabr_mixture_analytics::sigma_aad(
    double output_aad, double strike, double* state_parameters_aad) const
{
    if (strike >= high_strike_transition_)
    {
        //return asymptotic_volatilty_high_;
        update_state_parameters(
            output_aad, AAD_OFFSET(asymptotic_volatilty_high_), 0, state_parameters_aad);
        return;
    }

    if (strike > high_strike_threshold_)
    {
        const double w = smooth_step_function(
            (smothing_factor_ + strike - high_strike_transition_) / smothing_factor_);

        //sigma_helper(std::tanh(strike), alpha_, beta1_, beta_, weight_) * (1.0 - w) + asymptotic_volatilty_high_ * w;
        const auto x          = std::tanh(strike);
        const auto x_pow_beta = std::pow(x, beta_);
        const auto tmp        = x + weight_ * x_pow_beta;
        const auto vol        = alpha_ * std::pow(tmp, beta1_);

        //auto w_aad = output_aad * (asymptotic_volatilty_high_ - vol);

        update_state_parameters(
            output_aad * w, AAD_OFFSET(asymptotic_volatilty_high_), 0, state_parameters_aad);

        auto tmp_aad = output_aad * (1.0 - w);
        //alpha* std::pow(x + weight_ * std::pow(x, beta_), beta1_);

        update_state_parameters(
            tmp_aad * vol / alpha_, AAD_OFFSET(alpha_), 0, state_parameters_aad);

        update_state_parameters(
            tmp_aad * vol * log(tmp), AAD_OFFSET(beta1_), 0, state_parameters_aad);

        tmp_aad = tmp_aad * beta1_ * vol / (tmp);
        update_state_parameters(tmp_aad * x_pow_beta, AAD_OFFSET(weight_), 0, state_parameters_aad);
        update_state_parameters(
            tmp_aad * weight_ * log(x), AAD_OFFSET(beta_), 0, state_parameters_aad);

        return;
    }

    if (strike >= low_strike_transition_)
    {
        //return sigma_helper(std::tanh(strike), alpha_, beta1_, beta_, weight_);const auto x          = std::tanh(strike);
        const auto x          = std::tanh(strike);
        const auto x_pow_beta = std::pow(x, beta_);
        const auto tmp        = x + weight_ * x_pow_beta;
        const auto vol        = alpha_ * std::pow(tmp, beta1_);

        auto tmp_aad = output_aad;
        //alpha* std::pow(x + weight_ * std::pow(x, beta_), beta1_);

        update_state_parameters(
            tmp_aad * vol / alpha_, AAD_OFFSET(alpha_), 0, state_parameters_aad);

        update_state_parameters(
            tmp_aad * vol * log(tmp), AAD_OFFSET(beta1_), 0, state_parameters_aad);

        tmp_aad = tmp_aad * beta1_ * vol / (tmp);
        update_state_parameters(tmp_aad * x_pow_beta, AAD_OFFSET(weight_), 0, state_parameters_aad);
        update_state_parameters(
            tmp_aad * weight_ * log(x), AAD_OFFSET(beta_), 0, state_parameters_aad);
        return;
    }

    const double x = strike - low_strike_transition_;
    //return asymptotic_volatilty_low_ + p_ * std::exp((B_ * x + A_ * x * x));

    update_state_parameters(
        output_aad, AAD_OFFSET(asymptotic_volatilty_low_), 0, state_parameters_aad);

    output_aad *= std::exp((B_ * x + A_ * x * x));
    update_state_parameters(output_aad, AAD_OFFSET(p_), 0, state_parameters_aad);

    auto tmp_aad = output_aad * p_;
    update_state_parameters(tmp_aad * x, AAD_OFFSET(B_), 0, state_parameters_aad);
    update_state_parameters(tmp_aad * x * x, AAD_OFFSET(A_), 0, state_parameters_aad);

    auto x_aad = tmp_aad * (B_ + 2 * A_ * x);
    update_state_parameters(-x_aad, AAD_OFFSET(low_strike_transition_), 0, state_parameters_aad);
}

//------------------------------------------------------------------------------
void zabr_mixture_analytics::initialize()
{
    QUARISMA_CHECK(
        high_strike_transition_ - smothing_factor_ >= low_strike_transition_,
        "high strike ",
        high_strike_transition_ - smothing_factor_,
        " is lower than low strike: ",
        low_strike_transition_);

    const double f_value = f(forward_, forward_cut_off_, smothing_factor_);

    QUARISMA_CHECK(!is_almost_zero(beta1_), "beta1_ is almost zero! ", beta1_);

    beta_ = beta2_ / beta1_;

    const auto epsilon = std::pow(1.0 + delta_, 1.0 / beta1_) - 1.0;
    const auto transition_factor =
        std::exp(-std::pow(d_, exponent_) * std::log1p(epsilon * std::pow(f_value, 1.0 - beta_)));

    QUARISMA_CHECK(
        !is_almost_zero(sqrt(transition_factor)),
        "transition_factor_ is almost zero! ",
        transition_factor);
    weight_ = (1. / transition_factor - 1.);

    high_strike_threshold_ = high_strike_transition_ - smothing_factor_;
    asymptotic_volatilty_high_ =
        sigma_helper(std::tanh(high_strike_transition_), alpha_, beta1_, beta_, weight_);

    //low strike volatility k < low_strike_transition_
    const double x               = std::tanh(low_strike_transition_);
    sigma_low_strike_transition_ = sigma_helper(x, alpha_, beta1_, beta_, weight_);

    asymptotic_volatilty_low_ =
        std::min(asymptotic_volatilty_low_, sigma_low_strike_transition_ * low_volatility_cap_);

    p_                       = sigma_low_strike_transition_ - asymptotic_volatilty_low_;
    const double dsigma_dx   = sigma_helper_prim(x, alpha_, beta1_, beta_, weight_);
    const double d2sigma_dx2 = sigma_helper_second(x, alpha_, beta1_, beta_, weight_);

    const double dx_dk   = 1.0 - x * x;
    const double d2x_dk2 = -2. * x * dx_dk;

#if 0  //NOLINT

    auto vol = [&](double k) { return sigma_helper(std::tanh(k), beta1_, beta_, weight_); };

    double bump = 0.0001;

    auto d1 =
        (vol(low_strike_transition_ + bump) - vol(low_strike_transition_ - bump)) / (2 * bump);
    auto d2 = (vol(low_strike_transition_ + bump) + vol(low_strike_transition_ - bump) -
               2. * vol(low_strike_transition_)) /
              (bump * bump);

#endif

    d1_ = dsigma_dx * dx_dk;
    d2_ = dsigma_dx * d2x_dk2 + d2sigma_dx2 * dx_dk * dx_dk;

    B_ = d1_ / p_;
    A_ = std::min(0.5 * (d2_ / p_ - B_ * B_), 25.0);
}

//------------------------------------------------------------------------------
void zabr_mixture_analytics::finalize_aad(double* state_parameters_aad) const
{
    auto& p_aad = *get_state_parameters_aad(AAD_OFFSET(p_), 0, state_parameters_aad);
    auto& B_aad = *get_state_parameters_aad(AAD_OFFSET(B_), 0, state_parameters_aad);

    double d2_aad = 0.;
    if (A_ < 25.0)
    {
        //AAD: A_ = std::min(0.5 * (d2_ / p_ - B_ * B_), 25.0);
        auto& A_aad = *get_state_parameters_aad(AAD_OFFSET(A_), 0, state_parameters_aad);
        d2_aad      = 0.5 * A_aad / p_;
        p_aad -= d2_aad * d2_ / p_;
        B_aad -= A_aad * B_;
        A_aad = 0.;
    }

    //AAD: B_ = d1_ / p_;
    auto d1_aad = 0.5 * B_aad / p_;
    p_aad -= d1_aad * d1_ / p_;
    B_aad = 0.;

    const double x           = std::tanh(low_strike_transition_);
    const double dsigma_dx   = sigma_helper_prim(x, alpha_, beta1_, beta_, weight_);
    const double d2sigma_dx2 = sigma_helper_second(x, alpha_, beta1_, beta_, weight_);

    const double dx_dk   = 1.0 - x * x;
    const double d2x_dk2 = -2. * x * dx_dk;

    //AAD: d2_ = dsigma_dx * d2x_dk2 + d2sigma_dx2 * dx_dk * dx_dk;
    auto dsigma_dx_aad = d2_aad * d2x_dk2;
    auto d2x_dk2_aad   = d2_aad * dsigma_dx;

    d2_aad *= dx_dk;
    auto d2sigma_dx2_aad = d2_aad * dx_dk;
    auto dx_dk_aad       = 2 * d2_aad * d2sigma_dx2;

    //AAD: d1_ = dsigma_dx * dx_dk;
    dsigma_dx_aad += d1_aad * dx_dk;
    dx_dk_aad += d1_aad * dsigma_dx;

    //AAD: d2x_dk2 = -2. * x * dx_dk;
    dx_dk_aad -= d2x_dk2_aad * 2. * x;
    auto x_aad = d2x_dk2_aad * 2. * dx_dk;

    //AAD: dx_dk = 1.0 - x * x;
    x_aad += dx_dk_aad * -2. * x;

    double alpha_aad  = 0;
    double beta1_aad  = 0;
    double beta_aad   = 0;
    double weight_aad = 0;
    sigma_helper_second_aad(
        d2sigma_dx2_aad,
        x,
        alpha_,
        beta1_,
        beta_,
        weight_,
        x_aad,
        alpha_aad,
        beta1_aad,
        beta_aad,
        weight_aad);

    sigma_helper_prim_aad(
        dsigma_dx_aad,
        x,
        alpha_,
        beta1_,
        beta_,
        weight_,
        x_aad,
        alpha_aad,
        beta1_aad,
        beta_aad,
        weight_aad);

    //AAD: p_ = sigma_low_strike_transition_ - asymptotic_volatilty_low_;
    update_state_parameters(
        p_aad, AAD_OFFSET(sigma_low_strike_transition_), 0, state_parameters_aad);
    update_state_parameters(-p_aad, AAD_OFFSET(asymptotic_volatilty_low_), 0, state_parameters_aad);
    p_aad = 0.;

    auto& sigma_low_strike_transition_aad = *get_state_parameters_aad(
        AAD_OFFSET(sigma_low_strike_transition_), 0, state_parameters_aad);

    //AAD: asymptotic_volatilty_low_ = std::min(asymptotic_volatilty_low_, sigma_low_strike_transition_ * low_volatility_cap_);
    if (asymptotic_volatilty_low_ == sigma_low_strike_transition_ * low_volatility_cap_)
    {
        auto& asymptotic_volatilty_low_aad = *get_state_parameters_aad(
            AAD_OFFSET(asymptotic_volatilty_low_), 0, state_parameters_aad);

        sigma_low_strike_transition_aad += asymptotic_volatilty_low_aad * low_volatility_cap_;

        update_state_parameters(
            asymptotic_volatilty_low_aad * sigma_low_strike_transition_,
            AAD_OFFSET(low_volatility_cap_),
            0,
            state_parameters_aad);
        asymptotic_volatilty_low_aad = 0.;
    }

    //AAD: sigma_low_strike_transition_ = sigma_helper(x, alpha_, beta1_, beta_, weight_);
    sigma_helper_aad(
        sigma_low_strike_transition_aad,
        x,
        alpha_,
        beta1_,
        beta_,
        weight_,
        x_aad,
        alpha_aad,
        beta1_aad,
        beta_aad,
        weight_aad);

    //AAD: x = std::tanh(low_strike_transition_);
    update_state_parameters(
        x_aad * (1 + x * x), AAD_OFFSET(low_strike_transition_), 0, state_parameters_aad);

    auto& asymptotic_volatilty_high_aad =
        *get_state_parameters_aad(AAD_OFFSET(asymptotic_volatilty_high_), 0, state_parameters_aad);

    //AAD: asymptotic_volatilty_high_ = sigma_helper(std::tanh(high_strike_transition_), alpha_, beta1_, beta_, weight_);
    auto   y     = std::tanh(high_strike_transition_);
    double y_aad = 0.;

    sigma_helper_aad(
        asymptotic_volatilty_high_aad,
        y,
        alpha_,
        beta1_,
        beta_,
        weight_,
        y_aad,
        alpha_aad,
        beta1_aad,
        beta_aad,
        weight_aad);

    update_state_parameters(
        y_aad * (1 + y * y), AAD_OFFSET(high_strike_transition_), 0, state_parameters_aad);

    auto& high_strike_threshold_aad =
        *get_state_parameters_aad(AAD_OFFSET(high_strike_threshold_), 0, state_parameters_aad);

    //AAD: high_strike_threshold_ = high_strike_transition_ - smothing_factor_;
    update_state_parameters(
        high_strike_threshold_aad, AAD_OFFSET(high_strike_transition_), 0, state_parameters_aad);
    update_state_parameters(
        -high_strike_threshold_aad, AAD_OFFSET(smothing_factor_), 0, state_parameters_aad);

    const double f_value = f(forward_, forward_cut_off_, smothing_factor_);
    const auto   epsilon = std::pow(1.0 + delta_, 1.0 / beta1_) - 1.0;

    auto transition_factor =
        std::exp(-std::pow(d_, exponent_) * std::log1p(epsilon * std::pow(f_value, 1.0 - beta_)));

    //AAD:  weight_ = (1. / transition_factor - 1.);
    auto transition_factor_aad = -weight_aad / (transition_factor * transition_factor);

    //AAD:  transition_factor = std::exp(-std::pow(d_, exponent_) * std::log1p(epsilon * std::pow(f_value, 1.0 - beta_)));
    auto tmp_aad = transition_factor_aad * transition_factor * log(transition_factor);

    //AAD:  std::pow(d_, exponent_)
    update_state_parameters(tmp_aad * exponent_ / d_, AAD_OFFSET(d_), 0, state_parameters_aad);
    update_state_parameters(tmp_aad * log(d_), AAD_OFFSET(exponent_), 0, state_parameters_aad);

    tmp_aad  = transition_factor_aad * transition_factor * (-std::pow(d_, exponent_));
    auto tmp = std::pow(f_value, 1.0 - beta_);

    //AAD: std::log1p(epsilon * std::pow(f_value, 1.0 - beta_))
    auto epsilon_aad = tmp_aad * tmp / (1 + epsilon * tmp);
    tmp_aad *= epsilon / (1 + epsilon * tmp);

    //AAD: std::pow(f_value, 1.0 - beta_)
    auto f_value_aad = tmp_aad * tmp / f_value;
    beta_aad -= tmp_aad * tmp * log(f_value);

    //AAD: epsilon = std::pow(1.0 + delta_, 1.0 / beta1_) - 1.0;
    update_state_parameters(
        epsilon_aad * (epsilon + 1) / (1 + delta_), AAD_OFFSET(delta_), 0, state_parameters_aad);
    beta1_aad += -epsilon_aad * (epsilon + 1) * log(1 + delta_) / (beta1_ * beta1_);

    //AAD: beta_ = beta2_ / beta1_;
    update_state_parameters(beta_aad / beta1_, AAD_OFFSET(beta2_), 0, state_parameters_aad);
    beta1_aad += beta_aad * beta_ / beta1_;

    double forward_aad         = 0.;
    double forward_cut_off_aad = 0.;
    double smothing_factor_aad = 0.;

    //AAD: f_value = f(forward_, forward_cut_off_, smothing_factor_);
    f_aad(
        f_value_aad,
        forward_,
        forward_cut_off_,
        smothing_factor_,
        forward_aad,
        forward_cut_off_aad,
        smothing_factor_aad);

    update_state_parameters(
        forward_cut_off_aad, AAD_OFFSET(forward_cut_off_), 0, state_parameters_aad);
    update_state_parameters(
        smothing_factor_aad, AAD_OFFSET(smothing_factor_), 0, state_parameters_aad);
}

//-----------------------------------------------------------------------------
void zabr_mixture_analytics::initialize_parameters_from(const vector<double>& x)
{
    alpha_                    = map_from_R(x[0], 0, 1.);
    beta1_                    = map_from_R(x[1], 0.0001, 0.9999);
    beta2_                    = map_from_R(x[2], 0.0001, 5.);
    d_                        = map_from_R(x[3], 0.00001, 0.9999);
    vol_of_vol_               = map_from_R(x[4], 0., 5.);
    rho_                      = map_from_R(x[5], -0.9999, 0.9999);
    asymptotic_volatilty_low_ = map_from_R(x[6], 0.0001, 1.);

    initialize();
};

//-----------------------------------------------------------------------------
void zabr_mixture_analytics::initialize_parameters_from_aad(
    vector<double>& x_aad, const vector<double>& x, double* state_parameters_aad)
{
    finalize_aad(state_parameters_aad);

    x_aad[0] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(alpha_), 0, state_parameters_aad), x[0], 0, 1.);

    x_aad[1] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(beta1_), 0, state_parameters_aad),
        x[1],
        0.0001,
        0.9999);

    x_aad[2] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(beta2_), 0, state_parameters_aad), x[2], 0.0001, 5.);

    x_aad[3] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(d_), 0, state_parameters_aad), x[3], 0.00001, 0.9999);

    x_aad[4] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(vol_of_vol_), 0, state_parameters_aad), x[4], 0., 5.);

    x_aad[5] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(rho_), 0, state_parameters_aad),
        x[5],
        -0.9999,
        0.9999);

    x_aad[6] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(asymptotic_volatilty_low_), 0, state_parameters_aad),
        x[6],
        0.0001,
        1.);
};

//-----------------------------------------------------------------------------
std::vector<double> zabr_mixture_analytics::initialize_parameters_to()
{
    return {
        map_to_R(alpha_, 0, 1.),
        map_to_R(beta1_, 0.0001, 0.9999),
        map_to_R(beta2_, 0.0001, 5.),
        map_to_R(d_, 0.00001, 0.9999),
        map_to_R(vol_of_vol_, 0., 5.),
        map_to_R(rho_, -0.9999, 0.9999),
        map_to_R(asymptotic_volatilty_low_, 0.0001, 1.)};
};

//-----------------------------------------------------------------------------
ptr_unique_mutable<zabr_analytics> zabr_mixture_analytics::calibrator(
    const zabr_analytics* obj) const
{
    const auto* casted_obj = dynamic_cast<const zabr_mixture_analytics*>(obj);

    // If the cast fails (i.e., obj is not of type zabr_classical_analytics), handle it
    if (!casted_obj)
    {
        throw std::invalid_argument("Object is not of type zabr_classical_analytics");
    }

    auto new_obj = std::make_unique<zabr_mixture_analytics>(*casted_obj);

    return new_obj;
}
}  // namespace quarisma