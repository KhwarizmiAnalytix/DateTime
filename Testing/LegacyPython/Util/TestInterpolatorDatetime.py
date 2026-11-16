from datetimemodules.test import Testing
from datetimemodules.Util import interpolator_datetime
from datetimemodules.Date import yearMonthDay

class TestInterpolatorDatetime(Testing.datetimeTest):
    def setUp(self):
        """Set up common test data"""
        # Create dates for interpolation
        self.dates = [
            yearMonthDay(2023, 1, 1).to_datetime(),
            yearMonthDay(2023, 2, 1).to_datetime(),
            yearMonthDay(2023, 3, 1).to_datetime(),
            yearMonthDay(2023, 6, 1).to_datetime(),
            yearMonthDay(2023, 12, 1).to_datetime(),
        ]

        # Create values for interpolation
        self.values = [0.01, 0.015, 0.02, 0.025, 0.03]

    def testLinearInterpolation(self):
        """Test linear interpolation between datetime points"""
        # Create a datetime interpolator
        interp = interpolator_datetime(self.dates, self.values)

        # Test exact date lookup
        for i in range(len(self.dates)):
            value = interp.interpolate(self.dates[i])
            self.assertEqual(
                value,
                self.values[i],
                f"Value at exact date {self.dates[i]} should be {self.values[i]}",
            )

        # Test interpolation between dates
        mid_date = yearMonthDay(
            2023, 1, 15
        ).to_datetime()  # Between first and second dates
        mid_value = interp.interpolate(mid_date)

        # Expected value is linear interpolation between 0.01 and 0.015
        # Jan 1 to Feb 1 is 31 days, Jan 15 is 14 days in, so 14/31 of the way
        expected = 0.01 + (0.015 - 0.01) * (14.0 / 31.0)
        self.assertAlmostEqual(
            mid_value,
            expected,
            6,
            f"Interpolated value at {mid_date} should be approximately {expected}",
        )

        # Test another interpolation point
        mid_date2 = yearMonthDay(
            2023, 4, 15
        ).to_datetime()  # Between third and fourth dates
        mid_value2 = interp.interpolate(mid_date2)

        # Expected value is linear interpolation between 0.02 and 0.025
        # Mar 1 to Jun 1 is 92 days, Apr 15 is 45 days in, so 45/92 of the way
        expected2 = 0.02 + (0.025 - 0.02) * (45.0 / 92.0)
        self.assertAlmostEqual(
            mid_value2,
            expected2,
            6,
            f"Interpolated value at {mid_date2} should be approximately {expected2}",
        )

    def testExtrapolation(self):
        """Test extrapolation behavior"""
        # Create a datetime interpolator
        interp = interpolator_datetime(self.dates, self.values)

        # Test extrapolation before first date
        early_date = yearMonthDay(2022, 12, 15).to_datetime()
        early_value = interp.interpolate(early_date)
        self.assertEqual(
            early_value,
            self.values[0],
            "Extrapolation before first date should return first value",
        )

        # Test extrapolation after last date
        late_date = yearMonthDay(2024, 1, 1).to_datetime()
        late_value = interp.interpolate(late_date)
        self.assertEqual(
            late_value,
            self.values[-1],
            "Extrapolation after last date should return last value",
        )

    def testEmptyInterpolator(self):
        """Test behavior with empty interpolator"""
        # Create an empty interpolator
        with self.assertRaises(Exception):
            interpolator_datetime([], [])

    def testSinglePointInterpolator(self):
        """Test behavior with single point interpolator"""
        # Create a single point interpolator
        single_date = [yearMonthDay(2023, 1, 1).to_datetime()]
        single_value = [0.01]
        single_interp = interpolator_datetime(single_date, single_value)

        # Test exact date lookup
        self.assertEqual(
            single_interp.interpolate(single_date[0]),
            single_value[0],
            "Value at exact date should match input value",
        )

        # Test any other date should return the single value
        test_date = yearMonthDay(2024, 1, 1).to_datetime()
        self.assertEqual(
            single_interp.interpolate(test_date),
            single_value[0],
            "Any date in single point interpolator should return the single value",
        )

    def testMismatchedSizes(self):
        """Test behavior with mismatched dates and values arrays"""
        # Create arrays with mismatched sizes
        dates = [
            yearMonthDay(2023, 1, 1).to_datetime(),
            yearMonthDay(2023, 2, 1).to_datetime(),
        ]
        values = [0.01, 0.015, 0.02]

        # Test creating interpolator with mismatched sizes
        with self.assertRaises(Exception):
            interpolator_datetime(dates, values)

    def testUnsortedDates(self):
        """Test behavior with unsorted dates"""
        # Create arrays with unsorted dates
        unsorted_dates = [
            yearMonthDay(2023, 2, 1).to_datetime(),
            yearMonthDay(2023, 1, 1).to_datetime(),
            yearMonthDay(2023, 3, 1).to_datetime(),
        ]
        unsorted_values = [0.015, 0.01, 0.02]

        # Test creating interpolator with unsorted dates
        with self.assertRaises(Exception):
            interpolator_datetime(unsorted_dates, unsorted_values)


if __name__ == "__main__":
    Testing.main([(TestInterpolatorDatetime, "test")])
