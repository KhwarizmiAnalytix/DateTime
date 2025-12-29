#pragma once

#include <vector>  // for vector

#include "UtilModule.h"  // for UTIL_API, UTIL_VISIBILITY
#include "common/aad_state_parameters_manager.h"
#include "terminals/vector.h"

namespace quarisma
{
enum class zabr_output_type : int
{
    DENSITY            = 1,
    PRICES             = 2,
    CALL               = 3,
    PUT                = 4,
    CDF                = 5,
    IMPLIED_VOLATILITY = 6,
};

class UTIL_VISIBILITY zabr_analytics : public aad_state_parameters_manager
{
public:
    /**
    //tex:
    // ZABR SDE: $$dF_t=z_t\sigma(F_t)dW^{s}_t, \quad \textrm{and} \quad dz_t=\varepsilon(z) z_tdW^{z}_t, \quad \textrm{with} \quad dW^{s}_t.dW^{z}_t=\rho dt$$
    // the voltility function: $$\sigma(F_t)$$ $$\varepsilon(z_t)=\nu z_t^{\gamma-1}$$
    // $$z_0:\quad \textrm{initial vol we set }z_0 = 1 \quad $$
    // $$\nu:\quad \textrm{vol of volatilty,} \quad $$
    // $$\rho:\quad \textrm{correlation,} \quad $$
    **/

    UTIL_API zabr_analytics(
        const double expiry,
        const double forward,
        const double vol_of_vol,
        const double rho,
        const double gamma,
        const bool   use_vol_adjustement = true);

    double expiry() const { return expiry_; };
    double forward() const { return forward_; };

    UTIL_API static ptr_const<zabr_analytics> calibrate(
        const ptr_const<zabr_analytics>& initial_guess,
        const std::vector<double>&       market_vols,
        const std::vector<double>&       calibration_strikes,
        size_t                           n,
        const std::vector<double>&       input_strikes = {});

    UTIL_API static void density(
        vector<double>& output, const vector<double>& prices, const vector<double>& strikes);

    UTIL_API void implied_volatility(vector<double>& output, const vector<double>& strikes) const;

    UTIL_API void values(
        vector<double>&       output,
        matrix<double>&       M,
        vector<double>&       moneyness,
        vector<double>&       local_variance,
        const vector<double>& strikes,
        zabr_output_type      output_type,
        bool                  zero_gamma = false) const;

    UTIL_API void values(
        vector<double>&       output,
        const vector<double>& strikes,
        zabr_output_type      output_type,
        bool                  zero_gamma = false) const;

    UTIL_API void values_aad(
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
        bool                  zero_gamma = true) const;

    //volatility function:
    virtual double sigma(double strike) const = 0;

    virtual void sigma_aad(double value_aad, double strike, double* state_parameters_aad) const = 0;

    //-----------------------------------------------------------------------------
    // AAD
    UTIL_API void finalize_aad(double* parameters) const override = 0;

    UTIL_API
    static std::vector<double> strike_grid(
        double                     expiry,
        double                     fwd,
        size_t                     n,
        const std::vector<double>& calibration_strikes = {},
        size_t                     m                   = 8,
        double                     alpha               = 0.01,
        double                     beta                = 0.5,
        double                     rho                 = 0.,
        double                     vol_of_vol          = 1.2,
        double                     vol_of_vol_lower    = 0.1,
        double                     vol_of_vol_decay    = 1.,
        double                     vol_of_vol_power    = 1.,
        double                     displacement        = -0.02,
        double                     fwd_ref             = 0.1,
        double                     fwd_decay           = -12.0,
        double                     p_min               = 0.01,
        double                     p_max               = 0.9999,
        double                     tolerance           = 1.E-7);

protected:
    //tex:
    // intermediate variable: $$x = \int_{K}^{F}\frac{1}{\sigma(s)}ds$$

    UTIL_API virtual void integral_inverse_volatility(
        vector<double>& output, const vector<double>& strikes) const;

    UTIL_API virtual void integral_inverse_volatility_aad(
        vector<double>&       output_aad,
        vector<double>&       output,
        const vector<double>& strikes,
        double*               state_parameters_aad) const;

    size_t find_forward(const vector<double>& strikes) const;

private:
    virtual void initialize_parameters_from(const vector<double>& x) = 0;

    virtual void initialize_parameters_from_aad(
        vector<double>& x_aad, const vector<double>& x, double* state_parameters_aad) = 0;

    virtual std::vector<double> initialize_parameters_to() = 0;

    virtual ptr_unique_mutable<zabr_analytics> calibrator(const zabr_analytics* obj) const = 0;

    void initialize_aad();

    void local_variance_helper(
        vector<double>&       output,
        const vector<double>& strikes,
        const vector<double>& moneyness,
        const vector<double>& intermediate_variable,
        double                dt) const;

    void local_variance_helper_aad(
        vector<double>&       moneyness_aad,
        vector<double>&       intermediate_variable_aad,
        vector<double>&       output_aad,
        vector<double>&       output,
        const vector<double>& strikes,
        const vector<double>& moneyness,
        const vector<double>& intermediate_variable,
        double                dt,
        double*               state_parameters_aad) const;

    void bachelier_price(
        vector<double>&       output,
        const vector<double>& moneyness,
        const vector<double>& strikes) const;

    /**
    //tex:
    // $$moneyness=\frac{F-K}{v},$$ where $v$ is the bachelier implied volatility.
    **/
    void moneyness(
        vector<double>&       output,
        const vector<double>& intermediate_variable,
        const double          tolerance = 1.E-6,
        const double          step      = 1.E-5,
        const double          step_min  = 0.) const;

    void moneyness_aad(
        vector<double>&       intermediate_variable_aad,
        vector<double>&       output_aad,
        vector<double>&       output,
        const vector<double>& intermediate_variable,
        double*               state_parameters_aad,
        const double          tolerance = 1.E-6,
        const double          step      = 1.E-5,
        const double          step_min  = 0.) const;

    void intermediate_variable(vector<double>& output, const vector<double>& strikes) const;

    double ODE(const double x, const double f) const;

    void ODE(vector<double>& output, const vector<double>& x, const vector<double>& f) const;

protected:
    double expiry_;
    double forward_;
    double vol_of_vol_;
    double rho_;
    double gamma_;
    bool   use_vol_adjustement_;
    bool   gamma_close_to_one_;
    AAD_STATE_PARAMETERS(vol_of_vol_);
    AAD_STATE_PARAMETERS(rho_);
    AAD_STATE_PARAMETERS(gamma_);
};
}  // namespace quarisma
