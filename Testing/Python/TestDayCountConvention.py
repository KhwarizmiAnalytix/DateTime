from quarismamodules.test import Testing
from quarismamodules.Util import (
    calendar,
    day_count_convention_enum,
    dayCountConvention,
)

from quarismamodules.Date import yearMonthDay, weekend_type_enum

class TestDayCountConvention(Testing.quarismaTest):
    def testDayCountConvention(self):
        holidays_dates = [
            yearMonthDay(2021, 6, 30).to_datetime(),
            yearMonthDay(2025, 6, 30).to_datetime(),
            yearMonthDay(2025, 9, 30).to_datetime(),
            yearMonthDay(2030, 6, 30).to_datetime(),
        ]
        cal = calendar(weekend_type_enum.SATURDAY_SUNDAY, holidays_dates)
        convention = dayCountConvention(day_count_convention_enum.BUS_252, cal)

        date_from = yearMonthDay(2021, 6, 30).to_datetime()
        date_to = yearMonthDay(2025, 6, 30).to_datetime()

        fract = convention.fraction(date_from, date_to)
        self.assertGreater(fract, 0)


if __name__ == "__main__":
    Testing.main([(TestDayCountConvention, "test")])
