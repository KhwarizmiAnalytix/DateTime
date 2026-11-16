#include "model/zabr/zabr_analytics.h"

#include <algorithm>  // for transform, upper_bound
#include <cmath>      // for pow, log, sqrt, fabs
#include <cstddef>    // for size_t

#include "common/constants.h"  // for is_almost_zero
#include "common/discretization.h"
#include "common/finite_difference.h"
#include "common/runge_kutta_solver.h"  // for runge_kutta_solver
#include "common/tridiagonal_operations.h"
#include "distribution/normal_distribution.h"
#include "model/bachelier.h"
#include "model/black_scholes.h"
#include "model/sabr_analytics.h"
#include "optimization_algorithm/levenberg_marquardt.h"
#include "optimization_algorithm/parameters_mapping.h"
#include "optimization_algorithm/root_finding_algorithms.h"
#include "optimization_algorithm/solver_options/solver_options_lm.h"
#include "util/exception.h"

namespace quarisma
{
namespace
{
//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ void payoff(
    vector<double>& output, const vector<double>& strikes, double forward)
{
    output = fabs(forward - strikes);
}

//-----------------------------------------------------------------------------
__QUARISMA_FORCE_INLINE__ void update_with_payoff(
    vector<double>& output, const vector<double>& strikes, double forward)
{
    output -= fabs(forward - strikes);
    output /= 2.;
}
}  // namespace
//-----------------------------------------------------------------------------
zabr_analytics::zabr_analytics(
    const double expiry,
    const double forward,
    const double vol_of_vol,
    const double rho,
    const double gamma,
    bool         use_vol_adjustement)
    : expiry_(expiry),
      forward_(forward),
      vol_of_vol_(vol_of_vol),
      rho_(rho),
      gamma_(gamma),
      use_vol_adjustement_(use_vol_adjustement),
      gamma_close_to_one_(is_almost_zero(gamma - 1.))
{
    QUARISMA_CHECK_DEBUG(gamma_ >= 0.0, "gamma must be non negative: ", gamma_, " not allowed");
    QUARISMA_CHECK_DEBUG(expiry_ > 0.0, "expiry time must be positive: ", expiry_, " not allowed");

    AAD_REGISTER_PARAMETER(vol_of_vol_, 1);
    AAD_REGISTER_PARAMETER(rho_, 1);
    AAD_REGISTER_PARAMETER(gamma_, 1);
}

