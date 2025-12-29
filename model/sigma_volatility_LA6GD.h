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
//tex:
//the skewtype la6gd formula in latex can be represented as:
//### main formula:
//\[
//\sigma(z) = \text{vol} \left( 1 + \ln \left( b e^{c z} + (1 - b) e^{-p z} \right) \right)^{\frac{\text{power}}{2}}
//\]
//### definitions:
//\[
//b = \frac{\frac{skew}{power}+ap_{adj}}{ac_{adj}+ap_{adj}}, \quad c = \frac{ac_{adj}}{a}, and \quad p = \frac{ap_{adj}}{a}
//\]
//\[
//a = \frac{b(1 - b)(ac_{\text{adj}} + ap_{\text{adj}})^2}{\frac{skew}{power} - (1 - power) (b \cdot ac_{\text{adj}} + (1 - b) \cdot ap_{\text{adj}})^2}
//\]
//\[
//ap_{\text{adj}} = ap_{\text{scale}} \cdot ap + \max \left(0, -\frac{\text{skew}}{\text{power}}\right) \\[1em]
//ac_{\text{adj}} = ac_{\text{scale}} \cdot ac + \max \left(0, \frac{\text{skew}}{\text{power}}\right) \\[1em]
//ac_{\text{scale}} = \sqrt{\frac{1}{4}\left(\frac{\text{skew}}{\text{power}}\right)^2 + \frac{1}{2}\left(\frac{\text{smile}}{\text{power}} + (1-\text{power})\left(\frac{\text{skew}}{\text{power}}\right)^2\right)} + \frac{1}{2}\frac{\text{skew}}{\text{power}} \\[1em]
//ap_{\text{scale}} = ac_{\text{scale}} - \frac{\text{skew}}{\text{power}}\]

template <typename T>
class sigma_volatility_la6gd
{
public:
    sigma_volatility_la6gd(T vol, T smile, T skew, T power, T ac, T ap, T vol_atm)
        : vol_(vol), smile_(smile), skew_(skew), power_(power), ac_(ac), ap_(ap), vol_atm_(vol_atm)
    {
        initialize();
    }

    T implied_volatility(
        T forward, T strike, T expiry, QUARISMA_UNUSED quarisma::volatility_type type) noexcept
    {
        const auto z = log(strike / forward) / (vol_atm_ * sqrt(expiry));
        T exponent   = 1.0 + std::log(b_ * std::exp(c_ * z) + (1.0 - b_) * std::exp(-p_ * z));
        return vol_ * std::pow(exponent, 0.5 * power_);
    }

private:
    void initialize()
    {
        const auto skew_power = skew_ / power_;

        // Calculate scales
        const auto ac_scale_inner =
            0.25 * skew_power * skew_power +
            0.5 * (smile_ / power_ + (1.0 - power_) * skew_power * skew_power);

        const auto ac_scale = std::sqrt(ac_scale_inner) + 0.5 * skew_power;
        const auto ap_scale = ac_scale - skew_power;

        // Calculate adjustments
        const auto ac_adj = ac_scale * ac_ + std::max(0.0, skew_power);
        const auto ap_adj = ap_scale * ap_ + std::max(0.0, -skew_power);

        // Calculate b_
        b_ = (skew_power + ap_adj) / (ac_adj + ap_adj);

        // Calculate a_
        const auto numerator = b_ * (1.0 - b_) * std::pow(ac_adj + ap_adj, 2);
        const auto denominator =
            skew_power - (1.0 - power_) * std::pow(b_ * ac_adj + (1.0 - b_) * ap_adj, 2);
        const auto a = numerator / denominator;

        // Calculate c_ and p_
        c_ = ac_adj / a;
        p_ = ap_adj / a;
    }

    T vol_;
    T smile_;
    T skew_;
    T power_;
    T vol_atm_;
    T ac_;
    T ap_;

    T b_;
    T c_;
    T p_;
};
}  // namespace quarisma
