#pragma once

#include <vector>  // for vector

#include "UtilModule.h"  // for UTIL_API, UTIL_VISIBILITY
#include "common/wrapping_hints.h"
#include "model/zabr/zabr_analytics.h"
#include "terminals/vector.h"

namespace quarisma
{
class UTIL_VISIBILITY zabr_mixture_analytics final : public zabr_analytics
{
public:
    //tex:
    // The volatility function is defined as:
    // $$\sigma(x) =
    // \begin{cases}
    // \alpha e^{E\beta_1}  \left(e^{-E} \tanh(x) + (1 - e^{-E}) \tanh(x)^{\frac{\beta_2}{\beta_1}}\right)^{\beta_1}, & \text{if } x \geq x_0 \\
    // v_1 + p \exp\left(\frac{d_1}{p}(x - x_0) + \frac{1}{2}\left(\frac{d_2}{p} - \left(\frac{d_1}{p}\right)^2\right)(x - x_0)^2\right), & \text{if } x < x_0
    // \end{cases}$$
    //
    // Where:
    // $\alpha$ controls the overall smile level.
    // $\beta_1$ controls ATM skew.
    // $\beta_2$ is the High Strike skew.
    // $E$ (Effective Speed) controls the speed of transition from $\beta_1$ to $\beta_2$.
    // $E = Ud^{w}$.
    // $v_1$ is the volatility level on the left part of the strike $x_0$.
    // $x_0$ is a strike level where $x_0 > 0$.
    // $p = \sigma(x_0) - v_1$.
    //
    // For the case with a local volatility cap:
    // $$\sigma(x) =
    // \begin{cases}
    // \sigma(x), & \text{if } x \leq x_U - S, \\
    // \sigma(x_U), & \text{if } x \geq x_U, \\
    // \sigma(x)(1 - K(\frac{x_U - x}{S})) + \sigma(x_U)K(\frac{x_U - x}{S}), & \text{else}
    // \end{cases}$$
    //
    // Where:
    // $x_U$ is the strike threshold.
    // $S$ is the smoothing parameter.
    // $K(x)$ is the smooth step function described in the document.
    //
    // In the following, we will use the notation $\sigma(x)$ to denote the local volatility.
    //
    // To parameterize the local volatility for strike values $x < x_0$, we consider the function:
    // $$f(x) = \ln\left(\frac{\sigma(x) - v_1}{p}\right), x < x_0$$ \quad (Equation 4.5)
    //
    // Where we consider the general parameterization of $\sigma(x)$:
    // $$\sigma(x) = \alpha e^{E\beta_1}\left(e^{-E}\tanh(x) + (1 - e^{-E})\tanh(x)^{\beta_2/\beta_1}\right)^{\beta_1}$$ \quad (Equation 4.6)
    //
    // Using a 2nd order approximation for $f(x)$ to ensure regularity around $x_0$:
    // $$f(x) = f(x_0) + f'(x_0)(x - x_0) + \frac{1}{2}f''(x_0)(x - x_0)^2$$ \quad (Equation 4.7)
    //
    // Derivatives:
    // $$f'(x) = \frac{\sigma'(x)}{\sigma(x) - v_1}, \quad f''(x) = \frac{\sigma''(x)(\sigma(x) - v_1) - \sigma'(x)^2}{(\sigma(x) - v_1)^2}$$ \quad (Equation 4.8)
    //
    // Boundary conditions:
    // $f(x_0) = 0$, $f'(x_0) = \frac{\sigma'(x_0)}{p} = \frac{1}{2}\frac{\sigma'(x_0 + s) - \sigma'(x_0 - s)}{2s} \approx 1e^{-4}$ \quad (Equation 4.9)
    //
    // Second derivative approximation:
    // $$f''(x_0) = \frac{\sigma''(x_0)}{\sigma(x_0) - v_1} - \frac{\sigma'(x_0)^2}{(\sigma(x_0) - v_1)^2}$$ \quad (Equation 4.10)
    //
    // Approximating with finite differences:
    // $$f''(x_0) = \frac{\sigma'(x_0 + s) + \sigma'(x_0 - s) - 2\sigma'(x_0)}{ps^2} - \left(\frac{\sigma'(x_0)}{p}\right)^2$$ \quad (Equation 4.11)
    //
    // Let:
    // $f'(x_0) = \frac{d_1}{p}$, $f''(x_0) = \frac{d_2}{p} - \left(\frac{d_1}{p}\right)^2$ \quad (Equation 4.12)
    //
    // Definitions:
    // $d_1 = \frac{\sigma'(x_0 + s) - \sigma'(x_0 - s)}{2s}$, $d_2 = \frac{\sigma'(x_0 + s) + \sigma'(x_0 - s) - 2\sigma'(x_0)}{s^2}$ \quad (Equation 4.13)
    //
    // Final form of $f(x)$:
    // $$f(x) = \frac{d_1}{p}(x - x_0) + \frac{1}{2}\left(\frac{d_2}{p} - \left(\frac{d_1}{p}\right)^2\right)(x - x_0)^2$$ \quad (Equation 4.14)
    //
    // Rewritten as:
    // $$f(x) = B \cdot (x - x_0) + A \cdot (x - x_0)^2$$ \quad (Equation 4.15)
    //
    // Where:
    // $B = \frac{d_1}{p}$, $A = \min\left(\frac{1}{2}\left(\frac{d_2}{p} - B^2\right), C_A\right)$ \quad (Equation 4.16)
    //
    // With $C_A$ as a cap for the value of $A$.
    //
    // To define the upper bound speed $U$, consider a level where the local volatility is independent of $\beta_2$ (ATM). We limit the lower value of the forward $f$ by introducing a cutoff level $C$ and a smoothing value $S$:
    //
    // $$f =
    // \begin{cases}
    // C \cdot (1 - K_2) + f_0 \cdot K_2, & \text{if } C < f_0 \leq C + S \\
    // C, & \text{if } f_0 \leq C
    // \end{cases}$$ \quad (Equation 4.17)
    //
    // Where:
    // $K_2 = K\left(\frac{f_0 - C}{S}\right)$ \quad (Equation 4.18)
    //
    // Smooth-step function $K(x)$:
    // $$K(x) = 6x^5 - 15x^4 + 10x^3$$ \quad (Equation 4.19)
    //
    // The parameters $C$, $S$, and the transformed forward are only applied to define an upper bound for the speed and ensure stability of the numerical transformations.
    //
    // Considering $\tanh(x) \approx x$ and for $d = 1$, we have ATM:
    // $$\sigma(x = f) = \alpha e^{U\beta_1}\left(e^{-U}f + (1 - e^{-U})f^{\beta_2/\beta_1}\right)^{\beta_1}$$ \quad (Equation 4.20)
    //
    // Rewritten:
    // $$\sigma(x = f) = \alpha f^{\beta_1}\left(1 + (e^U - 1)f^{\beta_2/\beta_1 - 1}\right)^{\beta_1}$$ \quad (Equation 4.21)
    //
    // In the case of SABR, the local volatility is equivalent to:
    // $f_{SABR}(x = f) = af^{\beta_1}$ \quad (Equation 4.22)
    //
    // To keep GSABR ATM local volatility similar to SABR, the quantity $g(U)$ should be such that $g(U) \approx 1$:
    // $$g(U) = \left(1 + (e^U - 1)f^{\frac{\beta_2}{\beta_1} - 1}\right)^{\beta_1}$$ \quad (Equation 4.23)
    //
    // Condition for $\epsilon < 1$:
    // $$\left(e^U - 1\right)f^{\frac{\beta_2}{\beta_1} - 1} < \epsilon$$ \quad (Equation 4.24)
    //
    // Upper bound $U$ can be defined as:
    // $$U = \ln\left(1 + \epsilon f^{\frac{\beta_1 - \beta_2}{\beta_1}}\right)$$ \quad (Equation 4.25)
    //
    // Where:
    // $\epsilon$ is such that $\frac{f_{SABR}(f)}{f_{GSABR}(f)} \approx (1 + \delta), \delta < 1$ \quad (Equation 4.26)
    //
    // Finally:
    // $\epsilon < (1 + \delta)^{\frac{1}{\beta_1}} - 1$ \quad (Equation 4.27)
    //
    // Set $\epsilon = (1 + \delta)^{\frac{1}{\beta_1}} - 1$ and $\delta = 0.01$.
    //
    // \section*{4.2.3. Summary}
    //
    // A PDE is deduced and solved that provides approximate Hagan-like implied volatilities for short expiries in the G-SABR model. Then, a function $\sigma(\cdot)$ is found such that for short expiries, the model with deterministic local volatility
    //
    // $$df = \sigma(f) dW, \quad f(0) = f_0$$ \quad (Equation 4.28)
    //
    // has the same approximate Hagan-like implied volatilities as G-SABR.
    //
    // Once $\sigma$ has been found, it can be used in Dupire's PDE to find approximate call prices. The one-step finite difference method is used to solve the PDE, ensuring an arbitrage-free set of prices. c

