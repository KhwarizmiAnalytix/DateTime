from datetime import date

from datetimemodules.test import Testing
from datetimemodules.Date import yearMonthDay


class TestDatetimeHelper(Testing.datetimeTest):
    def testDatetimeIsostring(self):
        today_time = date.today()
        python_str = today_time.strftime("%Y-%m-%d")
        d = yearMonthDay(python_str)
        datetime_str = d.to_string()
        self.assertEqual(datetime_str, python_str)


if __name__ == "__main__":
    Testing.main([(TestDatetimeHelper, "test")])
