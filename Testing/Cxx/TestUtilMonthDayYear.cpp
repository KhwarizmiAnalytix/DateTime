#include "datetime.h"
#include "month_day_year.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromDatetime)
{
    ::datetime::datetime       dt(43831.5);  // Corresponds to 2020-01-01 12:00:00
    month_day_year mdy(dt);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromInts)
{
    month_day_year mdy(2020, 1, 1);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromString)
{
    month_day_year mdy("2020-01-01T12:00:00.000");

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, Normalize)
{
    month_day_year mdy(2020, 15, 1);
    mdy.normalize();

    EXPECT_EQ(mdy.year, 2021);
    EXPECT_EQ(mdy.month, 3);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ToDatetime)
{
    month_day_year mdy(2020, 1, 1);
    auto           dt = mdy.to_datetime();

    EXPECT_DOUBLE_EQ(dt.as_float(), 43831.0);  // Corresponds to 2020-01-01 12:00:00
}

DATETIMETEST_VOID(UtilMonthDayYearTest, WeekDay)
{
    month_day_year mdy(2020, 1, 1);
    auto           wd = mdy.week_day();

    EXPECT_EQ(wd, week_day_type::WEDNESDAY);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, IsWeekend)
{
    month_day_year mdy(2020, 1, 4);  // Saturday
    EXPECT_TRUE(mdy.to_datetime().is_weekend());

    mdy = month_day_year(2020, 1, 5);  // Sunday
    EXPECT_TRUE(mdy.to_datetime().is_weekend());

    mdy = month_day_year(2020, 1, 6);  // Monday
    EXPECT_FALSE(mdy.to_datetime().is_weekend());
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MoveToEndOfMonth)
{
    month_day_year mdy(2020, 2, 10);
    mdy = mdy.end_of_month(false);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 2);
    EXPECT_EQ(mdy.day, 29);  // Leap year
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NthWeekDayOfMonth)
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

DATETIMETEST_VOID(UtilMonthDayYearTest, LastWeekDayOfMonth)
{
    month_day_year mdy(2020, 1, 1);
    mdy = mdy.last_week_day_of_month(week_day_type::FRIDAY);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 31);  // Last Friday
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MoveToFirstOfMonth)
{
    month_day_year mdy(2020, 1, 15);
    mdy = mdy.first_day_of_month();

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, IsEndOfMonth)
{
    month_day_year mdy(2020, 1, 31);
    EXPECT_TRUE(mdy.is_end_of_month());

    mdy = month_day_year(2020, 1, 30);
    EXPECT_FALSE(mdy.is_end_of_month());
}

DATETIMETEST_VOID(UtilMonthDayYearTest, DaysInMonth)
{
    month_day_year mdy(2020, 2, 1);
    EXPECT_EQ(mdy.month_length(false), 29);  // Leap year

    mdy = month_day_year(2020, 2, 1);
    EXPECT_EQ(mdy.month_length(true), 28);  // Leap year

    mdy = month_day_year(2019, 2, 1);
    EXPECT_EQ(mdy.month_length(false), 28);  // Non-leap year
}

DATETIMETEST_VOID(UtilMonthDayYearTest, WholeMonthsBetween)
{
    month_day_year mdy1(2020, 1, 15);
    month_day_year mdy2(2021, 1, 14);

    EXPECT_EQ(mdy1.whole_months_between(mdy2), 11);
    EXPECT_EQ(mdy2.whole_months_between(mdy1), -11);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ToString)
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

DATETIMETEST_VOID(UtilMonthDayYearTest, IsDate)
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