    UTIL_API zabr_mixture_analytics(
        double expiry,
        double forward,
        double alpha,
        double beta1,
        double beta2,
        double d,
        double asymptotic_volatilty_low,
        double vol_of_vol,
        double rho,
        double gamma                  = 1.0,
        bool   use_vol_adjustement    = true,
        double high_strike_transition = 0.3,
        double low_strike_transition  = 0.02,
        double forward_cut_off        = 0.02,
        double smothing_factor        = 0.001,
        double low_volatility_cap     = 0.5,
        double exponent               = 0.25,
        double delta                  = 0.01);

    //volatility function:
    UTIL_API double sigma(double strike) const override;

    UTIL_API void sigma_aad(
        double output_aad, double strike, double* state_parameters_aad) const override;

    UTIL_API void finalize_aad(double* state_parameters_aad) const override;

protected:
    UTIL_API void initialize_parameters_from(const vector<double>& x) override;

    UTIL_API void initialize_parameters_from_aad(
        vector<double>& x_aad, const vector<double>& x, double* state_parameters_aad) override;

    UTIL_API std::vector<double> initialize_parameters_to() override;
    UTIL_API ptr_unique_mutable<zabr_analytics> calibrator(
        const zabr_analytics* obj) const override;

private:
    void initialize();

    double alpha_;
    double beta1_;
    double beta2_;
    double d_;
    double asymptotic_volatilty_low_;
    double high_strike_transition_;
    double low_strike_transition_;
    double forward_cut_off_;
    double smothing_factor_;
    double low_volatility_cap_;
    double exponent_;
    double delta_;

