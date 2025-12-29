#pragma once

#include <algorithm>
#include <array>
#include <complex>
#include <limits>  // for numeric_limits
#include <vector>

#include "UtilModule.h"  // for UTIL_API
#include "common/pointer.h"
#include "terminals/vector.h"

namespace quarisma
{
class sigma_volatility_inspired
{
public:
    sigma_volatility_inspired(double fwd, double atm_sigma, double skew, double smil) noexcept
        : forward_(fwd), atm_sigma_(atm_sigma), skew_(skew), smile_(smil)
    {
        initialize();
    }

    UTIL_API ptr_const<sigma_volatility_inspired> calibrate(
        const vector<double>& market_vols, const vector<double>& strikes);

    // Function to calculate the result
    QUARISMA_NODISCARD double svi(double strike) const noexcept
    {
        double x = std::log(strike / forward_) - skew_;
        return std::sqrt(atm_sigma_ * (a_ + (rho_ * x + std::sqrt(smile_ * smile_ + x * x))) / v_);
    }

    void svi(vector<double>& vols, const vector<double>& strikes) const noexcept
    {
        std::transform(
            strikes.begin(), strikes.end(), vols.begin(), [this](double k) { return svi(k); });
    }

    UTIL_API void svi_with_sensitivities(
        QUARISMA_UNUSED const vector<double>& strikes,
        QUARISMA_UNUSED vector<double>&       vols,
        QUARISMA_UNUSED vector<double>&       atm_sensitivity,
        QUARISMA_UNUSED vector<double>&       skew_sensitivity,
        QUARISMA_UNUSED vector<double>&       smile_sensitivity,
        QUARISMA_UNUSED vector<double>&       strike_sensitivity,
        QUARISMA_UNUSED vector<double>&       forward_sensitivity,
        QUARISMA_UNUSED vector<double>&       atm2_sensitivity,
        QUARISMA_UNUSED vector<double>&       forward2_sensitivity,
        QUARISMA_UNUSED vector<double>&       strike2_sensitivity) const
    {
        /*std::transform(
            strikes.begin(), strikes.end(), vols.begin(), [this](double k) { return svi(k); });

        auto x = log(strikes / forward_) - skew_;

        atm_sensitivity   = vols / (2. * atm_sigma_);
        smile_sensitivity = 0.5 * atm_sigma_ * (smil_ / sqrt(smil_ * smil_ + x * x)) / (v_ * vols);

        auto a_aad   = 0.5 * atm_sigma_ / (v_ * vols);
        auto v_aad   = -vols / (2. * v_);
        auto rho_aad = 0.5 * atm_sigma_ * x / (v_ * vols);
        auto x_aad   = 0.5 * atm_sigma_ * (rho_ + x / sqrt(smil_ * smil_ + x * x)) / (v_ * vols);

        rho_aad = rho_aad - 2 * rho_ * a_aad;*/
    }

private:
    void initialize() noexcept
    {
        const double tmp = std::sqrt(skew_ * skew_ + smile_ * smile_);

        rho_ = -skew_ / tmp;
        a_   = 1.0 - rho_ * rho_;
        v_   = a_ + (-rho_ * skew_ + tmp);
    };

    double forward_;
    double atm_sigma_;
    double skew_;
    double smile_;

    double rho_;
    double a_;
    double v_;
};
}  // namespace quarisma
