from datetime import date, timedelta

from datetimemodules.test import Testing
from datetimemodules.Util import (
    calendar,
    holidayGenerators,
)

from datetimemodules.Date import yearMonthDay, weekend_type_enum
# Try to import QuantLib for comparison
try:
    import QuantLib as ql

    QUANTLIB_AVAILABLE = True
except ImportError:
    QUANTLIB_AVAILABLE = False
    print("QuantLib not available. Skipping QuantLib comparison tests.")

pretorian_to_quantlib = {
    "NYSE": "US_NYSE",
    "LDN": "UK",
    "EUR": "TARGET",
    "TOK": "Japan",
    "ZUR": "Switzerland",
    "TSE": "Canada",
}


class TestHolidayGeneration(Testing.datetimeTest):
    def setUp(self):
        # Common setup for all tests
        self.current_year = 2023
        self.next_year = 2024

        # Years to test for QuantLib comparison
        self.years_to_test = [2023, 2024, 2025]

        # Extended range of years for comprehensive holiday comparison
        self.extended_years_range = list(range(2000, 2071))

        # Map PRETORIAN calendar names to QuantLib calendar names if QuantLib is available
        if QUANTLIB_AVAILABLE:
            # Only include calendars that are definitely available in QuantLib
            self.calendar_map = {
                # "US_NYSE": ql.UnitedStates(ql.UnitedStates.NYSE),
                "UK": ql.UnitedKingdom(ql.UnitedKingdom.Metals),
                "TARGET": ql.TARGET(),
                # "Japan": ql.Japan(),#
                "Switzerland": ql.Switzerland(),
                "Canada": ql.Canada(ql.Canada.TSX),
            }

            # Try to add additional calendars if they're available in this version of QuantLib
            try:
                self.calendar_map["Australia"] = ql.Australia()
            except (AttributeError, TypeError):
                pass

            try:
                self.calendar_map["China"] = ql.China()
            except (AttributeError, TypeError):
                pass

            try:
                self.calendar_map["HongKong"] = ql.HongKong()
            except (AttributeError, TypeError):
                pass

            try:
                self.calendar_map["SouthKorea"] = ql.SouthKorea()
            except (AttributeError, TypeError):
                pass

            try:
                self.calendar_map["Brazil"] = ql.Brazil()
            except (AttributeError, TypeError):
                pass

    def testUSHolidays(self):
        """Test generation of US holidays"""
        # Create a US NYSE calendar
        NYSE_calendar = holidayGenerators.create_calendar(
            "NYSE", self.current_year, self.next_year
        )

        # Test specific US holidays
        # New Year's Day (observed on Monday if Jan 1 is Sunday)
        new_years = yearMonthDay(self.current_year, 1, 2).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(new_years),
            "New Year's Day (observed) should not be a business day",
        )

        # Martin Luther King Jr. Day (third Monday in January)
        mlk_day = yearMonthDay(self.current_year, 1, 16).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(mlk_day),
            "Martin Luther King Jr. Day should not be a business day",
        )

        # Presidents' Day (third Monday in February)
        presidents_day = yearMonthDay(self.current_year, 2, 20).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(presidents_day),
            "Presidents' Day should not be a business day",
        )

        # Memorial Day (last Monday in May)
        memorial_day = yearMonthDay(self.current_year, 5, 29).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(memorial_day),
            "Memorial Day should not be a business day",
        )

        # Independence Day (observed on nearest weekday if July 4 is weekend)
        independence_day = yearMonthDay(self.current_year, 7, 4).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(independence_day),
            "Independence Day should not be a business day",
        )

        # Labor Day (first Monday in September)
        labor_day = yearMonthDay(self.current_year, 9, 4).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(labor_day),
            "Labor Day should not be a business day",
        )

        # Thanksgiving Day (fourth Thursday in November)
        thanksgiving = yearMonthDay(self.current_year, 11, 23).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(thanksgiving),
            "Thanksgiving Day should not be a business day",
        )

        # Christmas Day (observed on nearest weekday if Dec 25 is weekend)
        christmas = yearMonthDay(self.current_year, 12, 25).to_datetime()
        self.assertFalse(
            NYSE_calendar.is_business_day(christmas),
            "Christmas Day should not be a business day",
        )

    def testUKHolidays(self):
        """Test generation of UK holidays"""
        # Create a UK calendar
        uk_calendar = holidayGenerators.create_calendar(
            "LDN", self.current_year, self.next_year
        )

        # Test specific UK holidays
        # New Year's Day (observed on next weekday if Jan 1 is weekend)
        new_years = yearMonthDay(self.current_year, 1, 2).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(new_years),
            "New Year's Day (observed) should not be a business day",
        )

        # Good Friday (varies by year, 2023: April 7)
        good_friday = yearMonthDay(self.current_year, 4, 7).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(good_friday),
            "Good Friday should not be a business day",
        )

        # Easter Monday (varies by year, 2023: April 10)
        easter_monday = yearMonthDay(self.current_year, 4, 10).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(easter_monday),
            "Easter Monday should not be a business day",
        )

        # Early May Bank Holiday (first Monday in May)
        may_bank_holiday = yearMonthDay(self.current_year, 5, 1).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(may_bank_holiday),
            "Early May Bank Holiday should not be a business day",
        )

        # Spring Bank Holiday (last Monday in May)
        spring_bank_holiday = yearMonthDay(self.current_year, 5, 29).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(spring_bank_holiday),
            "Spring Bank Holiday should not be a business day",
        )

        # Summer Bank Holiday (last Monday in August)
        summer_bank_holiday = yearMonthDay(self.current_year, 8, 28).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(summer_bank_holiday),
            "Summer Bank Holiday should not be a business day",
        )

        # Christmas Day (observed on next weekday if Dec 25 is weekend)
        christmas = yearMonthDay(self.current_year, 12, 25).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(christmas),
            "Christmas Day should not be a business day",
        )

        # Boxing Day (observed on next weekday if Dec 26 is weekend)
        boxing_day = yearMonthDay(self.current_year, 12, 26).to_datetime()
        self.assertFalse(
            uk_calendar.is_business_day(boxing_day),
            "Boxing Day should not be a business day",
        )

    def testJointCalendar(self):
        """Test creation and functionality of joint calendars"""
        # Create individual calendars
        us_calendar = holidayGenerators.create_calendar(
            "NYSE", self.current_year, self.next_year
        )
        uk_calendar = holidayGenerators.create_calendar(
            "LDN", self.current_year, self.next_year
        )

        # Create joint calendar using the constructor that takes two calendars
        joint_calendar = calendar(us_calendar, uk_calendar)

        # Test that joint calendar includes holidays from both calendars
        # US-specific holiday: Independence Day
        independence_day = yearMonthDay(self.current_year, 7, 4).to_datetime()
        self.assertFalse(
            joint_calendar.is_business_day(independence_day),
            "Joint calendar should include US Independence Day",
        )

        # UK-specific holiday: Boxing Day
        boxing_day = yearMonthDay(self.current_year, 12, 26).to_datetime()
        self.assertFalse(
            joint_calendar.is_business_day(boxing_day),
            "Joint calendar should include UK Boxing Day",
        )

        # Common holiday: New Year's Day
        new_years = yearMonthDay(self.current_year, 1, 2).to_datetime()
        self.assertFalse(
            joint_calendar.is_business_day(new_years),
            "Joint calendar should include New Year's Day",
        )

        # Test that a business day in both calendars is a business day in joint calendar
        regular_business_day = yearMonthDay(
            self.current_year, 3, 15
        ).to_datetime()  # Regular Wednesday
        self.assertTrue(
            us_calendar.is_business_day(regular_business_day),
            "March 15 should be a US business day",
        )
        self.assertTrue(
            uk_calendar.is_business_day(regular_business_day),
            "March 15 should be a UK business day",
        )
        self.assertTrue(
            joint_calendar.is_business_day(regular_business_day),
            "March 15 should be a business day in joint calendar",
        )

        # Note: There is no create_joint_calendar function in the C++ implementation
        # Instead, we need to create individual calendars and merge them using the calendar constructor

        # Create a joint calendar by creating individual calendars for each region and then merging them
        us_calendar2 = holidayGenerators.create_calendar(
            "NYSE", self.current_year, self.next_year
        )
        uk_calendar2 = holidayGenerators.create_calendar(
            "LDN", self.current_year, self.next_year
        )

        # Create a chain of merged calendars
        joint_calendar_chain = calendar(us_calendar2, uk_calendar2)

        # Verify that the chain method produces equivalent calendars
        self.assertFalse(
            joint_calendar_chain.is_business_day(independence_day),
            "Joint calendar chain should include US Independence Day",
        )
        self.assertFalse(
            joint_calendar_chain.is_business_day(boxing_day),
            "Joint calendar chain should include UK Boxing Day",
        )

    def testCustomHolidayGeneration(self):
        """Test generation of custom holidays"""
        # Create a calendar with custom holidays
        custom_holidays = [
            yearMonthDay(self.current_year, 3, 17).to_datetime(),  # St. Patrick's Day
            yearMonthDay(self.current_year, 10, 31).to_datetime(),  # Halloween
        ]
        custom_calendar = calendar(weekend_type_enum.SATURDAY_SUNDAY, custom_holidays)

        # Test custom holidays
        st_patricks = yearMonthDay(self.current_year, 3, 17).to_datetime()
        self.assertFalse(
            custom_calendar.is_business_day(st_patricks),
            "St. Patrick's Day should not be a business day in custom calendar",
        )

        halloween = yearMonthDay(self.current_year, 10, 31).to_datetime()
        self.assertFalse(
            custom_calendar.is_business_day(halloween),
            "Halloween should not be a business day in custom calendar",
        )

        # Test regular business day
        regular_day = yearMonthDay(self.current_year, 3, 16).to_datetime()
        self.assertTrue(
            custom_calendar.is_business_day(regular_day),
            "March 16 should be a business day in custom calendar",
        )

    def testHolidaysList(self):
        """Test the new holidays_list function"""
        # Get holidays directly using the holidays_list function
        nyse_holidays = holidayGenerators.holidays_list(
            "NYSE", self.current_year, self.current_year
        )

        # Test specific US holidays
        # New Year's Day (observed on Monday if Jan 1 is Sunday)
        new_years = yearMonthDay(self.current_year, 1, 2).to_datetime()
        self.assertIn(
            new_years,
            nyse_holidays,
            "New Year's Day (observed) should be in the holidays list",
        )

        # Martin Luther King Jr. Day (third Monday in January)
        mlk_day = yearMonthDay(self.current_year, 1, 16).to_datetime()
        self.assertIn(
            mlk_day,
            nyse_holidays,
            "Martin Luther King Jr. Day should be in the holidays list",
        )

        # Presidents' Day (third Monday in February)
        presidents_day = yearMonthDay(self.current_year, 2, 20).to_datetime()
        self.assertIn(
            presidents_day,
            nyse_holidays,
            "Presidents' Day should be in the holidays list",
        )

        # Test multi-year holiday list
        multi_year_holidays = holidayGenerators.holidays_list(
            "NYSE", self.current_year, self.next_year
        )

        # Test holidays in current year
        independence_day_current = yearMonthDay(self.current_year, 7, 4).to_datetime()
        self.assertIn(
            independence_day_current,
            multi_year_holidays,
            "Independence Day (current year) should be in the multi-year holidays list",
        )

        # Test holidays in next year
        new_years_next = yearMonthDay(self.next_year, 1, 1).to_datetime()
        self.assertIn(
            new_years_next,
            multi_year_holidays,
            "New Year's Day (next year) should be in the multi-year holidays list",
        )

        # Compare holidays from holidays_list with those from create_calendar
        nyse_calendar = holidayGenerators.create_calendar(
            "NYSE", self.current_year, self.current_year
        )

        # Check a regular business day
        regular_day = yearMonthDay(
            self.current_year, 3, 15
        ).to_datetime()  # Regular Wednesday
        self.assertTrue(
            nyse_calendar.is_business_day(regular_day),
            "March 15 should be a business day in NYSE calendar",
        )
        self.assertNotIn(
            regular_day, nyse_holidays, "March 15 should not be in the holidays list"
        )

    def _get_quantlib_holidays(self, pretorian_calendar_name, year):
        """Get holidays for a specific year from QuantLib"""
        if not QUANTLIB_AVAILABLE:
            return []

        quantlib_calendar_name = pretorian_to_quantlib.get(
            pretorian_calendar_name, pretorian_calendar_name
        )

        if quantlib_calendar_name not in self.calendar_map:
            self.fail(
                f"Calendar {pretorian_calendar_name} (QuantLib: {quantlib_calendar_name}) not mapped to QuantLib"
            )

        ql_calendar = self.calendar_map[quantlib_calendar_name]
        holidays = []

        # Create a QuantLib date for January 1st of the year
        start_date = ql.Date(1, 1, year)
        # Create a QuantLib date for December 31st of the year
        end_date = ql.Date(31, 12, year)

        # Iterate through all dates in the year
        current_date = start_date
        while current_date <= end_date:
            # Check if the date is a holiday
            if not ql_calendar.isBusinessDay(current_date):
                # Convert QuantLib date to Python date
                py_date = date(
                    current_date.year(), current_date.month(), current_date.dayOfMonth()
                )
                # Only add if it's not a weekend (to match PRETORIAN's behavior)
                weekday = py_date.weekday()
                if weekday < 5:  # 0-4 are Monday to Friday
                    holidays.append(py_date)
            current_date += 1

        return holidays

    def _get_pretorian_holidays(self, calendar_name, year):
        """Get holidays for a specific year from PRETORIAN"""
        # Get holidays directly using the holidays_list function
        pretorian_holidays = holidayGenerators.holidays_list(calendar_name, year, year)

        holidays = []

        # Convert PRETORIAN datetimes to Python dates
        # Only include weekdays (Monday-Friday)
        for holiday in pretorian_holidays:
            dt = yearMonthDay(holiday)
            py_date = date(dt.Year(), dt.Month(), dt.Day())
            # Only add if it's not a weekend
            weekday = py_date.weekday()
            if weekday < 5:  # 0-4 are Monday to Friday
                holidays.append(py_date)

        return holidays

    def _compare_holidays(self, calendar_name, year):
        """Compare holidays between QuantLib and PRETORIAN for a specific year"""
        if not QUANTLIB_AVAILABLE:
            return [], []

        ql_holidays = self._get_quantlib_holidays(calendar_name, year)
        pretorian_holidays = self._get_pretorian_holidays(calendar_name, year)

        # Find holidays in QuantLib but not in PRETORIAN
        missing_in_pretorian = [h for h in ql_holidays if h not in pretorian_holidays]

        # Find holidays in PRETORIAN but not in QuantLib
        extra_in_pretorian = [h for h in pretorian_holidays if h not in ql_holidays]

        return missing_in_pretorian, extra_in_pretorian

    def _compare_business_days(self, pretorian_calendar_name, from_date, to_date):
        """Compare business day calculations between QuantLib and PRETORIAN"""
        if not QUANTLIB_AVAILABLE:
            return 0, 0

        # Map PRETORIAN calendar name to QuantLib calendar name

        quantlib_calendar_name = pretorian_to_quantlib.get(
            pretorian_calendar_name, pretorian_calendar_name
        )

        if quantlib_calendar_name not in self.calendar_map:
            self.fail(
                f"Calendar {pretorian_calendar_name} (QuantLib: {quantlib_calendar_name}) not mapped to QuantLib"
            )

        # Get QuantLib calendar
        ql_calendar = self.calendar_map[quantlib_calendar_name]

        # Convert Python dates to QuantLib dates
        ql_from_date = ql.Date(from_date.day, from_date.month, from_date.year)
        ql_to_date = ql.Date(to_date.day, to_date.month, to_date.year)

        # Calculate business days in QuantLib
        ql_business_days = 0
        current_date = ql_from_date
        while current_date <= ql_to_date:
            if ql_calendar.isBusinessDay(current_date):
                ql_business_days += 1
            current_date += 1

        # Get PRETORIAN calendar
        pretorian_calendar = holidayGenerators.create_calendar(
            pretorian_calendar_name, from_date.year, to_date.year
        )

        # Convert Python dates to PRETORIAN dates
        pretorian_from_date = yearMonthDay(
            from_date.year, from_date.month, from_date.day
        ).to_datetime()
        pretorian_to_date = yearMonthDay(
            to_date.year, to_date.month, to_date.day
        ).to_datetime()

        # Calculate business days in PRETORIAN
        pretorian_business_days = 0
        current_date = pretorian_from_date
        while current_date <= pretorian_to_date:
            if pretorian_calendar.is_business_day(current_date):
                pretorian_business_days += 1
            current_date += 1

        return ql_business_days, pretorian_business_days

    def _compare_holidays_extended_range(self, calendar_name, years_range):
        """Compare holidays between QuantLib and PRETORIAN for an extended range of years"""
        if not QUANTLIB_AVAILABLE:
            return {}

        # Dictionary to store discrepancies by year
        discrepancies_by_year = {}

        # Process each year in the range
        for year in years_range:
            missing, extra = self._compare_holidays(calendar_name, year)

            # Only store years with discrepancies
            if missing or extra:
                discrepancies_by_year[year] = {"missing": missing, "extra": extra}

        return discrepancies_by_year

    def testQuantLibComparison(self):
        """Compare PRETORIAN holiday calendars with QuantLib"""
        if not QUANTLIB_AVAILABLE:
            print("QuantLib not available. Skipping comparison test.")
            return

        # Only test calendars that exist in both PRETORIAN and QuantLib
        calendars_to_test = [
            pretorian_name
            for pretorian_name, quantlib_name in pretorian_to_quantlib.items()
            if quantlib_name in self.calendar_map
        ]

        # First, compare holidays over the extended range (2000-2070)
        has_any_discrepancies = False
        calendars_with_discrepancies = []

        # First pass: collect all calendars with discrepancies
        for calendar_name in calendars_to_test:
            discrepancies = self._compare_holidays_extended_range(
                calendar_name, self.extended_years_range
            )
            if discrepancies:
                has_any_discrepancies = True
                calendars_with_discrepancies.append((calendar_name, discrepancies))

        # Only print header if we found any discrepancies
        if has_any_discrepancies:
            print(
                "\nComparing holidays between QuantLib and PRETORIAN for years 2000-2070..."
            )

            # Second pass: print details for calendars with discrepancies
            for calendar_name, discrepancies in calendars_with_discrepancies:
                print(f"\nDiscrepancies found for {calendar_name} calendar:")

                # Group by decade for more manageable output
                decades = {}
                for year, data in discrepancies.items():
                    decade = (year // 10) * 10
                    if decade not in decades:
                        decades[decade] = {"years": 0, "missing": 0, "extra": 0}

                    decades[decade]["years"] += 1
                    decades[decade]["missing"] += len(data["missing"])
                    decades[decade]["extra"] += len(data["extra"])

                # Print summary by decade
                print(f"  Summary by decade:")
                for decade, stats in sorted(decades.items()):
                    print(
                        f"    {decade}s: {stats['years']} years with discrepancies, "
                        f"{stats['missing']} holidays missing in PRETORIAN, "
                        f"{stats['extra']} extra holidays in PRETORIAN"
                    )

                # Print detailed information for a few sample years with discrepancies
                sample_years = (
                    sorted(discrepancies.keys())[:5]
                    if len(discrepancies) > 5
                    else sorted(discrepancies.keys())
                )
                print(f"\n  Detailed discrepancies for sample years:")
                for year in sample_years:
                    missing = discrepancies[year]["missing"]
                    extra = discrepancies[year]["extra"]

                    print(
                        f"    Year {year}: {len(missing)} missing, {len(extra)} extra"
                    )
                    if missing:
                        print(f"      Holidays in QuantLib but missing in PRETORIAN:")
                        for holiday in sorted(missing):
                            print(
                                f"        - {holiday.strftime('%Y-%m-%d')} ({holiday.strftime('%A')})"
                            )
                    if extra:
                        print(f"      Holidays in PRETORIAN but not in QuantLib:")
                        for holiday in sorted(extra):
                            print(
                                f"        - {holiday.strftime('%Y-%m-%d')} ({holiday.strftime('%A')})"
                            )
        # No need to print anything if there are no discrepancies

        # Now perform the regular comparison for the standard test years
        for calendar_name in calendars_to_test:
            has_differences = False

            for year in self.years_to_test:
                missing, extra = self._compare_holidays(calendar_name, year)

                # Only print information if there are discrepancies
                if missing or extra:
                    if not has_differences:
                        # Print header only once when we find the first difference
                        print(
                            f"\nTesting {calendar_name} calendar against QuantLib for standard test years:"
                        )
                        has_differences = True

                    print(f"  Discrepancies for {calendar_name} in {year}:")
                    if missing:
                        print(
                            f"    Holidays in QuantLib but missing in PRETORIAN: {missing}"
                        )
                    if extra:
                        print(f"    Holidays in PRETORIAN but not in QuantLib: {extra}")
                    print(
                        f"  Compared {calendar_name} holidays for {year}: {len(missing)} missing, {len(extra)} extra"
                    )

                # Optional: Assert that there are no major discrepancies
                # We allow a small number of differences due to different holiday definitions
                total_discrepancies = len(missing) + len(extra)
                if total_discrepancies >= 5:
                    detailed_error = f"\nToo many discrepancies ({total_discrepancies}) between PRETORIAN and QuantLib for {calendar_name} in {year}:\n"
                    if missing:
                        detailed_error += f"  Holidays in QuantLib but missing in PRETORIAN ({len(missing)}):\n"
                        for holiday in sorted(missing):
                            detailed_error += f"    - {holiday.strftime('%Y-%m-%d')} ({holiday.strftime('%A')})\n"
                    if extra:
                        detailed_error += f"  Holidays in PRETORIAN but not in QuantLib ({len(extra)}):\n"
                        for holiday in sorted(extra):
                            detailed_error += f"    - {holiday.strftime('%Y-%m-%d')} ({holiday.strftime('%A')})\n"
                    detailed_error += "\nThis could indicate a difference in holiday definitions between the two libraries."
                    self.assertTrue(False, detailed_error)

        # Test merging calendars
        if "US_NYSE" in self.calendar_map and "UK" in self.calendar_map:
            # Create individual PRETORIAN calendars
            us_calendar = holidayGenerators.create_calendar("NYSE", 2023, 2023)
            uk_calendar = holidayGenerators.create_calendar("LDN", 2023, 2023)

            # Create merged PRETORIAN calendar
            pretorian_merged = calendar(us_calendar, uk_calendar)

            # Create merged QuantLib calendar
            ql_us = self.calendar_map["US_NYSE"]
            ql_uk = self.calendar_map["UK"]
            ql_merged = ql.JointCalendar(ql_us, ql_uk)

            # Compare a few key dates
            test_dates = [
                date(2023, 1, 2),  # New Year's Day observed
                date(2023, 5, 29),  # Memorial Day (US) and Spring Bank Holiday (UK)
                date(2023, 7, 4),  # Independence Day (US)
                date(2023, 8, 28),  # Summer Bank Holiday (UK)
                date(2023, 12, 25),  # Christmas
                date(2023, 12, 26),  # Boxing Day (UK)
            ]

            has_differences = False

            for test_date in test_dates:
                # Convert to QuantLib date
                ql_date = ql.Date(test_date.day, test_date.month, test_date.year)
                # Convert to PRETORIAN date
                pretorian_date = yearMonthDay(
                    test_date.year, test_date.month, test_date.day
                ).to_datetime()

                # Check if it's a business day in both calendars
                ql_is_business = ql_merged.isBusinessDay(ql_date)
                pretorian_is_business = pretorian_merged.is_business_day(pretorian_date)

                # Only print if there's a difference
                if ql_is_business != pretorian_is_business:
                    if not has_differences:
                        # Print header only once when we find the first difference
                        print(
                            "\nTesting merged NYSE and UK calendars against QuantLib:"
                        )
                        has_differences = True

                    print(
                        f"  {test_date}: QuantLib: {'business day' if ql_is_business else 'holiday'}, "
                        + f"PRETORIAN: {'business day' if pretorian_is_business else 'holiday'}"
                    )

                # They should match
                if ql_is_business != pretorian_is_business:
                    # Get individual calendar results for better diagnostics
                    ql_us_is_business = ql_us.isBusinessDay(ql_date)
                    ql_uk_is_business = ql_uk.isBusinessDay(ql_date)
                    pretorian_us_is_business = us_calendar.is_business_day(
                        pretorian_date
                    )
                    pretorian_uk_is_business = uk_calendar.is_business_day(
                        pretorian_date
                    )

                    detailed_error = f"\nMerged calendars differ for {test_date} ({test_date.strftime('%A')}):\n"
                    detailed_error += f"  QuantLib merged calendar: {'business day' if ql_is_business else 'holiday'}\n"
                    detailed_error += f"  PRETORIAN merged calendar: {'business day' if pretorian_is_business else 'holiday'}\n\n"
                    detailed_error += "Individual calendar results:\n"
                    detailed_error += f"  QuantLib US_NYSE: {'business day' if ql_us_is_business else 'holiday'}\n"
                    detailed_error += f"  QuantLib UK: {'business day' if ql_uk_is_business else 'holiday'}\n"
                    detailed_error += f"  PRETORIAN NYSE: {'business day' if pretorian_us_is_business else 'holiday'}\n"
                    detailed_error += f"  PRETORIAN UK: {'business day' if pretorian_uk_is_business else 'holiday'}\n\n"
                    detailed_error += "This could indicate a difference in how calendars are merged between the two libraries."
                    self.assertEqual(
                        ql_is_business, pretorian_is_business, detailed_error
                    )

    def _compare_add_business_days(
        self, pretorian_calendar_name, start_date, days_to_add
    ):
        """Compare add_business_days functionality between QuantLib and PRETORIAN"""
        if not QUANTLIB_AVAILABLE:
            return None, None

        quantlib_calendar_name = pretorian_to_quantlib.get(
            pretorian_calendar_name, pretorian_calendar_name
        )

        if quantlib_calendar_name not in self.calendar_map:
            self.fail(
                f"Calendar {pretorian_calendar_name} (QuantLib: {quantlib_calendar_name}) not mapped to QuantLib"
            )

        # Get QuantLib calendar
        ql_calendar = self.calendar_map[quantlib_calendar_name]

        # Convert Python date to QuantLib date
        ql_start_date = ql.Date(start_date.day, start_date.month, start_date.year)

        # Calculate result date in QuantLib
        ql_result_date = ql_start_date
        days_remaining = abs(days_to_add)
        direction = 1 if days_to_add >= 0 else -1

        while days_remaining > 0:
            ql_result_date += direction
            if ql_calendar.isBusinessDay(ql_result_date):
                days_remaining -= 1

        # Convert QuantLib result to Python date
        ql_result = date(
            ql_result_date.year(), ql_result_date.month(), ql_result_date.dayOfMonth()
        )

        # Get PRETORIAN calendar
        pretorian_calendar = holidayGenerators.create_calendar(
            pretorian_calendar_name, start_date.year - 1, start_date.year + 1
        )

        # Convert Python date to PRETORIAN date
        pretorian_start_date = yearMonthDay(
            start_date.year, start_date.month, start_date.day
        ).to_datetime()

        # Calculate result date in PRETORIAN
        pretorian_result_date = pretorian_calendar.add_business_days(
            pretorian_start_date, days_to_add
        )

        # Convert PRETORIAN result to Python date
        dt = yearMonthDay(pretorian_result_date)
        pretorian_result = date(dt.Year(), dt.Month(), dt.Day())

        return ql_result, pretorian_result

    def testBusinessDayComparison(self):
        """Compare business day calculations between PRETORIAN and QuantLib"""
        if not QUANTLIB_AVAILABLE:
            print("QuantLib not available. Skipping business day comparison test.")
            return

        # Only test calendars that exist in both PRETORIAN and QuantLib
        calendars_to_test = [
            pretorian_name
            for pretorian_name, quantlib_name in pretorian_to_quantlib.items()
            if quantlib_name in self.calendar_map
        ]

        # Test periods
        test_periods = [
            (date(2023, 1, 1), date(2023, 12, 31)),  # Full year
            (date(2023, 1, 1), date(2023, 3, 31)),  # Q1
            (date(2023, 4, 1), date(2023, 6, 30)),  # Q2
            (date(2023, 7, 1), date(2023, 9, 30)),  # Q3
            (date(2023, 10, 1), date(2023, 12, 31)),  # Q4
        ]

        for calendar_name in calendars_to_test:
            has_differences = False

            for from_date, to_date in test_periods:
                ql_days, pretorian_days = self._compare_business_days(
                    calendar_name, from_date, to_date
                )
                diff = ql_days - pretorian_days

                # Only print if there's a difference
                if diff != 0:
                    if not has_differences:
                        # Print header only once when we find the first difference
                        print(
                            f"\nComparing business days for {calendar_name} calendar:"
                        )
                        has_differences = True

                    period_name = (
                        "Full Year"
                        if (to_date - from_date).days > 300
                        else f"Q{(from_date.month-1)//3+1}"
                    )
                    print(
                        f"  {period_name} 2023: QuantLib: {ql_days}, PRETORIAN: {pretorian_days}, Diff: {diff}"
                    )

                # Assert that the difference is small
                diff = abs(ql_days - pretorian_days)
                if diff > 2:
                    # Get more details about the period
                    detailed_error = f"\nToo large difference ({diff} days) in business day count for {calendar_name} in {period_name} 2023:\n"
                    detailed_error += f"  Period: {from_date} to {to_date}\n"
                    detailed_error += f"  QuantLib business days: {ql_days}\n"
                    detailed_error += f"  PRETORIAN business days: {pretorian_days}\n\n"

                    # Find specific dates where the calendars disagree
                    ql_calendar = self.calendar_map[
                        pretorian_to_quantlib[calendar_name]
                    ]
                    pretorian_calendar = holidayGenerators.create_calendar(
                        calendar_name, from_date.year, to_date.year
                    )

                    # Sample a few dates in the period to find discrepancies
                    disagreements = []
                    current = from_date
                    while current <= to_date and len(disagreements) < 5:
                        ql_date = ql.Date(current.day, current.month, current.year)
                        pretorian_date = yearMonthDay(
                            current.year, current.month, current.day
                        ).to_datetime()

                        ql_is_business = ql_calendar.isBusinessDay(ql_date)
                        pretorian_is_business = pretorian_calendar.is_business_day(
                            pretorian_date
                        )

                        if ql_is_business != pretorian_is_business:
                            disagreements.append(
                                (current, ql_is_business, pretorian_is_business)
                            )

                        # Move to next date
                        current = current + timedelta(
                            days=max(1, (to_date - from_date).days // 20)
                        )

                    if disagreements:
                        detailed_error += "Sample dates where calendars disagree:\n"
                        for date_info, ql_result, pretorian_result in disagreements:
                            detailed_error += f"  {date_info.strftime('%Y-%m-%d')} ({date_info.strftime('%A')}): "
                            detailed_error += f"QuantLib: {'business day' if ql_result else 'holiday'}, "
                            detailed_error += f"PRETORIAN: {'business day' if pretorian_result else 'holiday'}\n"

                    detailed_error += "\nThis could indicate differences in holiday definitions or weekend handling."
                    self.assertTrue(False, detailed_error)

    def testAddBusinessDaysComparison(self):
        """Compare add_business_days functionality between PRETORIAN and QuantLib"""
        if not QUANTLIB_AVAILABLE:
            print("QuantLib not available. Skipping add_business_days comparison test.")
            return
        # Only test calendars that exist in both PRETORIAN and QuantLib
        calendars_to_test = [
            pretorian_name
            for pretorian_name, quantlib_name in pretorian_to_quantlib.items()
            if quantlib_name in self.calendar_map
        ]

        # Test dates
        test_dates = [
            date(2023, 1, 15),  # Middle of January
            date(2023, 4, 1),  # Start of Q2
            date(2023, 7, 3),  # Around Independence Day
            date(2023, 12, 24),  # Christmas Eve
        ]

        # Days to add
        days_to_add = [1, 5, 10, 20, -1, -5, -10, -20]

        for calendar_name in calendars_to_test:
            has_differences = False

            for start_date in test_dates:
                for days in days_to_add:
                    ql_result, pretorian_result = self._compare_add_business_days(
                        calendar_name, start_date, days
                    )

                    # Calculate difference in days
                    diff_days = abs((ql_result - pretorian_result).days)

                    if diff_days != 0:
                        if not has_differences:
                            # Print header only once when we find the first difference
                            print(
                                f"\nComparing add_business_days for {calendar_name} calendar:"
                            )
                            has_differences = True

                        print(f"  From {start_date}, adding {days} business days:")
                        print(
                            f"    QuantLib: {ql_result}, PRETORIAN: {pretorian_result}, Diff: {diff_days} days"
                        )

                    # Assert that the results are the same or very close
                    if diff_days > 1:
                        # Get more details about the discrepancy
                        detailed_error = f"\nDifferent results when adding {days} business days to {start_date} in {calendar_name} calendar:\n"
                        detailed_error += f"  QuantLib result: {ql_result} ({ql_result.strftime('%A')})\n"
                        detailed_error += f"  PRETORIAN result: {pretorian_result} ({pretorian_result.strftime('%A')})\n"
                        detailed_error += f"  Difference: {diff_days} days\n\n"

                        # Analyze the path taken by each implementation
                        detailed_error += "Analysis of business day calculation path:\n"

                        # Get calendars
                        ql_calendar = self.calendar_map[
                            pretorian_to_quantlib[calendar_name]
                        ]
                        pretorian_calendar = holidayGenerators.create_calendar(
                            calendar_name, start_date.year, start_date.year + 1
                        )

                        # Trace the path for QuantLib
                        detailed_error += "  QuantLib path:\n"
                        current_date = ql.Date(
                            start_date.day, start_date.month, start_date.year
                        )
                        days_remaining = abs(days)
                        direction = 1 if days >= 0 else -1
                        path = []

                        while (
                            days_remaining > 0 and len(path) < 10
                        ):  # Limit to 10 steps for brevity
                            current_date += direction
                            is_business = ql_calendar.isBusinessDay(current_date)
                            path.append(
                                (
                                    date(
                                        current_date.year(),
                                        current_date.month(),
                                        current_date.dayOfMonth(),
                                    ),
                                    is_business,
                                )
                            )
                            if is_business:
                                days_remaining -= 1

                        for i, (d, is_business) in enumerate(path):
                            detailed_error += f"    Step {i+1}: {d.strftime('%Y-%m-%d')} ({d.strftime('%A')}): "
                            detailed_error += (
                                f"{'business day' if is_business else 'holiday'}\n"
                            )

                        # Trace the path for PRETORIAN
                        detailed_error += "\n  PRETORIAN path:\n"
                        current_date = yearMonthDay(
                            start_date.year, start_date.month, start_date.day
                        ).to_datetime()
                        days_remaining = abs(days)
                        path = []

                        while (
                            days_remaining > 0 and len(path) < 10
                        ):  # Limit to 10 steps for brevity
                            current_date += direction
                            dt = yearMonthDay(current_date)
                            d = date(dt.Year(), dt.Month(), dt.Day())
                            is_business = pretorian_calendar.is_business_day(
                                current_date
                            )
                            path.append((d, is_business))
                            if is_business:
                                days_remaining -= 1

                        for i, (d, is_business) in enumerate(path):
                            detailed_error += f"    Step {i+1}: {d.strftime('%Y-%m-%d')} ({d.strftime('%A')}): "
                            detailed_error += (
                                f"{'business day' if is_business else 'holiday'}\n"
                            )

                        detailed_error += "\nThis could indicate differences in holiday definitions or weekend handling."
                        self.assertTrue(False, detailed_error)


if __name__ == "__main__":
    Testing.main([(TestHolidayGeneration, "test")])
