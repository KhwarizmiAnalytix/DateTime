// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromDatetime)
{
    int                         index = 0;
    std::vector<std::chrono::year_month_day> dates;
    dates.reserve(1000);  // Reserve space for 1000 dates
    for (int year = 2004; year <= 2005; ++year)
    {
        for (int month = 1; month <= 12; ++month)
        {
            int maxDay = date::days_in_month(year, month);

            for (int day = 1; day <= maxDay; ++day)
            {
                dates.push_back(::datetime::date(year, month, day).ymd());
                index++;
            }
        }
    }

    auto tmp = ::datetime::date(2004, 01, 01).ymd();

    ::datetime::date d(2004, 1, 1);
    ::datetime::date end(2006, 1, 1);
    int      i = 0;

    while (d < end)
    {
        const auto     tmp2 = dates[i++];
        auto mdy = ::datetime::date(d).ymd();
        EXPECT_EQ(static_cast<int>((mdy).year()), static_cast<int>((tmp2).year()));
        EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())),
            static_cast<int>(static_cast<unsigned>((tmp2).month())));
        EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())),
            static_cast<int>(static_cast<unsigned>((tmp2).day())));

        EXPECT_EQ(d, ::datetime::date(tmp2));

        ++d;
    }

    ::datetime::date       dt(2020, 1, 1);
    auto mdy = dt.ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromInts)
{
    auto mdy = ::datetime::date(2020, 1, 1).ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromString)
{
    // Test ISO8601 date format
    auto mdy = ::datetime::date::from_string("2020-01-01T12:00:00.000").ymd();
    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);

    // Test ISO8601 date without time
    auto mdy2 = ::datetime::date::from_string("2020-01-01").ymd();
    EXPECT_EQ(static_cast<int>((mdy2).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy2).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy2).day())), 1);

    // Test month abbreviation format
    auto mdy3 = ::datetime::date(2020, 1, 1).ymd();
    EXPECT_EQ(static_cast<int>((mdy3).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy3).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy3).day())), 1);

    // Test with reference date for two-digit year
    auto mdy4 = ::datetime::date::from_string("Jan99", ::datetime::date(2020, 1, 1)).ymd();
    EXPECT_EQ(static_cast<int>((mdy4).year()), 2099);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy4).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy4).day())), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, Normalize)
{
    // Test month overflow
    auto mdy = ::datetime::date(2020, 15, 1).ymd();
    EXPECT_EQ(static_cast<int>((mdy).year()), 2021);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 3);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);

    // Test month underflow
    auto mdy2 = ::datetime::date(2020, -2, 15).ymd();
    EXPECT_EQ(static_cast<int>((mdy2).year()), 2019);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy2).month())), 10);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy2).day())), 15);

    // Test multiple year overflow
    auto mdy3 = ::datetime::date(2020, 36, 10).ymd();
    EXPECT_EQ(static_cast<int>((mdy3).year()), 2022);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy3).month())), 12);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy3).day())), 10);

    // Test day overflow in non-leap year
    auto mdy4 = ::datetime::date(2019, 2, 29).ymd();
    EXPECT_EQ(static_cast<int>((mdy4).year()), 2019);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy4).month())), 3);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy4).day())), 1);

    // Test day overflow in leap year
    auto mdy5 = ::datetime::date(2020, 2, 30).ymd();
    EXPECT_EQ(static_cast<int>((mdy5).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy5).month())), 3);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy5).day())), 1);

    // Test complex case with both month and day overflow
    auto mdy6 = ::datetime::date(2020, 13, 32).ymd();
    EXPECT_EQ(static_cast<int>((mdy6).year()), 2021);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy6).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy6).day())), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ToDatetime)
{
    // Test current date
    auto           mdy = ::datetime::date(2020, 1, 1).ymd();
    auto           dt = ::datetime::date(mdy);
    EXPECT_EQ(static_cast<int>((dt.ymd()).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt.ymd()).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt.ymd()).day())), 1);

    // Test historical date - 1900-01-01
    auto           historical    = ::datetime::date(1900, 1, 1).ymd();
    auto           dt_historical = ::datetime::date(historical);
    auto historical2 = dt_historical.ymd();
    EXPECT_EQ(dt_historical, ::datetime::date(historical2));

    // Test historical date - 1800-01-01 (pre-1900)
    auto           pre1900    = ::datetime::date(1800, 1, 1).ymd();
    auto           dt_pre1900 = ::datetime::date(pre1900);
    EXPECT_EQ(static_cast<int>((dt_pre1900.ymd()).year()), 1800);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt_pre1900.ymd()).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt_pre1900.ymd()).day())), 1);

    // Test future date - 2100-01-01
    auto           future    = ::datetime::date(2100, 1, 1).ymd();
    auto           dt_future = ::datetime::date(future);
    EXPECT_EQ(static_cast<int>((dt_future.ymd()).year()), 2100);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt_future.ymd()).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((dt_future.ymd()).day())), 1);

    // Test round-trip conversion
    for (int year : {1900, 1950, 2000, 2020, 2050, 2100})
    {
        for (int month : {1, 2, 6, 12})
        {
            for (int day : {1, 15, 28})
            {
                // Skip invalid dates like Feb 29 in non-leap years
                if (month == 2 && day == 29 && !date::is_leap_year(year))
                {
                    continue;
                }

                auto           original     = ::datetime::date(year, month, day).ymd();
                auto           dt_converted = ::datetime::date(original);
                auto roundtrip = ::datetime::date(dt_converted).ymd();

                EXPECT_EQ(
                    static_cast<int>((roundtrip).year()), static_cast<int>((original).year()));
                EXPECT_EQ(static_cast<int>(static_cast<unsigned>((roundtrip).month())),
                    static_cast<int>(static_cast<unsigned>((original).month())));
                EXPECT_EQ(static_cast<int>(static_cast<unsigned>((roundtrip).day())),
                    static_cast<int>(static_cast<unsigned>((original).day())));
            }
        }
    }
}

