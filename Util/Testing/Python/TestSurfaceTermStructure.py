import sys
import os.path

from datetime import date
from quarismamodules.test import Testing
from quarismamodules.Util import monthDayYear, surfaceTermStructure

try:
    import numpy as np
except ImportError:
    print("Numpy (http://numpy.scipy.org) not found.")
    print("This test requires numpy!")
    Testing.skip()

from quarismamodules.util.numpy_support import quarismaToNumpy, numpyToXsigma


class TestSurfaceTermStructure(Testing.quarismaTest):
    def testSurfaceTermStructure(self):
        expiries = [
            monthDayYear(2021, 6, 30).to_datetime(),
            monthDayYear(2025, 6, 30).to_datetime(),
            monthDayYear(2025, 9, 30).to_datetime(),
            monthDayYear(2030, 6, 30).to_datetime(),
        ]
        tenors = [
            monthDayYear(2021, 6, 30).to_datetime(),
            monthDayYear(2030, 6, 30).to_datetime(),
            monthDayYear(2050, 6, 30).to_datetime(),
        ]
        alpha_values = numpyToXsigma(
            np.array(
                [
                    [0.01, 0.01, 0.01],
                    [0.01, 0.01, 0.01],
                    [0.01, 0.01, 0.01],
                    [0.01, 0.01, 0.01],
                ],
                "d",
            )
        )
        surface = surfaceTermStructure(expiries, tenors, alpha_values)
        surf_value = surface.at(45806, 48625)
        self.assertEqual(surf_value, 0.01)
        print(surf_value)


if __name__ == "__main__":
    Testing.main([(TestSurfaceTermStructure, "test")])
