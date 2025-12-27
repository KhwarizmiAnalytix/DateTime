from datetime import date

from quarismamodules.test import Testing
from quarismamodules.Date import yearMonthDay


class TestDatetimeHelper(Testing.quarismaTest):
    def testDatetimeIsostring(self):
        today_time = date.today()
        python_str = today_time.strftime("%Y-%m-%d")
        d = yearMonthDay(python_str)
        quarisma_str = d.to_string()
        self.assertEqual(quarisma_str, python_str)


if __name__ == "__main__":
    Testing.main([(TestDatetimeHelper, "test")])