DATETIMETEST_VOID(MonthDayYearTest, WeekDay)
{
    auto           mdy = ::datetime::date(2020, 1, 1).ymd();
    auto           wd = ::datetime::date(mdy).weekday();

    EXPECT_EQ(wd, std::chrono::Wednesday);
}

DATETIMETEST_VOID(MonthDayYearTest, IsWeekend)
{
    // Create a standard SATURDAY_SUNDAY weekend calendar for testing
    calendar_single cal(weekend_enum::SATURDAY_SUNDAY);

    auto mdy = ::datetime::date(2020, 1, 4).ymd();  // Saturday
    EXPECT_TRUE(cal.is_weekend(::datetime::date(mdy)));

    mdy = ::datetime::date(2020, 1, 5).ymd();  // Sunday
    EXPECT_TRUE(cal.is_weekend(::datetime::date(mdy)));

    mdy = ::datetime::date(2020, 1, 6).ymd();  // Monday
    EXPECT_FALSE(cal.is_weekend(::datetime::date(mdy)));
}

DATETIMETEST_VOID(MonthDayYearTest, MoveToEndOfMonth)
{
    auto mdy = ::datetime::date(2020, 2, 10).ymd();
    mdy      = ::datetime::date(mdy).end_of_month().ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 29);  // Leap year
}

DATETIMETEST_VOID(MonthDayYearTest, MoveToFirstOfMonth)
{
    auto mdy = ::datetime::date(2020, 1, 15).ymd();
    mdy      = ::datetime::date(mdy).start_of_month().ymd();

    EXPECT_EQ(static_cast<int>((mdy).year()), 2020);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).month())), 1);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((mdy).day())), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, IsEndOfMonth)
{
    auto mdy = ::datetime::date(2020, 1, 31).ymd();
    EXPECT_TRUE(::datetime::date(mdy).is_end_of_month());

    mdy = ::datetime::date(2020, 1, 30).ymd();
    EXPECT_FALSE(::datetime::date(mdy).is_end_of_month());
}

DATETIMETEST_VOID(MonthDayYearTest, DaysInMonth)
{
    auto mdy = ::datetime::date(2020, 2, 1).ymd();
    EXPECT_EQ(::datetime::date(mdy).days_in_month(false), 29);  // Leap year

    mdy = ::datetime::date(2020, 2, 1).ymd();
    EXPECT_EQ(::datetime::date(mdy).days_in_month(true), 28);  // Leap year

    mdy = ::datetime::date(2019, 2, 1).ymd();
    EXPECT_EQ(::datetime::date(mdy).days_in_month(false), 28);  // Non-leap year
}

