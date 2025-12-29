#include "common/pointer.h"
#include "common/wrapping_hints.h"
#include "date/datetime.h"
#include "date/month_day_year.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST_VOID(MonthDayYearTest, ConstructorFromDatetime)
{
    datetime       dt(43831.5);  // Corresponds to 2020-01-01 12:00:00
    month_day_year mdy(dt);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

QUARISMATEST_VOID(MonthDayYearTest, ConstructorFromInts)
{
    month_day_year mdy(2020, 1, 1);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

QUARISMATEST_VOID(MonthDayYearTest, ConstructorFromString)
{
    month_day_year mdy("2020-01-01T12:00:00.000");

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

QUARISMATEST_VOID(MonthDayYearTest, Normalize)
{
    month_day_year mdy(2020, 15, 1);
    mdy.normalize();

    EXPECT_EQ(mdy.year, 2021);
    EXPECT_EQ(mdy.month, 3);
    EXPECT_EQ(mdy.day, 1);
}

QUARISMATEST_VOID(MonthDayYearTest, ToDatetime)
{
    month_day_year mdy(2020, 1, 1);
    auto           dt = mdy.to_datetime();

    EXPECT_DOUBLE_EQ(dt.as_float(), 43831.0);  // Corresponds to 2020-01-01 12:00:00
}

QUARISMATEST_VOID(MonthDayYearTest, WeekDay)
{
    month_day_year mdy(2020, 1, 1);
    auto           wd = mdy.week_day();

    EXPECT_EQ(wd, week_day_type::WEDNESDAY);
}

QUARISMATEST_VOID(MonthDayYearTest, IsWeekend)
{
    month_day_year mdy(2020, 1, 4);  // Saturday
    EXPECT_TRUE(mdy.to_datetime().is_weekend());

    mdy = month_day_year(2020, 1, 5);  // Sunday
    EXPECT_TRUE(mdy.to_datetime().is_weekend());

    mdy = month_day_year(2020, 1, 6);  // Monday
    EXPECT_FALSE(mdy.to_datetime().is_weekend());
}

QUARISMATEST_VOID(MonthDayYearTest, MoveToEndOfMonth)
{
    month_day_year mdy(2020, 2, 10);
    mdy = mdy.end_of_month(false);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 2);
    EXPECT_EQ(mdy.day, 29);  // Leap year
}

QUARISMATEST_VOID(MonthDayYearTest, NthWeekDayOfMonth)
{
    month_day_year mdy(2020, 1, 1);
    mdy = mdy.nth_week_day_of_month(3, week_day_type::FRIDAY);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 17);  // Third Friday

    mdy = mdy.nth_week_day_of_month(-3, week_day_type::FRIDAY);
    EXPECT_EQ(mdy.year, 2019);
    EXPECT_EQ(mdy.month, 12);
    EXPECT_EQ(mdy.day, 13);  // -Third Friday
}

QUARISMATEST_VOID(MonthDayYearTest, LastWeekDayOfMonth)
{
    month_day_year mdy(2020, 1, 1);
    mdy = mdy.last_week_day_of_month(week_day_type::FRIDAY);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 31);  // Last Friday
}

