#include "datetime.h"
#include "datetime_helper.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromDatetime)
{
    ::datetime::datetime       dt(43831.5);  // Corresponds to 2020-01-01 12:00:00
    auto mdy = ::datetime::datetime(dt).ymd();

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromInts)
{
    auto mdy = make_ymd(2020, 1, 1);

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromString)
{
    auto mdy = parse_date("2020-01-01T12:00:00.000");

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, Normalize)
{
    auto mdy = make_ymd(2020, 15, 1);

    EXPECT_EQ(year_of(mdy), 2021);
    EXPECT_EQ(month_of(mdy), 3);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ToDatetime)
{
    auto mdy = make_ymd(2020, 1, 1);
    auto           dt = ::datetime::datetime(mdy);

    EXPECT_DOUBLE_EQ(dt.as_float(), 43831.0);  // Corresponds to 2020-01-01 12:00:00
}

DATETIMETEST_VOID(UtilMonthDayYearTest, WeekDay)
{
    auto mdy = make_ymd(2020, 1, 1);
    auto           wd = ::datetime::datetime(mdy).weekday();

    EXPECT_EQ(wd, std::chrono::Wednesday);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, IsWeekend)
{
    auto mdy = make_ymd(2020, 1, 4);  // Saturday
    EXPECT_TRUE(::datetime::datetime(mdy).is_weekend());

    mdy = make_ymd(2020, 1, 5);  // Sunday
    EXPECT_TRUE(::datetime::datetime(mdy).is_weekend());

    mdy = make_ymd(2020, 1, 6);  // Monday
    EXPECT_FALSE(::datetime::datetime(mdy).is_weekend());
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MoveToEndOfMonth)
{
    auto mdy = make_ymd(2020, 2, 10);
    mdy = end_of_month(mdy, false);

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 2);
    EXPECT_EQ(day_of(mdy), 29);  // Leap year
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MoveToFirstOfMonth)
{
    auto mdy = make_ymd(2020, 1, 15);
    mdy = first_day_of_month(mdy);

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, IsEndOfMonth)
{
    auto mdy = make_ymd(2020, 1, 31);
    EXPECT_TRUE(is_end_of_month(mdy));

    mdy = make_ymd(2020, 1, 30);
    EXPECT_FALSE(is_end_of_month(mdy));
}

DATETIMETEST_VOID(UtilMonthDayYearTest, DaysInMonth)
{
    auto mdy = make_ymd(2020, 2, 1);
    EXPECT_EQ(month_length(mdy, false), 29);  // Leap year

    mdy = make_ymd(2020, 2, 1);
    EXPECT_EQ(month_length(mdy, true), 28);  // Leap year

    mdy = make_ymd(2019, 2, 1);
    EXPECT_EQ(month_length(mdy, false), 28);  // Non-leap year
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ToString)
{
    auto mdy = make_ymd(2020, 1, 1);
    EXPECT_EQ(format_date(mdy, iso_type::ISO8601_DATE), "2020-01-01");
    /*EXPECT_EQ(format_date(mdy, iso_type::ISO8601_DATETIME_MILLIS), "2020-01-01T12:00:00.123");
    EXPECT_EQ(format_date(mdy, iso_type::ISO8601_DATETIME), "2020-01-01T12:00:00");
    EXPECT_EQ(format_date(mdy, iso_type::ISO8601_TIME_MILLIS), "12:00:00.123");
    EXPECT_EQ(format_date(mdy, iso_type::ISO8601_TIME), "12:00:00");
    EXPECT_EQ(format_date(mdy, "%Y-%m-%d %H:%mi:%S"), "2020-01-01 12:00:00");
    EXPECT_EQ(format_date(mdy, "%y-%M-%d %h:%Mi:%s"), "2020-01-01 12:00:00");
    EXPECT_EQ(format_date(mdy, "%Y-%M-%D %H:%mi:%S"), "2020-01-01 12:00:00");
    EXPECT_EQ(format_date(mdy, "%y-%m-%d %h:%mi:%s"), "2020-01-01 12:00:00");*/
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
    EXPECT_EQ(datetime_helper::next_weekend_days(std::chrono::Monday, true), 5);
    EXPECT_EQ(datetime_helper::next_weekend_days(std::chrono::Monday, false), -1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NextBusinessDaysEnum)
{
    auto business_days = datetime_helper::next_business_days(std::chrono::Monday);

    std::array<int, 5> expected_days = {0, 1, 2, 3, 4};

    EXPECT_EQ(business_days, expected_days);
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
    DATETIMETEST_CALL(UtilMonthDayYearTest, MoveToFirstOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsEndOfMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, DaysInMonth)
    DATETIMETEST_CALL(UtilMonthDayYearTest, ToString)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsDate)
    DATETIMETEST_CALL(UtilMonthDayYearTest, IsLeapYear)
    DATETIMETEST_CALL(UtilMonthDayYearTest, MonthLength)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NextWeekendDaysEnum)
    DATETIMETEST_CALL(UtilMonthDayYearTest, NextBusinessDaysEnum)
    END_TEST();
}