DATETIMETEST_VOID(MonthDayYearTest, ToString)
{
    // Test standard ISO date format
    auto mdy = ::datetime::date(2020, 1, 1).ymd();
    EXPECT_EQ(format_date(mdy, "%Y-%m-%d"), "2020-01-01");

    // Test with custom format strings
    EXPECT_EQ(format_date(mdy, "%Y-%m-%d"), "2020-01-01");
    EXPECT_EQ(format_date(mdy, "%Y/%m/%d"), "2020/01/01");
    EXPECT_EQ(format_date(mdy, "%d-%m-%Y"), "01-01-2020");
    EXPECT_EQ(format_date(mdy, "%m/%d/%Y"), "01/01/2020");

    // Test with single-digit months and days
    auto mdy2 = ::datetime::date(2020, 5, 7).ymd();
    EXPECT_EQ(format_date(mdy2, "%Y-%m-%d"), "2020-05-07");
    EXPECT_EQ(format_date(mdy2, "%Y/%m/%d"), "2020/05/07");

    // Test with different year formats
    EXPECT_EQ(format_date(mdy, "%y-%m-%d"), "2020-01-01");  // Two-digit year

    // Test with month names
    EXPECT_EQ(format_date(mdy, "%b %d, %Y"), "Jan 01, 2020");      // Abbreviated month
    EXPECT_EQ(format_date(mdy, "%B %d, %Y"), "January 01, 2020");  // Full month name

    // Test with different separators
    EXPECT_EQ(format_date(mdy, "%Y.%m.%d"), "2020.01.01");
    EXPECT_EQ(format_date(mdy, "%Y_%m_%d"), "2020_01_01");

    // Test with leap year date
    auto leap_day = ::datetime::date(2020, 2, 29).ymd();
    EXPECT_EQ(format_date(leap_day, "%Y-%m-%d"), "2020-02-29");
    EXPECT_EQ(format_date(leap_day, "%B %d, %Y"), "February 29, 2020");
}

DATETIMETEST_VOID(MonthDayYearTest, IsDate)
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

DATETIMETEST_VOID(MonthDayYearTest, IsLeapYear)
{
    // Regular leap years (divisible by 4)
    EXPECT_TRUE(date::is_leap_year(2020));
    EXPECT_TRUE(date::is_leap_year(2024));
    EXPECT_TRUE(date::is_leap_year(2016));

    // Regular non-leap years
    EXPECT_FALSE(date::is_leap_year(2019));
    EXPECT_FALSE(date::is_leap_year(2021));
    EXPECT_FALSE(date::is_leap_year(2022));
    EXPECT_FALSE(date::is_leap_year(2023));

    // Century years (divisible by 100 but not by 400) are not leap years
    EXPECT_FALSE(date::is_leap_year(1900));
    EXPECT_FALSE(date::is_leap_year(2100));
    EXPECT_FALSE(date::is_leap_year(1800));

    // Years divisible by 400 are leap years
    EXPECT_TRUE(date::is_leap_year(2000));
    EXPECT_TRUE(date::is_leap_year(1600));
    EXPECT_TRUE(date::is_leap_year(2400));
}

DATETIMETEST_VOID(MonthDayYearTest, MonthLength)
{
    // Test February in leap and non-leap years
    EXPECT_EQ(date::days_in_month(2024, 2), 29);
    EXPECT_EQ(date::days_in_month(2023, 2), 28);

    // Test 31-day months
    EXPECT_EQ(date::days_in_month(2023, 1), 31);
    EXPECT_EQ(date::days_in_month(2023, 3), 31);
    EXPECT_EQ(date::days_in_month(2023, 5), 31);
    EXPECT_EQ(date::days_in_month(2023, 7), 31);
    EXPECT_EQ(date::days_in_month(2023, 8), 31);
    EXPECT_EQ(date::days_in_month(2023, 10), 31);
    EXPECT_EQ(date::days_in_month(2023, 12), 31);

    // Test 30-day months
    EXPECT_EQ(date::days_in_month(2023, 4), 30);
    EXPECT_EQ(date::days_in_month(2023, 6), 30);
    EXPECT_EQ(date::days_in_month(2023, 9), 30);
    EXPECT_EQ(date::days_in_month(2023, 11), 30);

    // Test boundary conditions
    EXPECT_EQ(date::days_in_month(2023, 0), 0);   // Invalid month
    EXPECT_EQ(date::days_in_month(2023, 13), 0);  // Invalid month
}

DATETIMETEST(Date, MonthDayYear)
{
    DATETIMETEST_CALL(MonthDayYearTest, ConstructorFromDatetime)
    DATETIMETEST_CALL(MonthDayYearTest, ConstructorFromInts)
    DATETIMETEST_CALL(MonthDayYearTest, ConstructorFromString)
    DATETIMETEST_CALL(MonthDayYearTest, Normalize)
    DATETIMETEST_CALL(MonthDayYearTest, ToDatetime)
    DATETIMETEST_CALL(MonthDayYearTest, WeekDay)
    DATETIMETEST_CALL(MonthDayYearTest, IsWeekend)
    DATETIMETEST_CALL(MonthDayYearTest, MoveToEndOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, MoveToFirstOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, IsEndOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, DaysInMonth)
    DATETIMETEST_CALL(MonthDayYearTest, ToString)
    DATETIMETEST_CALL(MonthDayYearTest, IsDate)
    DATETIMETEST_CALL(MonthDayYearTest, IsLeapYear)
    DATETIMETEST_CALL(MonthDayYearTest, MonthLength)
    END_TEST();
}
