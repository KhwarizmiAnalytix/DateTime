#pragma once

#include <algorithm>
#include <array>
#include <complex>
#include <limits>  // for numeric_limits
#include <vector>

#include "UtilModule.h"  // for UTIL_API
#include "common/pointer.h"
#include "model/option_types.h"
#include "terminals/vector.h"

namespace quarisma
{
// tex:
// \brief calculates the implied volatility \(\sigma(z)\) for a given \(z\).
//
// the formula used is:
// \[
// \sigma(z) = \text{vol} \cdot \left( 0.5 \cdot (1 + b \cdot z) + \sqrt{(1 + b \cdot z)^2 + 0.5 \cdot c \cdot z^2} \right)
// \]
//
// where:
// \[
// b = \frac{\text{skew}}{\text{power}}, \quad c = \frac{1}{\text{power}} \left( \text{smile} - \frac{\text{skew}^2}{\text{power}} \right)
// \]
//
// \param z normalized strike value.
// \return the calculated implied volatility \(\sigma(z)\).
//
template <typename T>
class sigma_volatility_sa4
{
private:
    T vol_;
    T smile_;
    T skew_;
    T power_;
    T vol_atm_;

public:
    // Constructor
    sigma_volatility_sa4(T vol, T smile, T skew, T power, T vol_atm)
        : vol_(vol), smile_(smile), skew_(skew), power_(power), vol_atm_(vol_atm)
    {
    }

    // Function to calculate implied volatility
    T implied_volatility(
        T forward, T strike, T expiry, QUARISMA_UNUSED quarisma::volatility_type type) noexcept
    {
        const auto z     = log(strike / forward) / (vol_atm_ * sqrt(expiry));
        const auto b     = skew_ / power_;
        const auto c     = (smile_ - skew_ * skew_ * (power_ - 1.0) / power_) / power_;
        const auto z_tmp = (1 + b * z);

        return vol_ *
               std::pow(
                   (0.5 * z_tmp + std::sqrt(0.25 * z_tmp * z_tmp + 0.5 * c * z * z)), 0.5 * power_);
    }
};
}  // namespace quarisma
