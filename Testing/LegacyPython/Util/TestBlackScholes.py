"""Test the wrapping of std::vector

Created on Jul 28, 2018 by David Gobbi
"""

from datetimemodules.test import Testing
from datetimemodules.Util import blackScholes


class TestBlackScholes(Testing.datetimeTest):
    def testBlackScholesPrice(self):
        forward = 0.5
        strike = 0.2
        expiry = 0.08
        volatility = 0.5
        is_call = 1
        numeraire = 1
        P_BS = blackScholes.price(
            forward, strike, expiry, volatility, numeraire, is_call
        )
        IV_BS = blackScholes.implied_volatility(
            forward, strike, expiry, P_BS, numeraire, is_call, 1e-10, 6
        )
        print("IV  is", IV_BS)
        diff = abs(volatility - IV_BS)
        print("difference is ", diff)


if __name__ == "__main__":
    Testing.main([(TestBlackScholes, "test")])
