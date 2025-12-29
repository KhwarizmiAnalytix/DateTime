#include "model/sigma_volatility_inspired.h"

#include <algorithm>
#include <cassert>
#include <cfloat>
#include <cmath>
#include <complex>
#include <iostream>
#include <vector>

#include "common/constants.h"
#include "distribution/normal_distribution.h"
#include "expressions/expressions.h"
#include "matrix_operation/matrix_inversion.h"
#include "optimization_algorithm/levenberg_marquardt.h"
#include "optimization_algorithm/parameters_mapping.h"
#include "optimization_algorithm/root_finding_algorithms.h"
#include "optimization_algorithm/solver_options/solver_options_lm.h"
#include "terminals/matrix.h"
#include "terminals/vector.h"
#include "util/exception.h"

namespace quarisma
{
ptr_const<sigma_volatility_inspired> sigma_volatility_inspired::calibrate(
    const vector<double>& market_vols, const vector<double>& strikes)
{
    QUARISMA_UNUSED double call_put_down = -1000;
    QUARISMA_UNUSED double call_put_up   = 1000;

    QUARISMA_UNUSED auto n = market_vols.size();

    /*vector<double> vols(n);
    vector<double> strike_sensitivity(n);
    vector<double> forward_sensitivity(n);
    vector<double> atm2_sensitivity(n);
    vector<double> forward2_sensitivity(n);
    vector<double> strike2_sensitivity(n);
    vector<double> atm_sensitivity(n);
    vector<double> skew_sensitivity(n);
    vector<double> smile_sensitivity(n);
    vector<double> put_sensitivity(n);
    vector<double> call_sensitivity(n);*/

    const auto  scaling_factor     = 10000;
    const auto& objective_function = [&](const vector<double>& x, vector<double>& y)
    {
        atm_sigma_ = quarisma::map_from_R(x[0], 0.0001, 10);
        skew_      = quarisma::map_from_R(x[1], -100., 100.);
        smile_     = quarisma::map_from_R(x[2], -100., 100.);
        forward_   = quarisma::map_from_R(x[3], 0., 15000.);

        initialize();

        svi(y, strikes);

        y = scaling_factor * (market_vols - y);
    };

    //const auto& objective_function_aad = [&](const vector<double>& x, matrix<double>& y)
    //{
    //    svi_with_sensitivities(
    //        strikes,
    //        vols,
    //        atm_sensitivity,
    //        skew_sensitivity,
    //        smile_sensitivity,
    //        put_sensitivity,
    //        call_sensitivity,
    //        strike_sensitivity,
    //        forward_sensitivity,
    //        atm2_sensitivity,
    //        forward2_sensitivity,
    //        strike2_sensitivity);

    //    for (size_t i = 0; i < n; ++i)
    //    {
    //        y[i][0] =
    //            -scaling_factor * map_from_R_aad(atm_sensitivity[i], x[0], 0.0001, 10);
    //        y[i][1] =
    //            -scaling_factor * map_from_R_aad(skew_sensitivity[i], x[1], -100., 100.);
    //        y[i][2] =
    //            -scaling_factor * map_from_R_aad(smile_sensitivity[i], x[2], -100., 100.);
    //        y[i][3] = -scaling_factor *
    //                  map_from_R_aad(put_sensitivity[i], x[3], call_put_down, call_put_up);
    //        y[i][4] = -scaling_factor * map_from_R_aad(
    //                                        call_sensitivity[i], x[4], call_put_down, call_put_up);
    //        y[i][5] =
    //            -scaling_factor * map_from_R_aad(forward_sensitivity[i], x[5], 0., 15000.);
    //    }
    //};

    solver_options_lm output(150);

    output.set_lambda(1.0e-02);
    output.set_accept_uphill_step(false);
    output.set_type(levenberg_marquardt_type::NIELSEN);
    output.set_alpha(0.75);
    output.set_parameter_tolerance(0);
    output.set_gradient_tolerance(0.0);
    output.set_epsilon(0.1);
    output.set_function_tolerance(0.001);

    levenberg_marquardt optimiser(4, strikes.size(), objective_function);

    vector<double> x_init = {
        map_to_R(atm_sigma_, 0.0001, 10),
        map_to_R(skew_, -100., 100.),
        map_to_R(smile_, -100., 100.),
        map_to_R(forward_, 0., 15000.)};

    auto optimisation_results = optimiser.solve(x_init, output);

    return util::make_ptr_const<sigma_volatility_inspired>(forward_, atm_sigma_, skew_, smile_);
}
}  // namespace quarisma
