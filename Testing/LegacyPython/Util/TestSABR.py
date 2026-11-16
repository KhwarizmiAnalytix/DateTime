import math

import numpy as np
from datetimemodules.Market import (
    volatility_model_output_enum,
    volatilityModelConfigPdeClassicBuilder,
    volatilityModelConfigSabrAnalyticBuilder,
    volatilityModelConfigZabrClassicBuilder,
    volatilityModelPdeClassic,
    volatilityModelSabrAnalytic,
    volatilityModelZabrClassic,
    volatilityParameterSabrBuilder,
    volatilityParameterZabrClassicBuilder,
)
from datetimemodules.Math import interpolation_enum
from datetimemodules.test import Testing
from datetimemodules.Util import (
    blackScholes,
)

# Use numpy's linspace for strike generation
strikes = np.linspace(0.00494, 0.262399598, 501)


def SABR_implied_volatility(
    forward, strike, expiry, alpha, beta, nu, rho, shift, dampening=False
):
    parameter = (
        volatilityParameterSabrBuilder()
        .with_alpha(alpha)
        .with_beta(beta)
        .with_nu(nu)
        .with_rho(rho)
        .with_shift(shift)
        .build()
    )

    config = (
        volatilityModelConfigSabrAnalyticBuilder()
        .with_is_skew_dampening(dampening)
        .build()
    )

    obj = volatilityModelSabrAnalytic(forward, expiry, parameter, config)
    p = obj.price(forward, strike, expiry, 1.0, 1.0)
    return blackScholes.implied_volatility(forward, strike, expiry, p, 1.0, 1.0)


class TestSABR(Testing.datetimeTest):
    def setUp(self):
        self.forward = 0.0325
        self.expiry = 1.0
        self.alpha = 0.35
        self.beta = 0.25
        self.nu = 1.0
        self.rho = -0.1
        self.shift = 0.0

    def testSABRApproximation(self):
        vol_false = np.array(
            [
                SABR_implied_volatility(
                    self.forward,
                    strike,
                    self.expiry,
                    self.alpha,
                    self.beta,
                    self.nu,
                    self.rho,
                    self.shift,
                    False,
                )
                for strike in strikes
            ]
        )

        vol_true = np.array(
            [
                SABR_implied_volatility(
                    self.forward,
                    strike,
                    self.expiry,
                    self.alpha,
                    self.beta,
                    self.nu,
                    self.rho,
                    self.shift,
                    True,
                )
                for strike in strikes
            ]
        )

        # Add assertions here to test the results

    def testSABRAPDE(self):
        N, timesteps, nd = 500, 5, 4
        self.forward * nd * math.sqrt(self.expiry)
        # targets = volatilityCalibrationTargetsBuilder().with_strikes(strikes).with_volatilities(volatilities).with_forward(self.forward).with_expiry(self.expiry).build()
        parameter = (
            volatilityParameterSabrBuilder()
            .with_alpha(self.alpha)
            .with_beta(self.beta)
            .with_nu(self.nu)
            .with_rho(self.rho)
            .with_shift(self.shift)
            .build()
        )

        config = (
            volatilityModelConfigPdeClassicBuilder()
            .with_standard_deviation(nd)
            .with_grid_size(N)
            .with_time_steps(timesteps)
            .with_use_uniform_strike_grid(False)
            .with_output_type(volatility_model_output_enum.PRICES)
            .build()
        )

        obj_pde = volatilityModelPdeClassic(
            self.forward,
            self.expiry,
            parameter,
            config,
        )

        vol_pde = np.array(
            [
                blackScholes.implied_volatility(
                    self.forward,
                    strike,
                    self.expiry,
                    obj_pde.price(self.forward, strike, self.expiry, 1.0, 1.0),
                    1.0,
                    1.0,
                )
                for strike in strikes
            ]
        )

        # Add assertions here to test the results

    def testZABR(self):
        expiry, gamma = 10, 1.75
        kl, kh = 0.0, 0.2

        parameter = (
            volatilityParameterZabrClassicBuilder()
            .with_alpha(self.alpha)
            .with_beta(self.beta)
            .with_nu(self.nu)
            .with_rho(self.rho)
            .with_shift(self.shift)
            .with_gamma(gamma)
            .build()
        )
        config = (
            volatilityModelConfigZabrClassicBuilder()
            .with_standard_deviation(5.0)
            .with_grid_size(100)
            .with_output_type(volatility_model_output_enum.PRICES)
            .with_strike_interpolation_type(interpolation_enum.LINEAR)
            .build()
        )

        obj = volatilityModelZabrClassic(
            self.forward,
            expiry,
            parameter,
            config,
        )

        obj.strikes()
        obj.values()

        # obj.values(price_, strikes_, zabr_output_enum.IMPLIED_VOLATILITY, False)
        # implied_vols = obj.implied_volatility(price_, strikes_)

        # Add assertions here to test the results


if __name__ == "__main__":
    Testing.main([(TestSABR, "test")])
