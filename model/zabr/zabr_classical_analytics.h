#pragma once

#include <vector>  // for vector

#include "UtilModule.h"  // for UTIL_API, UTIL_VISIBILITY
#include "common/macros.h"
#include "common/wrapping_hints.h"
#include "model/zabr/zabr_analytics.h"
#include "terminals/vector.h"

namespace quarisma
{
class UTIL_VISIBILITY zabr_classical_analytics final : public zabr_analytics
{
public:
    /**
    //tex:
    // the voltility function: $$\sigma(F_t)=(F_t-shift)^{\beta}$$ $$\varepsilon(z_t)=\epsilon z_t^{\gamma-1}$$
    // $$\beta:\quad \textrm{skew parameter} \quad $$
    **/

    UTIL_API zabr_classical_analytics(
        const double expiry,
        const double forward,
        const double beta,
        const double shift,
        const double alpha,
        const double epsi,
        const double rho,
        const double gamma,
        bool         use_vol_adjustement = true);

    //volatility function:
    UTIL_API double sigma(double strike) const override;

    UTIL_API void sigma_aad(
        double output_aad, double strike, double* state_parameters_aad) const override;

    UTIL_API void finalize_aad(QUARISMA_UNUSED double* parameters) const override {};

protected:
    //tex:
    // intermediate variable: $$x = \int_{K}^{F}\frac{1}{\sigma(s)}ds$$

    UTIL_API void integral_inverse_volatility(
        vector<double>& output, const vector<double>& strikes) const override;

    UTIL_API void integral_inverse_volatility_aad(
        vector<double>&       output_aad,
        vector<double>&       output,
        const vector<double>& strikes,
        double*               state_parameters_aad) const override;

    UTIL_API void initialize_parameters_from(const vector<double>& x) override;

    UTIL_API void initialize_parameters_from_aad(
        vector<double>& x_aad, const vector<double>& x, double* state_parameters_aad) override;

    UTIL_API std::vector<double> initialize_parameters_to() override;

    UTIL_API ptr_unique_mutable<zabr_analytics> calibrator(
        const zabr_analytics* obj) const override;

private:
    double alpha_;
    double beta_;
    double shift_;

    AAD_STATE_PARAMETERS(alpha_);
    AAD_STATE_PARAMETERS(beta_);
    AAD_STATE_PARAMETERS(shift_);

    bool beta_close_to_one_;
};
}  // namespace quarisma