DATETIMETEST_VOID(UtilMonthDayYearTest, IsLeapYear)
{
    EXPECT_TRUE(datetime_helper::is_leap_year(2020));
    EXPECT_FALSE(datetime_helper::is_leap_year(2019));
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MonthLength)
{
    EXPECT_EQ(datetime_helper::month_length(2, true), 29);
    EXPECT_EQ(datetime_helper::month_length(2, false), 28);
    EXPECT_EQ(datetime_helper::month_length(1, false), 31);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NextWeekendDaysEnum)
{
    EXPECT_EQ(datetime_helper::next_weekend_days(week_day_type::MONDAY, true), 5);
    EXPECT_EQ(datetime_helper::next_weekend_days(week_day_type::MONDAY, false), -1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NextBusinessDaysEnum)
{
    auto business_days = datetime_helper::next_business_days(week_day_type::MONDAY);

    std::array<int, 5> expected_days = {0, 1, 2, 3, 4};

    EXPECT_EQ(business_days, expected_days);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NearestIMMDate)
{
    ::datetime::datetime start_date(44204);  // Some Excel date
    ::datetime::datetime imm_date =
        datetime_helper::nearst_imm_dates(start_date, 3, ::datetime::week_day_type::WEDNESDAY, 1, true);

    EXPECT_NEAR(imm_date.as_float(), 44167, 1e-6);  // Nearest IMM date
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NextIMMDate)
{
    ::datetime::datetime start_date(44204);  // Some Excel date
    ::datetime::datetime imm_date =
        datetime_helper::next_imm_date(start_date, 3, ::datetime::week_day_type::WEDNESDAY, 1, true);

    EXPECT_NEAR(imm_date.as_float(), 44258, 1e-6);  // Next IMM date
}

DATETIMETEST_VOID(UtilMonthDayYearTest, CreditIMMDate)
{
    ::datetime::datetime start_date(44204);  // Some Excel date
    ::datetime::datetime credit_imm_date = datetime_helper::credit_imm_date(start_date, 3, 20);

    EXPECT_NEAR(credit_imm_date.as_float(), 44275, 1e-6);  // Credit IMM date
}

DATETIMETEST_VOID(UtilMonthDayYearTest, OnOrBeforeWeekday)
{
    month_day_year mdy(2023, 8, 15);  // Tuesday
    month_day_year result = mdy.on_or_before_weekday(10, ::datetime::week_day_type::MONDAY);

    EXPECT_EQ(result.day, 07);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, OnOrAfterWeekday)
{
    month_day_year mdy(2023, 8, 8);  // Tuesday
    month_day_year result = mdy.on_or_after_weekday(10, ::datetime::week_day_type::WEDNESDAY);

    EXPECT_EQ(result.day, 16);  // Wednesday is 1 day after Tuesday
}

DATETIMETEST(Util, MonthDayYear)
{
    DATETIMETEST_CALL(UtilMonthDayYearTest, ConstructorFromDatetime)
    DATETIMETEST_CALL(UtilMonthDayYearTest, ConstructorFromInts)
    DATETIMETEST_CALL(UtilMonthDayYearTest, ConstructorFromString)
    DATETIMETEST_CALL(UtilMonthDayYearTest, Normalize)
    DATETIMETEST_CALL(UtilMonthDayYearTest, ToDatetime)
    DATETIMETEST_CALL(UtilMonthDayYearTest, WeekDay)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsWeekend)
    DATETIMETEST_CALL(UtilMonthDayYearTest, MoveToEndOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NthWeekDayOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, LastWeekDayOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, MoveToFirstOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsEndOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, DaysInMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, WholeMonthsBetween)
    DATETIMETEST_CALL(UtilMonthDayYearTest, ToString)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsDate)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsLeapYear)
    DATETIMETEST_CALL(UtilMonthDayYearTest, MonthLength)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NextWeekendDaysEnum)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NextBusinessDaysEnum)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NearestIMMDate)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NextIMMDate)
    DATETIMETEST_CALL(UtilMonthDayYearTest, OnOrBeforeWeekday)
    DATETIMETEST_CALL(UtilMonthDayYearTest, OnOrAfterWeekday)
    DATETIMETEST_CALL(UtilMonthDayYearTest, CreditIMMDate)
    END_TEST();
}
