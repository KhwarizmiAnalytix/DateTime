"""Test the wrapping of std::vector

Created on Jul 28, 2018 by David Gobbi
"""

from quarismamodules.test import Testing
from quarismamodules.Util import bachelier


class TestBachelier(Testing.quarismaTest):
    def testBachelierPrice(self):
        forward = 0.5
        strike = 0.2
        expiry = 0.08
        volatility = 0.5
        is_call = 1
        numerair = 1
        P0 = bachelier.price(forward, strike, expiry, volatility, is_call, numerair)
        print("price is", P0)
        IV = bachelier.implied_volatility(
            forward, strike, expiry, P0, numerair, is_call
        )
        diff = abs(volatility - IV)
        self.assertLess(diff, 1e-14)


if __name__ == "__main__":
    Testing.main([(TestBachelier, "test")])
