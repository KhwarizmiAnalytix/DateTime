// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "date.h"
#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromDatetime)
{
    ::datetime::date dt(2020, 1, 1);
    auto mdy = dt.ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromInts)
{
    auto mdy = ::datetime::date(2020, 1, 1).ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ConstructorFromString)
{
    auto mdy = ::datetime::date::from_string("2020-01-01T12:00:00.000").ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, Normalize)
{
    auto mdy = ::datetime::date(2020, 15, 1).ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2021);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 3);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ToDatetime)
{
    auto           mdy = ::datetime::date(2020, 1, 1).ymd();
    auto           dt = ::datetime::date(mdy);

    EXPECT_EQ(static_cast<int>((dt.ymd()).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt.ymd()).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt.ymd()).day())), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, WeekDay)
{
    auto           mdy = ::datetime::date(2020, 1, 1).ymd();
    auto           wd = ::datetime::date(mdy).weekday();

    EXPECT_EQ(wd, std::chrono::Wednesday);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MoveToEndOfMonth)
{
    auto mdy = ::datetime::date(2020, 2, 10).ymd();
    mdy      = ::datetime::date(mdy).end_of_month().ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 29);  // Leap year
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MoveToFirstOfMonth)
{
    auto mdy = ::datetime::date(2020, 1, 15).ymd();
    mdy      = ::datetime::date(mdy).start_of_month().ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, IsEndOfMonth)
{
    auto mdy = ::datetime::date(2020, 1, 31).ymd();
    EXPECT_TRUE(::datetime::date(mdy).is_end_of_month());

    mdy = ::datetime::date(2020, 1, 30).ymd();
    EXPECT_FALSE(::datetime::date(mdy).is_end_of_month());
}

DATETIMETEST_VOID(UtilMonthDayYearTest, DaysInMonth)
{
    auto mdy = ::datetime::date(2020, 2, 1).ymd();
    EXPECT_EQ(::datetime::date(mdy).days_in_month(false), 29);  // Leap year

    mdy = ::datetime::date(2020, 2, 1).ymd();
    EXPECT_EQ(::datetime::date(mdy).days_in_month(true), 28);  // Leap year

    mdy = ::datetime::date(2019, 2, 1).ymd();
    EXPECT_EQ(::datetime::date(mdy).days_in_month(false), 28);  // Non-leap year
}

DATETIMETEST_VOID(UtilMonthDayYearTest, ToString)
{
    auto mdy = ::datetime::date(2020, 1, 1).ymd();
    EXPECT_EQ(format_date(mdy, "%Y-%m-%d"), "2020-01-01");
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
    EXPECT_TRUE(date::is_date("2020-01-01"));
    EXPECT_TRUE(date::is_date("2020-01-01T12:00:00"));
    EXPECT_TRUE(date::is_date("2020-01-01T12:00:00.123"));

    // Invalid date formats
    EXPECT_FALSE(date::is_date("01-01-2020"));                // Wrong format
    EXPECT_FALSE(date::is_date("2020/01/01"));                // Wrong delimiter
    EXPECT_FALSE(date::is_date("2020-1-1"));                  // Missing leading zeros
    EXPECT_FALSE(date::is_date("2020-13-01"));                // Invalid month
    EXPECT_FALSE(date::is_date("2020-00-01"));                // Invalid month
    EXPECT_FALSE(date::is_date("2020-01-32"));                // Invalid day
    EXPECT_FALSE(date::is_date("2020-01-00"));                // Invalid day
    EXPECT_FALSE(date::is_date("2020-01-01T25:00:00"));       // Invalid hour
    EXPECT_FALSE(date::is_date("2020-01-01T12:60:00"));       // Invalid minute
    EXPECT_FALSE(date::is_date("2020-01-01T12:00:60"));       // Invalid second
    EXPECT_FALSE(date::is_date("2020-01-01T12:00:00.1234"));  // Invalid milliseconds
}

DATETIMETEST_VOID(UtilMonthDayYearTest, IsLeapYear)
{
    EXPECT_TRUE(date::is_leap_year(2020));
    EXPECT_FALSE(date::is_leap_year(2019));
}

DATETIMETEST_VOID(UtilMonthDayYearTest, MonthLength)
{
    EXPECT_EQ(date::days_in_month(2024, 2), 29);
    EXPECT_EQ(date::days_in_month(2023, 2), 28);
    EXPECT_EQ(date::days_in_month(2023, 1), 31);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NextWeekendDaysEnum)
{
    EXPECT_EQ(calendar_single::next_weekend_days(std::chrono::Monday, true), 5);
    EXPECT_EQ(calendar_single::next_weekend_days(std::chrono::Monday, false), -1);
}

DATETIMETEST_VOID(UtilMonthDayYearTest, NextBusinessDaysEnum)
{
    auto business_days = calendar_single::next_business_days(std::chrono::Monday);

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
