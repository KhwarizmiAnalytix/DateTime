from datetimemodules.test import Testing
from datetimemodules.Util import calendar
from datetimemodules.Date import yearMonthDay, weekend_type_enum

class TestCalendar(Testing.datetimeTest):
    def setUp(self):
        # Common setup for all tests
        self.year = 2021
        self.holidays_dates = [
            yearMonthDay(self.year, 1, 18).to_datetime(),  # MLK Day
            yearMonthDay(self.year, 1, 25).to_datetime(),  # Custom holiday
            yearMonthDay(self.year, 2, 5).to_datetime(),  # Custom holiday
            yearMonthDay(self.year, 2, 20).to_datetime(),  # Custom holiday
            yearMonthDay(self.year, 2, 28).to_datetime(),  # Custom holiday
        ]
        self.holidays_dates.sort()

        # Create reference dates for testing
        self.monday = yearMonthDay(self.year, 1, 4).to_datetime()  # Monday
        self.tuesday = yearMonthDay(self.year, 1, 5).to_datetime()  # Tuesday
        self.wednesday = yearMonthDay(self.year, 1, 6).to_datetime()  # Wednesday
        self.thursday = yearMonthDay(self.year, 1, 7).to_datetime()  # Thursday
        self.friday = yearMonthDay(self.year, 1, 8).to_datetime()  # Friday
        self.saturday = yearMonthDay(self.year, 1, 9).to_datetime()  # Saturday
        self.sunday = yearMonthDay(self.year, 1, 10).to_datetime()  # Sunday

        # Valuation date for business day calculations
        self.valuation_date = yearMonthDay(self.year, 1, 24).to_datetime()  # Sunday

    def testBasicCalendar(self):
        """Test basic calendar functionality with SATURDAY_SUNDAY weekend type"""
        cal = calendar(weekend_type_enum.SATURDAY_SUNDAY, self.holidays_dates)

        # Test holiday recognition
        for d in self.holidays_dates:
            self.assertFalse(cal.is_business_day(d), f"Date {d} should be a holiday")

        # Test weekend recognition
        self.assertTrue(
            cal.is_business_day(self.monday), "Monday should be a business day"
        )
        self.assertTrue(
            cal.is_business_day(self.friday), "Friday should be a business day"
        )
        self.assertFalse(
            cal.is_business_day(self.saturday), "Saturday should not be a business day"
        )
        self.assertFalse(
            cal.is_business_day(self.sunday), "Sunday should not be a business day"
        )

        # Test business day arithmetic
        d1 = cal.add_business_days(self.valuation_date, -3)
        self.assertEqual(
            d1,
            self.valuation_date - 4,
            "Adding -3 business days from Sunday Jan 24 should result in Wednesday Jan 20",
        )
        self.assertEqual(
            cal.number_of_business_days(self.valuation_date, d1),
            -3,
            "There should be -3 business days between Jan 24 and Jan 20",
        )

        # Test adding positive business days
        d2 = cal.add_business_days(self.monday, 5)
        self.assertEqual(
            d2,
            yearMonthDay(self.year, 1, 11).to_datetime(),
            "Adding 5 business days from Monday Jan 4 should result in Monday Jan 11",
        )

    def testDifferentWeekendTypes(self):
        """Test different weekend type configurations"""
        # Test NONE weekend type
        cal_none = calendar(weekend_type_enum.NONE, self.holidays_dates)
        self.assertTrue(
            cal_none.is_business_day(self.saturday),
            "With NONE weekend type, Saturday should be a business day",
        )
        self.assertTrue(
            cal_none.is_business_day(self.sunday),
            "With NONE weekend type, Sunday should be a business day",
        )

        # Test SATURDAY weekend type
        cal_sat = calendar(weekend_type_enum.SATURDAY, self.holidays_dates)
        self.assertFalse(
            cal_sat.is_business_day(self.saturday),
            "With SATURDAY weekend type, Saturday should not be a business day",
        )
        self.assertTrue(
            cal_sat.is_business_day(self.sunday),
            "With SATURDAY weekend type, Sunday should be a business day",
        )

        # Test SUNDAY weekend type
        cal_sun = calendar(weekend_type_enum.SUNDAY, self.holidays_dates)
        self.assertTrue(
            cal_sun.is_business_day(self.saturday),
            "With SUNDAY weekend type, Saturday should be a business day",
        )
        self.assertFalse(
            cal_sun.is_business_day(self.sunday),
            "With SUNDAY weekend type, Sunday should not be a business day",
        )

        # Test FRIDAY_SATURDAY weekend type
        cal_fri_sat = calendar(weekend_type_enum.FRIDAY_SATURDAY, self.holidays_dates)
        self.assertFalse(
            cal_fri_sat.is_business_day(self.friday),
            "With FRIDAY_SATURDAY weekend type, Friday should not be a business day",
        )
        self.assertFalse(
            cal_fri_sat.is_business_day(self.saturday),
            "With FRIDAY_SATURDAY weekend type, Saturday should not be a business day",
        )
        self.assertTrue(
            cal_fri_sat.is_business_day(self.sunday),
            "With FRIDAY_SATURDAY weekend type, Sunday should be a business day",
        )

        # Test THURSDAY_FRIDAY weekend type
        cal_thu_fri = calendar(weekend_type_enum.THURSDAY_FRIDAY, self.holidays_dates)
        self.assertFalse(
            cal_thu_fri.is_business_day(self.thursday),
            "With THURSDAY_FRIDAY weekend type, Thursday should not be a business day",
        )
        self.assertFalse(
            cal_thu_fri.is_business_day(self.friday),
            "With THURSDAY_FRIDAY weekend type, Friday should not be a business day",
        )
        self.assertTrue(
            cal_thu_fri.is_business_day(self.saturday),
            "With THURSDAY_FRIDAY weekend type, Saturday should be a business day",
        )

    def testCalendarMerging(self):
        """Test merging of calendars with different weekend types and holidays"""
        # Create calendars with different weekend types
        cal_sat_sun = calendar(weekend_type_enum.SATURDAY_SUNDAY, [])
        cal_fri_sat = calendar(weekend_type_enum.FRIDAY_SATURDAY, [])

        # Create calendars with different holidays
        holidays1 = [yearMonthDay(self.year, 1, 18).to_datetime()]  # MLK Day
        holidays2 = [yearMonthDay(self.year, 2, 15).to_datetime()]  # Presidents Day

        cal_holidays1 = calendar(weekend_type_enum.NONE, holidays1)
        cal_holidays2 = calendar(weekend_type_enum.NONE, holidays2)

        # Merge weekend type calendars
        merged_weekend = calendar(cal_sat_sun, cal_fri_sat)

        # Test merged weekend calendar
        self.assertFalse(
            merged_weekend.is_business_day(self.friday),
            "In merged calendar, Friday should not be a business day",
        )
        self.assertFalse(
            merged_weekend.is_business_day(self.saturday),
            "In merged calendar, Saturday should not be a business day",
        )
        self.assertFalse(
            merged_weekend.is_business_day(self.sunday),
            "In merged calendar, Sunday should not be a business day",
        )
        self.assertTrue(
            merged_weekend.is_business_day(self.monday),
            "In merged calendar, Monday should be a business day",
        )

        # Merge holiday calendars
        merged_holidays = calendar(cal_holidays1, cal_holidays2)

        # Test merged holiday calendar
        self.assertFalse(
            merged_holidays.is_business_day(
                yearMonthDay(self.year, 1, 18).to_datetime()
            ),
            "In merged calendar, Jan 18 should not be a business day",
        )
        self.assertFalse(
            merged_holidays.is_business_day(
                yearMonthDay(self.year, 2, 15).to_datetime()
            ),
            "In merged calendar, Feb 15 should not be a business day",
        )

    def testEdgeCases(self):
        """Test edge cases and boundary conditions"""
        cal = calendar(weekend_type_enum.SATURDAY_SUNDAY, self.holidays_dates)

        # Test adding 0 business days
        self.assertEqual(
            cal.add_business_days(self.monday, 0),
            self.monday,
            "Adding 0 business days should return the same date",
        )

        # Test adding business days to a non-business day
        next_business_day = cal.add_business_days(self.saturday, 1)
        self.assertEqual(
            next_business_day,
            yearMonthDay(self.year, 1, 11).to_datetime(),
            "Adding 1 business day to Saturday should result in Monday",
        )

        # Test business days between identical dates
        self.assertEqual(
            cal.number_of_business_days(self.monday, self.monday),
            0,
            "Business days between identical dates should be 0",
        )

        # Test business days spanning multiple weekends and holidays
        start_date = yearMonthDay(self.year, 1, 15).to_datetime()  # Friday
        end_date = yearMonthDay(self.year, 2, 1).to_datetime()  # Monday
        # Expected: 15, 19, 20, 21, 22, 26, 27, 28, 29, 1 (excluding weekends and Jan 18 holiday)
        # That's 10 days total, but Jan 18 is a holiday, so 9 business days
        self.assertEqual(
            cal.number_of_business_days(start_date, end_date),
            9,
            "Business days calculation should correctly handle weekends and holidays",
        )

    def testCalendarWithNoHolidays(self):
        """Test calendar with no holidays"""
        cal = calendar(weekend_type_enum.SATURDAY_SUNDAY, [])

        # Test weekend recognition
        self.assertFalse(
            cal.is_business_day(self.saturday), "Saturday should not be a business day"
        )
        self.assertFalse(
            cal.is_business_day(self.sunday), "Sunday should not be a business day"
        )

        # Test business day arithmetic
        monday_after = cal.add_business_days(self.friday, 1)
        self.assertEqual(
            monday_after,
            yearMonthDay(self.year, 1, 11).to_datetime(),
            "Adding 1 business day to Friday should result in Monday",
        )


if __name__ == "__main__":
    Testing.main([(TestCalendar, "test")])