QUARISMATEST_VOID(MonthDayYearTest, MoveToFirstOfMonth)
{
    month_day_year mdy(2020, 1, 15);
    mdy = mdy.first_day_of_month();

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

QUARISMATEST_VOID(MonthDayYearTest, IsEndOfMonth)
{
    month_day_year mdy(2020, 1, 31);
    EXPECT_TRUE(mdy.is_end_of_month());

    mdy = month_day_year(2020, 1, 30);
    EXPECT_FALSE(mdy.is_end_of_month());
}

QUARISMATEST_VOID(MonthDayYearTest, DaysInMonth)
{
    month_day_year mdy(2020, 2, 1);
    EXPECT_EQ(mdy.month_length(false), 29);  // Leap year

    mdy = month_day_year(2020, 2, 1);
    EXPECT_EQ(mdy.month_length(true), 28);  // Leap year

    mdy = month_day_year(2019, 2, 1);
    EXPECT_EQ(mdy.month_length(false), 28);  // Non-leap year
}

QUARISMATEST_VOID(MonthDayYearTest, WholeMonthsBetween)
{
    month_day_year mdy1(2020, 1, 15);
    month_day_year mdy2(2021, 1, 14);

    EXPECT_EQ(mdy1.whole_months_between(mdy2), 11);
    EXPECT_EQ(mdy2.whole_months_between(mdy1), -11);
}

QUARISMATEST_VOID(MonthDayYearTest, ToString)
{
    month_day_year mdy(2020, 1, 1);
    EXPECT_EQ(mdy.to_string(iso_type::ISO8601_DATE), "2020-01-01");
    /*EXPECT_EQ(mdy.to_string(iso_type::ISO8601_DATETIME_MILLIS), "2020-01-01T12:00:00.123");
    EXPECT_EQ(mdy.to_string(iso_type::ISO8601_DATETIME), "2020-01-01T12:00:00");
    EXPECT_EQ(mdy.to_string(iso_type::ISO8601_TIME_MILLIS), "12:00:00.123");
    EXPECT_EQ(mdy.to_string(iso_type::ISO8601_TIME), "12:00:00");
    EXPECT_EQ(mdy.to_string("%Y-%m-%d %H:%mi:%S"), "2020-01-01 12:00:00");
    EXPECT_EQ(mdy.to_string("%y-%M-%d %h:%Mi:%s"), "2020-01-01 12:00:00");
    EXPECT_EQ(mdy.to_string("%Y-%M-%D %H:%mi:%S"), "2020-01-01 12:00:00");
    EXPECT_EQ(mdy.to_string("%y-%m-%d %h:%mi:%s"), "2020-01-01 12:00:00");*/
}

QUARISMATEST_VOID(MonthDayYearTest, IsDate)
{
    // Valid date formats
    EXPECT_TRUE(datetime_helper::is_date("2020-01-01"));
    EXPECT_TRUE(datetime_helper::is_date("2020-01-01T12:00:00"));
    EXPECT_TRUE(datetime_helper::is_date("2020-01-01T12:00:00.123"));

    // Invalid date formats
    EXPECT_FALSE(datetime_helper::is_date("01-01-2020"));                // Wrong format
    EXPECT_FALSE(datetime_helper::is_date("2020/01/01"));                // Wrong delimiter
    EXPECT_FALSE(datetime_helper::is_date("2020-1-1"));                  // Missing leading zeros
    EXPECT_FALSE(datetime_helper::is_date("2020-13-01"));                // Invalid month
    EXPECT_FALSE(datetime_helper::is_date("2020-00-01"));                // Invalid month
    EXPECT_FALSE(datetime_helper::is_date("2020-01-32"));                // Invalid day
    EXPECT_FALSE(datetime_helper::is_date("2020-01-00"));                // Invalid day
    EXPECT_FALSE(datetime_helper::is_date("2020-01-01T25:00:00"));       // Invalid hour
    EXPECT_FALSE(datetime_helper::is_date("2020-01-01T12:60:00"));       // Invalid minute
    EXPECT_FALSE(datetime_helper::is_date("2020-01-01T12:00:60"));       // Invalid second
    EXPECT_FALSE(datetime_helper::is_date("2020-01-01T12:00:00.1234"));  // Invalid milliseconds
}

QUARISMATEST_VOID(MonthDayYearTest, IsLeapYear)
{
    EXPECT_TRUE(datetime_helper::is_leap_year(2020));
    EXPECT_FALSE(datetime_helper::is_leap_year(2019));
}

QUARISMATEST_VOID(MonthDayYearTest, MonthLength)
{
    EXPECT_EQ(datetime_helper::month_length(2, true), 29);
    EXPECT_EQ(datetime_helper::month_length(2, false), 28);
    EXPECT_EQ(datetime_helper::month_length(1, false), 31);
}

QUARISMATEST_VOID(MonthDayYearTest, NextWeekendDaysEnum)
{
    EXPECT_EQ(datetime_helper::next_weekend_days(week_day_type::MONDAY, true), 5);
    EXPECT_EQ(datetime_helper::next_weekend_days(week_day_type::MONDAY, false), -1);
}

QUARISMATEST_VOID(MonthDayYearTest, NextBusinessDaysEnum)
{
    auto business_days = datetime_helper::next_business_days(week_day_type::MONDAY);

    std::array<int, 5> expected_days = {0, 1, 2, 3, 4};

    EXPECT_EQ(business_days, expected_days);
}

QUARISMATEST_VOID(MonthDayYearTest, NearestIMMDate)
{
    datetime start_date(44204);  // Some Excel date
    datetime imm_date =
        datetime_helper::nearst_imm_dates(start_date, 3, quarisma::week_day_type::WEDNESDAY, 1, true);

    EXPECT_NEAR(imm_date.as_float(), 44167, 1e-6);  // Nearest IMM date
}

QUARISMATEST_VOID(MonthDayYearTest, NextIMMDate)
{
    datetime start_date(44204);  // Some Excel date
    datetime imm_date =
        datetime_helper::next_imm_date(start_date, 3, quarisma::week_day_type::WEDNESDAY, 1, true);

    EXPECT_NEAR(imm_date.as_float(), 44258, 1e-6);  // Next IMM date
}

QUARISMATEST_VOID(MonthDayYearTest, CreditIMMDate)
{
    datetime start_date(44204);  // Some Excel date
    datetime credit_imm_date = datetime_helper::credit_imm_date(start_date, 3, 20);

    EXPECT_NEAR(credit_imm_date.as_float(), 44275, 1e-6);  // Credit IMM date
}

QUARISMATEST_VOID(MonthDayYearTest, OnOrBeforeWeekday)
{
    month_day_year mdy(2023, 8, 15);  // Tuesday
    month_day_year result = mdy.on_or_before_weekday(10, quarisma::week_day_type::MONDAY);

    EXPECT_EQ(result.day, 07);
}

QUARISMATEST_VOID(MonthDayYearTest, OnOrAfterWeekday)
{
    month_day_year mdy(2023, 8, 8);  // Tuesday
    month_day_year result = mdy.on_or_after_weekday(10, quarisma::week_day_type::WEDNESDAY);

    EXPECT_EQ(result.day, 16);  // Wednesday is 1 day after Tuesday
}

QUARISMATEST(Util, MonthDayYear)
{
    QUARISMATEST_CALL(MonthDayYearTest, ConstructorFromDatetime)
    QUARISMATEST_CALL(MonthDayYearTest, ConstructorFromInts)
    QUARISMATEST_CALL(MonthDayYearTest, ConstructorFromString)
    QUARISMATEST_CALL(MonthDayYearTest, Normalize)
    QUARISMATEST_CALL(MonthDayYearTest, ToDatetime)
    QUARISMATEST_CALL(MonthDayYearTest, WeekDay)
    QUARISMATEST_CALL(MonthDayYearTest, IsWeekend)
    QUARISMATEST_CALL(MonthDayYearTest, MoveToEndOfMonth)
    QUARISMATEST_CALL(MonthDayYearTest, NthWeekDayOfMonth)
    QUARISMATEST_CALL(MonthDayYearTest, LastWeekDayOfMonth)
    QUARISMATEST_CALL(MonthDayYearTest, MoveToFirstOfMonth)
    QUARISMATEST_CALL(MonthDayYearTest, IsEndOfMonth)
    QUARISMATEST_CALL(MonthDayYearTest, DaysInMonth)
    QUARISMATEST_CALL(MonthDayYearTest, WholeMonthsBetween)
    QUARISMATEST_CALL(MonthDayYearTest, ToString)
    QUARISMATEST_CALL(MonthDayYearTest, IsDate)
    QUARISMATEST_CALL(MonthDayYearTest, IsLeapYear)
    QUARISMATEST_CALL(MonthDayYearTest, MonthLength)
    QUARISMATEST_CALL(MonthDayYearTest, NextWeekendDaysEnum)
    QUARISMATEST_CALL(MonthDayYearTest, NextBusinessDaysEnum)
    QUARISMATEST_CALL(MonthDayYearTest, NearestIMMDate)
    QUARISMATEST_CALL(MonthDayYearTest, NextIMMDate)
    QUARISMATEST_CALL(MonthDayYearTest, OnOrBeforeWeekday)
    QUARISMATEST_CALL(MonthDayYearTest, OnOrAfterWeekday)
    QUARISMATEST_CALL(MonthDayYearTest, CreditIMMDate)
    END_TEST();
}
