#include "model/zabr/zabr_classical_analytics.h"

#include <algorithm>  // for transform, upper_bound
#include <cmath>      // for pow, log, sqrt, fabs
#include <cstddef>    // for size_t

#include "common/constants.h"  // for is_almost_zero
#include "common/finite_difference.h"
#include "common/runge_kutta_solver.h"  // for runge_kutta_solver
#include "common/tridiagonal_operations.h"
#include "distribution/normal_distribution.h"
#include "model/bachelier.h"
#include "model/black_scholes.h"
#include "optimization_algorithm/parameters_mapping.h"
#include "util/exception.h"  // for QUARISMA_CHECK_DEBUG

namespace quarisma
{
//-----------------------------------------------------------------------------
zabr_classical_analytics::zabr_classical_analytics(
    const double expiry,
    const double forward,
    const double beta,
    const double shift,
    const double alpha,
    const double epsi,
    const double rho,
    const double gamma,
    bool         use_vol_adjustement)
    : zabr_analytics(expiry, forward, epsi, rho, gamma, use_vol_adjustement),
      alpha_(alpha),
      beta_(beta),
      shift_(shift),
      beta_close_to_one_(is_almost_zero(beta - 1.))

{
    AAD_REGISTER_PARAMETER(alpha_, 1);
    AAD_REGISTER_PARAMETER(beta_, 1);
    AAD_REGISTER_PARAMETER(shift_, 1);
}

//-----------------------------------------------------------------------------
double zabr_classical_analytics::sigma(double strike) const
{
    return alpha_ * pow(strike - shift_, beta_);
};

//-----------------------------------------------------------------------------
void zabr_classical_analytics::sigma_aad(
    double output_aad, double strike, double* state_parameters_aad) const
{
    auto tmp = alpha_ * pow(strike - shift_, beta_);

    const auto alpha_aad = output_aad * tmp / alpha_;
    update_state_parameters(alpha_aad, AAD_OFFSET(alpha_), 0, state_parameters_aad);

    const auto shift_aad = output_aad * beta_ * tmp / (strike - shift_);
    update_state_parameters(shift_aad, AAD_OFFSET(shift_), 0, state_parameters_aad);

    const auto beta_aad = output_aad * log(strike - shift_) * tmp;
    update_state_parameters(beta_aad, AAD_OFFSET(beta_), 0, state_parameters_aad);
}

//-----------------------------------------------------------------------------
//tex:
// intermediate variable: $$\int_{K}^{F}\frac{ds}{\sigma(s)}$$

void zabr_classical_analytics::integral_inverse_volatility(
    vector<double>& output, const vector<double>& strikes) const
{
    if (beta_ >= 1.)
    {
        QUARISMA_CHECK(
            strikes[0] > shift_,
            "strikes must be positive (",
            strikes[0],
            ") if beta = 1, beta= ",
            beta_);
    }

    if (beta_close_to_one_)
    {
        output = log((forward_ - shift_) / (strikes - shift_));
    }
    else
    {
        const auto one_minus_beta = 1. - beta_;
        output =
            (std::pow(forward_ - shift_, one_minus_beta) - pow(strikes - shift_, one_minus_beta)) /
            one_minus_beta;
    }
    output /= alpha_;
}

//-----------------------------------------------------------------------------
void zabr_classical_analytics::integral_inverse_volatility_aad(
    vector<double>&       output_aad,
    vector<double>&       output,
    const vector<double>& strikes,
    double*               state_parameters_aad) const
{
    //output = output/alpha_;
    auto alpha_aad = -accumulate(output_aad * output) / alpha_;
    update_state_parameters(alpha_aad, AAD_OFFSET(alpha_), 0, state_parameters_aad);
    output_aad /= alpha_;

    if (beta_close_to_one_)
    {
        //output = log((forward_ - shift_) / (strikes - shift_));

        auto shift_aad =
            accumulate(output_aad * (1. / (strikes - shift_) - 1. / (forward_ - shift_)));
        update_state_parameters(shift_aad, AAD_OFFSET(shift_), 0, state_parameters_aad);
    }
    else
    {
        const auto one_minus_beta = 1. - beta_;
        //AAD:
        //output =
        //    (std::pow(forward_ - shift_, one_minus_beta) - pow(strikes - shift_, one_minus_beta)) /
        //    one_minus_beta;

        output *= alpha_;
        auto shift_aad = accumulate(
            output_aad * (std::pow(forward_ - shift_, -beta_) - pow(strikes - shift_, -beta_)));
        update_state_parameters(shift_aad, AAD_OFFSET(shift_), 0, state_parameters_aad);

        auto beta_aad = -accumulate(output_aad * output) / (one_minus_beta * one_minus_beta) +
                        accumulate(
                            output_aad *
                            (-std::pow(forward_ - shift_, one_minus_beta) * log(forward_ - shift_) +
                             pow(strikes - shift_, one_minus_beta) * log(strikes - shift_))) /
                            one_minus_beta;
        update_state_parameters(beta_aad, AAD_OFFSET(beta_), 0, state_parameters_aad);
    }
}

//-----------------------------------------------------------------------------
void zabr_classical_analytics::initialize_parameters_from(const vector<double>& x)
{
    alpha_      = map_from_R(x[0], 0, 50.);
    beta_       = map_from_R(x[1], 0.00001, 20.);
    vol_of_vol_ = map_from_R(x[2], 0.00001, 5.);
    rho_        = map_from_R(x[3], -0.9999, 0.9999);
};

//-----------------------------------------------------------------------------
void zabr_classical_analytics::initialize_parameters_from_aad(
    vector<double>& x_aad, const vector<double>& x, double* state_parameters_aad)
{
    //alpha_      = map_from_R(x[0], 0, 50.);
    x_aad[0] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(alpha_), 0, state_parameters_aad), x[0], 0, 50.);

    //beta_       = map_from_R(x[1], 0.00001, 20.);
    x_aad[1] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(beta_), 0, state_parameters_aad), x[1], 0.00001, 20.);

    //vol_of_vol_ = map_from_R(x[2], 0.00001, 5.);
    x_aad[2] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(vol_of_vol_), 0, state_parameters_aad),
        x[2],
        0.00001,
        5.);

    //rho_        = map_from_R(x[3], -0.9999, 0.9999);
    x_aad[3] = map_from_R_aad(
        *get_state_parameters_aad(AAD_OFFSET(rho_), 0, state_parameters_aad),
        x[3],
        -0.9999,
        0.9999);
};

//-----------------------------------------------------------------------------
std::vector<double> zabr_classical_analytics::initialize_parameters_to()
{
    return {
        map_to_R(alpha_, 0, 50.),
        map_to_R(beta_, 0.00001, 20.),
        map_to_R(vol_of_vol_, 0.00001, 5.),
        map_to_R(rho_, -0.9999, 0.9999)};
};

//-----------------------------------------------------------------------------
ptr_unique_mutable<zabr_analytics> zabr_classical_analytics::calibrator(
    const zabr_analytics* obj) const
{
    const auto* casted_obj = dynamic_cast<const zabr_classical_analytics*>(obj);

    // If the cast fails (i.e., obj is not of type zabr_classical_analytics), handle it
    if (!casted_obj)
    {
        throw std::invalid_argument("Object is not of type zabr_classical_analytics");
    }

    auto new_obj = std::make_unique<zabr_classical_analytics>(*casted_obj);

    return new_obj;
}
}  // namespace quarisma