    AAD_STATE_PARAMETERS(alpha_);
    AAD_STATE_PARAMETERS(beta1_);
    AAD_STATE_PARAMETERS(beta2_);
    AAD_STATE_PARAMETERS(d_);
    AAD_STATE_PARAMETERS(asymptotic_volatilty_low_);
    AAD_STATE_PARAMETERS(high_strike_transition_);
    AAD_STATE_PARAMETERS(low_strike_transition_);
    AAD_STATE_PARAMETERS(forward_cut_off_);
    AAD_STATE_PARAMETERS(smothing_factor_);
    AAD_STATE_PARAMETERS(low_volatility_cap_);
    AAD_STATE_PARAMETERS(exponent_);
    AAD_STATE_PARAMETERS(delta_);

    double asymptotic_volatilty_high_;
    double sigma_low_strike_transition_;
    double p_;
    double A_;
    double B_;
    double beta_;
    double weight_;
    double high_strike_threshold_;

    AAD_STATE_PARAMETERS(asymptotic_volatilty_high_);
    AAD_STATE_PARAMETERS(sigma_low_strike_transition_);
    AAD_STATE_PARAMETERS(p_);
    AAD_STATE_PARAMETERS(A_);
    AAD_STATE_PARAMETERS(B_);
    AAD_STATE_PARAMETERS(beta_);
    AAD_STATE_PARAMETERS(weight_);
    AAD_STATE_PARAMETERS(high_strike_threshold_);

    double d1_;
    double d2_;
};
}  // namespace quarisma
