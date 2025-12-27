from quarismamodules.test import Testing
from quarismamodules.Date import datetimeHelper, tenor, tenor_unit_enum, yearMonthDay


class TestTenor(Testing.quarismaTest):
    def setUp(self):
        """Set up common test data"""
        self.reference_date = yearMonthDay(2023, 1, 15).to_datetime()

    def testTenorCreation(self):
        """Test creation of tenor objects"""
        # Test creating tenors with different units
        t1 = tenor("1D")
        t2 = tenor("2W")
        t3 = tenor("3M")
        t4 = tenor("4Y")

        # Test tenor properties
        self.assertEqual(t1.n(), 1, "Tenor length should be 1")
        self.assertEqual(t1.unit(), tenor_unit_enum.DAY, "Tenor unit should be DAY")

        self.assertEqual(t2.n(), 2, "Tenor length should be 2")
        self.assertEqual(t2.unit(), tenor_unit_enum.WEEK, "Tenor unit should be WEEK")

        self.assertEqual(t3.n(), 3, "Tenor length should be 3")
        self.assertEqual(
            t3.unit(), tenor_unit_enum.MONTH, "Tenor unit should be MONTH"
        )

        self.assertEqual(t4.n(), 4, "Tenor length should be 4")
        self.assertEqual(t4.unit(), tenor_unit_enum.YEAR, "Tenor unit should be YEAR")

        # Test string representation
        self.assertEqual(
            str(t1), "1d", "String representation of 1 day tenor should be '1d'"
        )
        self.assertEqual(
            str(t2), "2w", "String representation of 2 week tenor should be '2w'"
        )
        self.assertEqual(
            str(t3), "3m", "String representation of 3 month tenor should be '3m'"
        )
        self.assertEqual(
            str(t4), "4y", "String representation of 4 year tenor should be '4y'"
        )

    def testTenorFromString(self):
        """Test creating tenors from string representations"""
        # Test creating tenors from strings
        t1 = tenor("1D")
        t2 = tenor("2W")
        t3 = tenor("3M")
        t4 = tenor("4Y")

        # Verify properties
        self.assertEqual(t1.n(), 1, "Tenor should be 1")
        self.assertEqual(t1.unit(), tenor_unit_enum.DAY, "Tenor unit should be DAY")

        self.assertEqual(t2.n(), 2, "Tenor should be 2")
        self.assertEqual(t2.unit(), tenor_unit_enum.WEEK, "Tenor unit should be WEEK")

        self.assertEqual(t3.n(), 3, "Tenor length should be 3")
        self.assertEqual(
            t3.unit(), tenor_unit_enum.MONTH, "Tenor unit should be MONTH"
        )

        self.assertEqual(t4.n(), 4, "Tenor length should be 4")
        self.assertEqual(t4.unit(), tenor_unit_enum.YEAR, "Tenor unit should be YEAR")

        # Test case insensitivity
        t5 = tenor("5d")
        t6 = tenor("6w")
        t7 = tenor("7m")
        t8 = tenor("8y")

        self.assertEqual(t5.n(), 5, "Tenor length should be 5")
        self.assertEqual(t5.unit(), tenor_unit_enum.DAY, "Tenor unit should be DAY")

        self.assertEqual(t6.n(), 6, "Tenor length should be 6")
        self.assertEqual(t6.unit(), tenor_unit_enum.WEEK, "Tenor unit should be WEEK")

        self.assertEqual(t7.n(), 7, "Tenor length should be 7")
        self.assertEqual(
            t7.unit(), tenor_unit_enum.MONTH, "Tenor unit should be MONTH"
        )

        self.assertEqual(t8.n(), 8, "Tenor length should be 8")
        self.assertEqual(t8.unit(), tenor_unit_enum.YEAR, "Tenor unit should be YEAR")

    def testDateArithmetic(self):
        """Test date arithmetic with tenors"""
        # Create test tenors
        one_day = tenor("1D")
        one_week = tenor("1W")
        one_month = tenor("1M")
        one_year = tenor("1Y")

        # Test adding tenors to dates
        date_plus_day = datetimeHelper.add_tenor(self.reference_date, "1D")
        self.assertEqual(
            date_plus_day,
            yearMonthDay(2023, 1, 16).to_datetime(),
            "Adding 1D to Jan 15, 2023 should result in Jan 16, 2023",
        )

        date_plus_week = datetimeHelper.add_tenor(self.reference_date, "1W")
        self.assertEqual(
            date_plus_week,
            yearMonthDay(2023, 1, 22).to_datetime(),
            "Adding 1W to Jan 15, 2023 should result in Jan 22, 2023",
        )

        date_plus_month = datetimeHelper.add_tenor(self.reference_date, "1M")
        self.assertEqual(
            date_plus_month,
            yearMonthDay(2023, 2, 15).to_datetime(),
            "Adding 1M to Jan 15, 2023 should result in Feb 15, 2023",
        )

        date_plus_year = datetimeHelper.add_tenor(self.reference_date, "1Y")
        self.assertEqual(
            date_plus_year,
            yearMonthDay(2024, 1, 15).to_datetime(),
            "Adding 1Y to Jan 15, 2023 should result in Jan 15, 2024",
        )

    def testEdgeCases(self):
        """Test edge cases and special tenors"""
        # Test zero length tenors
        zero_day = tenor("0D")
        zero_month = tenor("0M")

        self.assertEqual(
            str(zero_day), "0d", "String representation of 0 day tenor should be '0d'"
        )
        self.assertEqual(
            str(zero_month),
            "0m",
            "String representation of 0 month tenor should be '0m'",
        )

        # Test negative tenors
        neg_week = tenor("-1W")
        neg_year = tenor("-2Y")

        self.assertEqual(
            str(neg_week),
            "-1w",
            "String representation of -1 week tenor should be '-1w'",
        )
        self.assertEqual(
            str(neg_year),
            "-2y",
            "String representation of -2 year tenor should be '-2y'",
        )

        # Test date arithmetic with negative tenors
        date_minus_week = datetimeHelper.add_tenor(self.reference_date, "-1W")
        self.assertEqual(
            date_minus_week,
            yearMonthDay(2023, 1, 8).to_datetime(),
            "Adding -1W to Jan 15, 2023 should result in Jan 8, 2023",
        )

        date_minus_years = datetimeHelper.add_tenor(self.reference_date, "-2Y")
        self.assertEqual(
            date_minus_years,
            yearMonthDay(2021, 1, 15).to_datetime(),
            "Adding -2Y to Jan 15, 2023 should result in Jan 15, 2021",
        )


if __name__ == "__main__":
    Testing.main([(TestTenor, "test")])