//------------------------------------------------------------------------------
ptr_const<zabr_analytics> zabr_analytics::calibrate(
    const ptr_const<zabr_analytics>& initial_guess,
    const std::vector<double>&       market_vols,
    const std::vector<double>&       calibration_strikes,
    size_t                           n,
    const std::vector<double>&       input_strikes)
{
    QUARISMA_CHECK(
        market_vols.size() == calibration_strikes.size(),
        "target vols size(",
        market_vols.size(),
        ") is different from strikes size(",
        calibration_strikes.size(),
        ")");
    auto output = initial_guess->calibrator(initial_guess.get());

    std::vector<double> strikes;
    if (input_strikes.empty())
    {
        strikes =
            zabr_analytics::strike_grid(output->expiry_, output->forward_, n, calibration_strikes);
    }
    else
    {
        QUARISMA_CHECK(input_strikes.size() == n, "input_strikes have the wrong size!");
        strikes = input_strikes;
    }

    vector<double> model_strikes_(strikes);
    vector<double> market_vols_(market_vols);

    std::vector<int> calibration_strikes_offset;
    calibration_strikes_offset.reserve(calibration_strikes.size());

    for (const auto& K : calibration_strikes)
    {
        auto* itr = std::find(model_strikes_.begin(), model_strikes_.end(), K);
        QUARISMA_CHECK(
            itr != model_strikes_.end(),
            "model_strikes_ does not have the calibration strike(",
            K,
            ")");

        auto offset = (int)(itr - model_strikes_.begin());

        calibration_strikes_offset.push_back(offset);

        QUARISMA_CHECK_DEBUG(
            K == model_strikes_[offset],
            "model_strikes_[",
            offset,
            "] != calibration_strike, where calibartion strike: ",
            K,
            " and model_strikes_[",
            offset,
            "]: ",
            model_strikes_[offset]);
    }

    const auto total_size = 12 * n;

    auto* data = allocator<double>::allocate(total_size, device_type::CPU);

    auto* iter = data;

    vector<double> tmp(iter, n);
    iter += n;
    matrix<double> M(iter, 3, n);
    iter += 3 * n;
    vector<double> moneyness(iter, n);
    iter += n;
    vector<double> local_variance(iter, n);
    iter += n;

    const auto  scaling_factor     = 10000;
    const auto& objective_function = [&output,
                                      &model_strikes_,
                                      &calibration_strikes_offset,
                                      &market_vols_,
                                      scaling_factor,
                                      &tmp,
                                      &M,
                                      &moneyness,
                                      &local_variance](const vector<double>& x, vector<double>& y)
    {
        output->initialize_parameters_from(x);

        output->values(
            tmp,
            M,
            moneyness,
            local_variance,
            model_strikes_,
            zabr_output_type::IMPLIED_VOLATILITY,
            false);

        size_t i = 0;
        for (const auto offset : calibration_strikes_offset)
        {
            y[i] = scaling_factor * (market_vols_[i] - tmp[offset]);
            i++;
        }
    };

    double bump = 0.00001;

    vector<double> tmp_aad(iter, n);
    iter += n;
    matrix<double> M_aad(iter, 3, n);
    iter += 3 * n;
    vector<double> moneyness_aad(iter, n);
    iter += n;
    vector<double> local_variance_aad(iter, n);
    iter += n;

    size_t offset = 0;
    output->discover_state_parameters(offset);
    vector<double> state_parameters_aad(offset);

    const auto& objective_function_aad =
        [&market_vols_,
         bump,
         &objective_function,
         &calibration_strikes_offset,
         &output,
         &tmp,
         &M,
         &moneyness,
         &local_variance,
         &tmp_aad,
         &M_aad,
         &moneyness_aad,
         &local_variance_aad,
         &model_strikes_,
         &state_parameters_aad](const vector<double>& x, matrix<double>& y)
    {
#if 0
        int i = 0;
        for (const auto offset : calibration_strikes_offset)
        {
            state_parameters_aad = 0.;
            tmp_aad              = 0.;
            tmp_aad[offset]      = -scaling_factor;

            output->values_aad(
                tmp_aad,
                M_aad,
                moneyness_aad,
                local_variance_aad,
                tmp,
                M,
                moneyness,
                local_variance,
                model_strikes_,
                zabr_output_type::IMPLIED_VOLATILITY,
                state_parameters_aad.data(),
                false);

            output->finalize_aad(state_parameters_aad.data());
            vector<double> y_i = y[i++];
            output->initialize_parameters_from_aad(y_i, x, state_parameters_aad.data());
        }
#else
        auto number_of_targets    = market_vols_.size();
        auto number_of_parameters = x.size();

        vector<double> y_plus(number_of_targets);
        vector<double> y_minus(number_of_targets);

        vector<double> x_tmp(number_of_parameters);
        x_tmp.deepcopy(x);

        for (size_t i = 0; i < number_of_parameters; ++i)
        {
            x_tmp[i] += bump;

            objective_function(x_tmp, y_plus);

            x_tmp[i] -= 2 * bump;
            objective_function(x_tmp, y_minus);

            for (size_t j = 0; j < y_plus.size(); ++j)
            {
                y[j][i] = 0.5 * (y_plus[j] - y_minus[j]) / bump;
            }

            x_tmp[i] = x[i];
        }
#endif
    };

    std::vector<double> x_init = output->initialize_parameters_to();

    solver_options_lm lm_param(200);

    lm_param.set_lambda(5.0e-02);
    lm_param.set_accept_uphill_step(false);
    lm_param.set_use_geodesic(true);
    lm_param.set_type(levenberg_marquardt_type::NIELSEN);
    lm_param.set_alpha(0.75);
    lm_param.set_nu(2.0);
    lm_param.set_parameter_tolerance(0);
    lm_param.set_gradient_tolerance(0.0);
    lm_param.set_epsilon(0.1);
    lm_param.set_function_tolerance(0.001);

    levenberg_marquardt optimiser(
        (int)x_init.size(),
        (int)calibration_strikes.size(),
        objective_function,
        objective_function_aad);

    vector<double> x(x_init.data(), x_init.size());
    auto           optimisation_results = optimiser.solve(x, lm_param);
    optimisation_results.print();

    allocator<double>::free(data, device_type::CPU);

    return output;
}

//-----------------------------------------------------------------------------
void zabr_analytics::values(
    vector<double>&       output,
    const vector<double>& strikes,
    zabr_output_type      output_type,
    bool                  zero_gamma) const
{
    const auto n = strikes.size();

    matrix<double> M(3, n);
    vector<double> moneyness(n);
    vector<double> local_variance(n);

    values(output, M, moneyness, local_variance, strikes, output_type, zero_gamma);
}

//-----------------------------------------------------------------------------
void zabr_analytics::values(
    vector<double>&       output,
    matrix<double>&       M,
    vector<double>&       moneyness,
    vector<double>&       local_variance,
    const vector<double>& strikes,
    zabr_output_type      output_type,
    bool                  zero_gamma) const
{
    const auto n = strikes.size();

    zabr_analytics::intermediate_variable(output, strikes);
    zabr_analytics::moneyness(moneyness, output);
    local_variance_helper(local_variance, strikes, moneyness, output, expiry_);

    std::array<double, 3> second_fd;

    double* convection_ptr = nullptr;

    auto* transition0 = M[0].data();
    auto* transition1 = M[1].data();
    auto* transition2 = M[2].data();

    *transition0++ = 0.;
    *transition1++ = 1.;
    *transition2++ = 0.;

    local_variance *= (0.5 * expiry_);

    for (size_t i = 1; i < n - 1; ++i)
    {
        auto* second_derivative_finite_difference_ptr = second_fd.data();

        quarisma::finite_difference::nonuniform_three_points_derivative_mid(
            strikes.data(), i, convection_ptr, second_derivative_finite_difference_ptr, false);

        const auto std = -local_variance[i];

        *transition0++ = std * second_fd[0];
        *transition1++ = 1. + std * second_fd[1];
        *transition2++ = std * second_fd[2];
    }

    *transition0++ = 0.;
    *transition1++ = 1.;
    *transition2++ = 0.;

    payoff(output, strikes, forward_);

    if (!zero_gamma)
    {
        const auto p0 =
            (forward_ - strikes[0]) +
            2. * quarisma::bachelier::price(
                     forward_, strikes[0], expiry_, (forward_ - strikes[0]) / moneyness[0], 1, -1);

        const auto pn_1 =
            (strikes[n - 1] - forward_) + 2. * quarisma::bachelier::price(
                                                   forward_,
                                                   strikes[n - 1],
                                                   expiry_,
                                                   (forward_ - strikes[n - 1]) / moneyness[n - 1],
                                                   1,
                                                   1);

        output[0]     = p0;
        output[n - 1] = pn_1;

        output[1] -= M[0][1] * p0;
        output[n - 2] -= M[2][n - 2] * pn_1;

        M[2][n - 2] = 0.;
        M[0][1]     = 0.;
    }

    tridiagonal_operations::decomposition(M, 1, n, 1);
    tridiagonal_operations::solve_decomposed(output, M, 1, n, 1);

    switch (output_type)
    {
    case quarisma::zabr_output_type::DENSITY:
    {
        update_with_payoff(output, strikes, forward_);
        output /= local_variance;
        break;
    }
    case quarisma::zabr_output_type::PRICES:
    {
        break;
    }
    case quarisma::zabr_output_type::CALL:
    {
        output = 0.5 * (output + (forward_ - strikes));
        break;
    }
    case quarisma::zabr_output_type::PUT:
    {
        output = 0.5 * (output - (forward_ - strikes));
        break;
    }
    case quarisma::zabr_output_type::CDF:
    {
        update_with_payoff(output, strikes, forward_);
        output /= local_variance;
        double sum = 0;

        size_t i      = 0;
        size_t i_prev = 0;
        for (auto& l : output)
        {
            sum += l * (strikes[i] - strikes[i_prev]);
            i_prev = i;
            i++;
            l = sum;
        }
        break;
    }
    case quarisma::zabr_output_type::IMPLIED_VOLATILITY:
    {
        update_with_payoff(output, strikes, forward_);

        for (size_t i = 0; i < n; ++i)
        {
            const double is_call = forward_ < strikes[i] ? 1. : -1.;

            output[i] =
                bachelier::implied_volatility(forward_, strikes[i], expiry_, output[i], 1, is_call);
        }

        break;
    }
    default:
        break;
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::values_aad(
    vector<double>&       output_aad,
    matrix<double>&       M_aad,
    vector<double>&       moneyness_aad,
    vector<double>&       local_variance_aad,
    vector<double>&       output,
    matrix<double>&       M,
    vector<double>&       moneyness,
    vector<double>&       local_variance,
    const vector<double>& strikes,
    zabr_output_type      output_type,
    double*               state_parameters_aad,
    bool                  zero_gamma) const
{
    const auto n = strikes.size();

    vector<double> intermediate_variable(n);
    vector<double> intermediate_variable_aad(n);

    intermediate_variable_aad = 0.;
    local_variance_aad        = 0.;
    moneyness_aad             = 0.;
    M_aad                     = 0.;

    zabr_analytics::intermediate_variable(intermediate_variable, strikes);
    zabr_analytics::moneyness(moneyness, intermediate_variable);
    local_variance_helper(local_variance, strikes, moneyness, intermediate_variable, expiry_);

    const auto t = (0.5 * expiry_);
    local_variance *= t;

    switch (output_type)
    {
    case quarisma::zabr_output_type::DENSITY:
    {
        //update_with_payoff(output, strikes, forward_);
        //output /= local_variance;
        QUARISMA_NOT_IMPLEMENTED("");
        break;
    }
    case quarisma::zabr_output_type::PRICES:
    {
        break;
    }
    break;
    case quarisma::zabr_output_type::CDF:
    {
        QUARISMA_NOT_IMPLEMENTED("");
        break;
    }

    case quarisma::zabr_output_type::IMPLIED_VOLATILITY:
    {
        for (size_t i = 0; i < n; ++i)
        {
            const double is_call = forward_ < strikes[i] ? 1. : -1.;
            //AAD:
            //output[i] = bachelier::implied_volatility(forward_, strikes[i], expiry_, output[i], 1, is_call);
            auto  vega    = bachelier::vega(forward_, strikes[i], expiry_, output[i], 1);
            auto& vol_aad = output_aad[i];
            if (!is_almost_zero(vol_aad))
            {
                vol_aad /= vega;
            }

            output[i] = bachelier::price(forward_, strikes[i], expiry_, output[i], 1, is_call);
        }
        break;
    }

    default:
        break;
    }

    std::array<double, 3> second_fd;

    double* convection_ptr = nullptr;

    // We assume the decomposed matrix M is not provided; otherwise, this computation would not be necessary.
    double M_0_1   = 0.;
    double M_2_n_2 = 0.;
    {
        {
            auto*  second_derivative_finite_difference_ptr = second_fd.data();
            size_t i                                       = 1;

            quarisma::finite_difference::nonuniform_three_points_derivative_mid(
                strikes.data(), i, convection_ptr, second_derivative_finite_difference_ptr, false);
            M_0_1 = -local_variance[i];
        }
        {
            auto*  second_derivative_finite_difference_ptr = second_fd.data();
            size_t i                                       = n - 2;

            quarisma::finite_difference::nonuniform_three_points_derivative_mid(
                strikes.data(), i, convection_ptr, second_derivative_finite_difference_ptr, false);
            M_2_n_2 = -local_variance[i];
        }
    }

    //AAD:
    tridiagonal_operations::solve_decomposed_aad(M_aad, output_aad, output, M, 1, n, 1);
    tridiagonal_operations::decomposition_aad(M_aad, M, 1, n, 1);

    if (!zero_gamma)
    {
        const auto p0 =
            (forward_ - strikes[0]) +
            2. * quarisma::bachelier::price(
                     forward_, strikes[0], expiry_, (forward_ - strikes[0]) / moneyness[0], 1, -1);

        const auto pn_1 =
            (strikes[n - 1] - forward_) + 2. * quarisma::bachelier::price(
                                                   forward_,
                                                   strikes[n - 1],
                                                   expiry_,
                                                   (forward_ - strikes[n - 1]) / moneyness[n - 1],
                                                   1,
                                                   1);

        output[0]     = p0;
        output[n - 1] = pn_1;

        output[1] += M[0][1] * p0;
        output[n - 2] += M[2][n - 2] * pn_1;

        //AAD:
        //M[2][n - 2] = 0.;
        //M[0][1]     = 0.;
        M_aad[2][n - 2] = 0.;
        M_aad[0][1]     = 0.;

        //AAD:
        //output[1] -= M[0][1] * p0;
        //output[n - 2] -= M[2][n - 2] * pn_1;
        M_aad[0][1] -= output_aad[1] * p0;
        M_aad[2][n - 2] -= output_aad[n - 2] * pn_1;

        const auto p0_aad   = -output_aad[1] * M[0][1];
        const auto pn_1_aad = -output_aad[n - 2] * M[2][n - 2];

        moneyness_aad[0] +=
            -p0_aad * (forward_ - strikes[0]) / (moneyness[0] * moneyness[0]) * 2. *
            quarisma::bachelier::vega(
                forward_, strikes[0], expiry_, (forward_ - strikes[0]) / moneyness[0], 1);

        moneyness_aad[n - 1] += -pn_1_aad * (forward_ - strikes[n - 1]) /
                                (moneyness[n - 1] * moneyness[n - 1]) * 2 *
                                quarisma::bachelier::vega(
                                    forward_,
                                    strikes[n - 1],
                                    expiry_,
                                    (forward_ - strikes[n - 1]) / moneyness[n - 1],
                                    1);
    }

    auto* transition0_aad = M_aad[0].data() + n - 2;
    auto* transition1_aad = M_aad[1].data() + n - 2;
    auto* transition2_aad = M_aad[2].data() + n - 2;

    for (size_t i = n - 2; i >= 1; --i, --transition0_aad, --transition1_aad, --transition2_aad)
    {
        auto* second_derivative_finite_difference_ptr = second_fd.data();

        quarisma::finite_difference::nonuniform_three_points_derivative_mid(
            strikes.data(), i, convection_ptr, second_derivative_finite_difference_ptr, false);

        auto& local_variance_aad_i = local_variance_aad[i];

        //*transition0++ = -std * second_fd[0];
        local_variance_aad_i -= *transition0_aad * second_fd[0];

        //*transition1++ = 1. - std * second_fd[1];
        local_variance_aad_i -= *transition1_aad * second_fd[1];

        //*transition2++ = -std * second_fd[2];
        local_variance_aad_i -= *transition2_aad * second_fd[2];
    }

    local_variance_aad *= t;
    local_variance /= t;

    local_variance_helper_aad(
        moneyness_aad,
        intermediate_variable_aad,
        local_variance_aad,
        local_variance,
        strikes,
        moneyness,
        intermediate_variable,
        expiry_,
        state_parameters_aad);

    zabr_analytics::moneyness_aad(
        intermediate_variable_aad,
        moneyness_aad,
        moneyness,
        intermediate_variable,
        state_parameters_aad);

    zabr_analytics::integral_inverse_volatility_aad(
        intermediate_variable_aad, intermediate_variable, strikes, state_parameters_aad);
}

//-----------------------------------------------------------------------------
void zabr_analytics::implied_volatility(vector<double>& output, const vector<double>& strikes) const
{
    for (size_t i = 0, n = output.size(); i < n; ++i)
    {
        try
        {
            output[i] =
                bachelier::implied_volatility(forward_, strikes[i], expiry_, output[i], 1, 1);
        }
        catch (...)
        {
            output[i] = 10000.;
        }
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::density(
    vector<double>& output, const vector<double>& prices, const vector<double>& strikes)
{
    for (size_t i = 1, n = output.size(); i < n - 1; ++i)
    {
        const auto h_1 = strikes[i + 1] - strikes[i];
        const auto h_0 = strikes[i] - strikes[i - 1];

        output[i] = 2. * (prices[i + 1] * h_0 + h_1 * prices[i - 1] - (h_0 + h_1) * prices[i]) /
                    (h_0 * h_1 * (h_0 + h_1));
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::bachelier_price(
    vector<double>& output, const vector<double>& moneyness, const vector<double>& strikes) const
{
    {
        output = (forward_ - strikes) / moneyness;
    }

    size_t zero_index =
        std::upper_bound(strikes.begin(), strikes.end(), forward_) - strikes.begin();

    if ((zero_index > 0 && is_almost_zero(strikes[zero_index - 1] - forward_)) ||
        zero_index == strikes.size())
    {
        zero_index--;
    }
    output[zero_index] = sigma(forward_);

    size_t i = 0;
    for (auto& tmp : output)
    {
        tmp = quarisma::bachelier::price(forward_, strikes[i++], expiry_, tmp, 1, 1);
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::local_variance_helper(
    vector<double>&       output,
    const vector<double>& strikes,
    const vector<double>& moneyness,
    const vector<double>& intermediate_variable,
    double                dt) const
{
    if (gamma_close_to_one_)
    {
        //tex:
        //$$output =\sqrt{(1-\rho^2+(\nu y - \rho)^2)}$$

        output = fma(vol_of_vol_, intermediate_variable, -rho_);
        output = sqrt((1. - rho_ * rho_) + output * output);
    }
    else
    {
        //tex:
        //$$output =\frac{1}{ODE(y,m)}$$

        ODE(output, intermediate_variable, moneyness);

        output = 1. / output;
    }

    //tex:
    //$$output = \sigma(k)\cdot output$$

    std::transform(
        output.begin(),
        output.end(),
        strikes.begin(),
        output.begin(),
        [this](double x, double strike) { return x * sigma(strike); });

    output = sqr(output);

    if (use_vol_adjustement_)
    {
        const auto tmp = 1. / std::sqrt(dt);

        //tex:
        // $$\xi = \frac{z^{1-\gamma}moneyness}{\sqrt{T}}$$
        // $$var = 2(1 - \xi\frac{N(-\xi)} {n(\xi)})var$$
        const auto n = output.size();
        for (size_t i = 0; i < n; ++i)
        {
            const auto ksi = fabs(moneyness[i] * tmp);

            output[i] *= 2 * (1 - ksi * normal_distribution::cdf_over_density(-ksi));
        }
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::local_variance_helper_aad(
    vector<double>&       moneyness_aad,
    vector<double>&       intermediate_variable_aad,
    vector<double>&       output_aad,
    vector<double>&       output,
    const vector<double>& strikes,
    const vector<double>& moneyness,
    const vector<double>& intermediate_variable,
    double                dt,
    double*               state_parameters_aad) const
{
    const int n = (int)output.size();

    auto rho_aad        = 0.;
    auto vol_of_vol_aad = 0.;
    if (use_vol_adjustement_)
    {
        const auto tmp = 1. / std::sqrt(dt);

        //tex:
        // $$\xi = \frac{z^{1-\gamma}moneyness}{\sqrt{T}}$$
        // $$var = 2(1 - \xi\frac{N(-\xi)} {n(\xi)})var$$

        for (int i = n - 1; i >= 0; --i)
        {
            const auto ksi = fabs(moneyness[i] * tmp);
            const auto w   = normal_distribution::cdf_over_density(-ksi);

            //AAD:
            //output[i] *= 2 * (1 - ksi * normal_distribution::cdf_over_density(-ksi));
            auto ksi_aad = output_aad[i] *
                           (-2.0 * (w - ksi + 0.5 * ksi * w / normal_distribution::density(ksi)));
            output_aad[i] *= 2.0 * (1.0 - ksi * w);
            output[i] /= 2.0 * (1.0 - ksi * w);

            moneyness_aad[i] += copysign(tmp * ksi_aad, moneyness[i]);
        }
    }

    //AAD:
    //output    = sqr(output);
    output = sqrt(output);
    output_aad *= 2. * output;

    for (int i = n - 1; i >= 0; --i)
    {
        const auto K   = strikes[i];
        const auto vol = sigma(K);
        //AAD:
        //output[i] = output[i]*sigma(strikes[i])
        output[i] /= vol;
        sigma_aad(output_aad[i] * output[i], K, state_parameters_aad);
        output_aad[i] *= vol;

        if (gamma_close_to_one_)
        {
            const auto y       = intermediate_variable[i];
            const auto tmp_aad = output_aad[i] / output[i];
            const auto tmp     = (vol_of_vol_ * y - rho_);

            //AAD:
            //tex:
            //$$output =\sqrt{(1-\rho^2+(\nu y - \rho)^2)}$$
            intermediate_variable_aad[i] += tmp_aad * (vol_of_vol_ * tmp);

            vol_of_vol_aad += tmp_aad * (y * tmp);
            rho_aad -= tmp_aad * (tmp + rho_);

            update_state_parameters(
                vol_of_vol_aad, AAD_OFFSET(vol_of_vol_), 0, state_parameters_aad);
            update_state_parameters(rho_aad, AAD_OFFSET(rho_), 0, state_parameters_aad);
        }
        else
        {
            QUARISMA_NOT_IMPLEMENTED("");
        }
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::moneyness(
    vector<double>&       output,
    const vector<double>& intermediate_variable,
    const double          tolerance,
    const double          step,
    const double          step_min) const
{
    if (gamma_close_to_one_)
    {
        //tex:
        // moneyness: $$\frac{\log(\frac{\sqrt{1 - \rho^2 + (\nu y - \rho)^2} + \nu y - \rho}{1 - \rho})}{\nu}$$

        const auto one_minus_rho_2 = 1. - rho_ * rho_;

        output = fma(vol_of_vol_, intermediate_variable, -rho_);
        output = sqrt(one_minus_rho_2 + output * output) + output;
        output = log(output / (1. - rho_)) / vol_of_vol_;
    }
    else
    {
        const auto size = intermediate_variable.size();

        auto zero_index =
            (int)(intermediate_variable.rend() -
                  std::upper_bound(
                      intermediate_variable.rbegin(), intermediate_variable.rend(), 0.0));

        if ((zero_index > 0 && is_almost_zero(intermediate_variable[zero_index - 1] - 0.0)) ||
            zero_index == size)
        {
            zero_index--;
        }
        {
            double intermediate_variable_prev = 0.;
            double f_prev                     = 0.;

            for (int m = zero_index; m < (int)size; ++m)
            {
                f_prev = runge_kutta_solver::solve_adaptive(
                    [&](double x, double f) { return ODE(x, f); },
                    f_prev,
                    intermediate_variable_prev,
                    intermediate_variable[m],
                    tolerance,
                    step,
                    step_min);

                output[m]                  = f_prev;
                intermediate_variable_prev = intermediate_variable[m];
            }
        }
        {
            double intermediate_variable_prev = 0.;
            double f_prev                     = 0.;
            for (int m = zero_index - 1; m >= 0; --m)
            {
                f_prev = runge_kutta_solver::solve_adaptive(
                    [&](double x, double f) { return ODE(x, f); },
                    f_prev,
                    intermediate_variable_prev,
                    intermediate_variable[m],
                    tolerance,
                    step,
                    step_min);

                output[m]                  = f_prev;
                intermediate_variable_prev = intermediate_variable[m];
            }
        }
    }
}

//-----------------------------------------------------------------------------
void zabr_analytics::moneyness_aad(
    vector<double>&            intermediate_variable_aad,
    vector<double>&            output_aad,
    vector<double>&            output,
    const vector<double>&      intermediate_variable,
    QUARISMA_UNUSED double*      state_parameters_aad,
    QUARISMA_UNUSED const double tolerance,
    QUARISMA_UNUSED const double step,
    QUARISMA_UNUSED const double step_min) const
{
    if (gamma_close_to_one_)
    {
        //tex:
        // moneyness: $$\frac{\log{(output)}}{\nu}$$
        auto vol_of_vol_aad = -accumulate(output_aad * output) / vol_of_vol_;

        output = exp(output * vol_of_vol_);

        output_aad *= 1. / (output * vol_of_vol_);

        //tex:
        //$$output=\frac{\sqrt{1 - \rho^2 + (\nu y - \rho)^2} + \nu y - \rho}{1 - \rho}$$
        output_aad /= (1. - rho_);
        auto rho_aad = -accumulate(output_aad * output) / ((1. - rho_));

        const auto one_minus_rho_2 = 1. - rho_ * rho_;
        output                     = fma(vol_of_vol_, intermediate_variable, -rho_);
        output                     = sqrt(one_minus_rho_2 + output * output);

        //tex:
        //$$output=\sqrt{1 - \rho^2 + (\nu y - \rho)^2}+\nu y-\rho$$
        rho_aad -= accumulate(output_aad * (vol_of_vol_ * intermediate_variable / output + 1.));

        output_aad *= (1 + (vol_of_vol_ * intermediate_variable - rho_) / output);

        intermediate_variable_aad += output_aad * vol_of_vol_;
        vol_of_vol_aad = accumulate(output_aad * intermediate_variable);

        update_state_parameters(vol_of_vol_aad, AAD_OFFSET(vol_of_vol_), 0, state_parameters_aad);
        update_state_parameters(rho_aad, AAD_OFFSET(rho_), 0, state_parameters_aad);
    }
    else
    {
        QUARISMA_NOT_IMPLEMENTED("");
    }
}

//-----------------------------------------------------------------------------
//tex:
// intermediate variable: $$y=z^{\gamma -2}\int_{K}^{F}\frac{1}{\sigma(s)}ds$$

void zabr_analytics::intermediate_variable(
    vector<double>& output, const vector<double>& strikes) const
{
    integral_inverse_volatility(output, strikes);
}

//-----------------------------------------------------------------------------
double zabr_analytics::ODE(const double x, const double f) const
{
    const auto tmp = std::fma((gamma_ - 2.) * vol_of_vol_, x, rho_);

    //tex:
    // $$tmp =(\gamma - 2.)\nu x + \rho$$
    // $$A(x) = 1 + (2-\gamma)^2\nu^2x^2 + 2\rho(\gamma-2)\nu x=((\gamma - 2.)\nu x + \rho)^2+(1-\rho^2)$$
    // $$B(x) = 2(1-\gamma)\nu(\rho + (\gamma-2)\nu x)$$
    // $$C(x) = (1-\gamma)^2\nu^2 $$

    const auto a_x    = 1. - rho_ * rho_ + tmp * tmp;
    const auto sqrt_c = (1. - gamma_) * vol_of_vol_ * f;
    const auto b_x    = sqrt_c * tmp;

    //tex:
    // $$F(y,f)=\frac{-B(x)f+\sqrt{B^2(x)f^2-4A(x)(C(x)f-1)}}{2A(x)}$$

    return (-b_x + std::sqrt(b_x * b_x - a_x * (sqrt_c * sqrt_c - 1.))) / (a_x);
}

//-----------------------------------------------------------------------------
void zabr_analytics::ODE(
    vector<double>& output, const vector<double>& x, const vector<double>& f) const
{
    output                       = fma((gamma_ - 2.) * vol_of_vol_, x, rho_);
    const auto c                 = (1. - gamma_) * vol_of_vol_;
    const auto one_minus_rho_sqr = 1. - rho_ * rho_;

    size_t i = 0;
    for (auto& tmp : output)
    {
        //tex:
        // $$y =(\gamma - 2.)\nu x + \rho$$
        // $$A(x) = 1 + (2-\gamma)^2\nu^2x^2 + 2\rho(\gamma-2)\nu x=y^2+(1-\rho^2)$$
        // $$B(x) = 2(1-\gamma)\nu(\rho + (\gamma-2)\nu x)=2(1-\gamma)\nu y$$
        // $$C(x) = (1-\gamma)^2\nu^2 $$

        const auto a      = one_minus_rho_sqr + tmp * tmp;
        const auto sqrt_c = c * f[i];
        const auto b      = sqrt_c * tmp;

        //tex:
        // $$F(y,f)=\frac{-B(x)f+\sqrt{B^2(x)f^2-4A(x)(C(x)f^2-1)}}{2A(x)}$$

        tmp = (-b + std::sqrt(b * b - a * (sqrt_c * sqrt_c - 1.))) / (a);
        ++i;
    }
}

//-----------------------------------------------------------------------------
size_t zabr_analytics::find_forward(const vector<double>& strikes) const
{
    size_t zero_index =
        std::upper_bound(strikes.begin(), strikes.end(), forward_) - strikes.begin();

    if ((zero_index > 0 && is_almost_zero(strikes[zero_index - 1] - forward_)) ||
        zero_index == strikes.size())
    {
        zero_index--;
    }

    return zero_index;
}

//-----------------------------------------------------------------------------
//tex:
// intermediate variable: $$\int_{K}^{F}\frac{1}{\sigma(s)}ds$$

void zabr_analytics::integral_inverse_volatility(
    vector<double>& output, const vector<double>& strikes) const
{
    QUARISMA_CHECK_DEBUG(std::is_sorted(strikes.begin(), strikes.end()), "strikes must be sorted");

    const auto size = strikes.size();

    const size_t fwd_offset = find_forward(strikes);

    // Calculate inverse volatilities and store in output
    std::transform(
        strikes.begin(),
        strikes.end(),
        output.begin(),
        [this](double strike) { return 1.0 / sigma(strike); });

    // Calculate integral from 0 to F
    double integral_0_to_F = 0.0;
    for (size_t i = 1; i <= fwd_offset; ++i)
    {
        integral_0_to_F += (strikes[i] - strikes[i - 1]) * (output[i] + output[i - 1]);
    }
    integral_0_to_F *= 0.5;

    // Calculate full integral and update output
    double running_sum = 0.0;

    auto prev = output[0];
    for (size_t i = 1; i < size; ++i)
    {
        running_sum += (strikes[i] - strikes[i - 1]) * (output[i] + prev);
        prev      = output[i];
        output[i] = fma(-0.5, running_sum, integral_0_to_F);
    }
    output[0] = integral_0_to_F;
}

//-----------------------------------------------------------------------------
void zabr_analytics::integral_inverse_volatility_aad(
    vector<double>& output_aad,
    QUARISMA_UNUSED vector<double>& output,
    const vector<double>&         strikes,
    double*                       state_parameters_aad) const
{
    const auto size = strikes.size();

    const size_t fwd_offset = find_forward(strikes);

    double integral_0_to_F_aad = output_aad[0];
    double running_sum_aad     = 0.0;
    double prev_aad            = 0.0;
    for (size_t i = size - 1; i > 0; --i)
    {
        //running_sum += (strikes[i] - strikes[i - 1]) * (output[i] + output[i - 1]);
        //output[i] = fma(-0.5, running_sum, integral_0_to_F);
        integral_0_to_F_aad += output_aad[i];
        running_sum_aad -= 0.5 * output_aad[i];
        auto dk       = (strikes[i] - strikes[i - 1]);
        output_aad[i] = dk * running_sum_aad + prev_aad;
        prev_aad      = dk * running_sum_aad;
    }
    output_aad[0] = prev_aad;

    //integral_0_to_F *= 0.5;
    integral_0_to_F_aad *= 0.5;

    for (size_t i = fwd_offset; i > 0; --i)
    {
        //integral_0_to_F += (strikes[i] - strikes[i - 1]) * (output[i] + output[i - 1]);
        auto dk = (strikes[i] - strikes[i - 1]);
        output_aad[i] += integral_0_to_F_aad * dk;
        output_aad[i - 1] += integral_0_to_F_aad * dk;
    }

    for (size_t i = size; i > 0; --i)
    {
        auto K = strikes[i - 1];
        //output[i - 1]=1/sigma(strikes[i - 1])
        auto vol = sigma(K);
        sigma_aad(-output_aad[i - 1] / (vol * vol), K, state_parameters_aad);
    }
}

//-----------------------------------------------------------------------------
//AAD
void zabr_analytics::initialize_aad()
{
    AAD_REGISTER_PARAMETER(vol_of_vol_, 1);
    AAD_REGISTER_PARAMETER(rho_, 1);
    AAD_REGISTER_PARAMETER(gamma_, 1);
};

//------------------------------------------------------------------------------
std::vector<double> zabr_analytics::strike_grid(
    double                     expiry,
    double                     fwd,
    size_t                     n,
    const std::vector<double>& calibration_strikes,
    size_t                     m,
    double                     alpha,
    double                     beta,
    double                     rho,
    double                     vol_of_vol,
    double                     vol_of_vol_lower,
    double                     vol_of_vol_decay,
    double                     vol_of_vol_power,
    double                     displacement,
    QUARISMA_UNUSED double       fwd_ref,
    QUARISMA_UNUSED double       fwd_decay,
    double                     p_min,
    double                     p_max,
    double                     tolerance)
{
    auto k_min = normal_distribution::inv_cdf_fast(p_min);
    auto k_max = normal_distribution::inv_cdf_fast(p_max);

    //const double f0 = fwd + (1.0 - std::exp(fwd_decay * expiry)) * (fwd_ref - fwd);
    const double x = 2.0 * vol_of_vol_decay * expiry;

    const double nu = std::max(
        vol_of_vol_lower, vol_of_vol * std::pow((1.0 - std::exp(-x)) / x, vol_of_vol_power));

    const double stdev = (std::sqrt(std::exp(nu * nu * expiry) - 1.0) * alpha / nu);

    double delta = (0.0 - k_min) / static_cast<double>(m / 2);  //NOLINT

    std::vector<double> K(m);
    for (size_t i = 0; i <= m / 2; ++i)
    {
        double k = k_min + static_cast<double>(i) * delta;
        K[i]     = fwd + k * stdev;
    }

    auto F = [alpha, fwd, expiry, beta, nu, rho, displacement](double /*strike*/)
    {
        constexpr double delta = 0.000001;

        const double p1 = 0.;  //sabr_analytics::price(
            //fwd, strike - delta, expiry, 1.0, 1.0, alpha, beta, nu, rho, displacement, true);

        const double p2 = 0.;  //sabr_analytics::price(
            //fwd, strike + delta, expiry, 1.0, 1.0, alpha, beta, nu, rho, displacement, true);

        return 1.0 + (p2 - p1) / (2.0 * delta);
    };

    delta = (k_max - 0.) / static_cast<double>(m / 2 - 1);  //NOLINT

    k_min = K[m / 2];
    int j = 1;
    for (size_t i = m / 2 + 1; i < m; ++i)
    {
        const double p_i = normal_distribution::cdf(static_cast<double>(j++) * delta);

        k_max = 2.0 * abs(k_min);

        while (F(k_max) < p_i)
        {
            k_max *= 2.0;
        }

        while (F(k_min) > p_i)
        {
            if (k_min < 0.)
            {
                k_min *= 5.0;
            }
            else
            {
                k_min /= 2.0;
            }
        }

        auto& k = K[i];
        QUARISMA_CHECK(
            root_finding_algorithms::brent(F, k_min, k_max, k, p_i, tolerance),
            "Brent method did not converge for p_i ",
            p_i);
        k_min = k;
    }

    //K[m - 1] = std::max(0.2, K[m - 1]);

    /*double k_mid         = output[n / 2];
    double dk            = k_mid - output[n / 2 - 1];
    bool   update_strike = false;
    for (i = n / 2 + 1; i < n; ++i)
    {
        auto& k = output[i];

        if (i == n / 2 + 1)
        {
            if ((k - k_mid) < dk)
            {
                auto tmp = k;
                k = k_mid + dk;

                k_mid         = tmp;
                update_strike = true;
            }
        }

        if (update_strike && i > n / 2 + 1)
        {
            auto tmp = k;
            dk += k - k_mid;
            k += dk;
            k_mid = tmp;
        }
    }*/

    if (!calibration_strikes.empty())
    {
        K.insert(K.end(), calibration_strikes.begin(), calibration_strikes.end());

        std::sort(K.begin(), K.end());
        K.erase(
            std::unique(
                K.begin(),
                K.end(),
                [&](const double& a, const double& b)
                { return std::abs(a - b) < std::numeric_limits<double>::epsilon(); }),
            K.end());
    }

    return discretization::extend_vector_uniform(K.data(), K.size(), n);
}
}  // namespace quarisma
