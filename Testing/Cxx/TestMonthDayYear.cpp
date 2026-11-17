#include "calendar.h"
#include "datetime.h"
#include "year_month_day.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromDatetime)
{
    int                         index = 0;
    std::vector<year_month_day> dates;
    dates.reserve(1000);  // Reserve space for 1000 dates
    for (int year = 2004; year <= 2005; ++year)
    {
        for (int month = 1; month <= 12; ++month)
        {
            int maxDay = datetime_helper::DAYS_IN_MONTH[month - 1];
            if (month == 2 && datetime_helper::is_leap_year(year))
            {
                maxDay = 29;  // February in leap year
            }

            for (int day = 1; day <= maxDay; ++day)
            {
                dates.emplace_back(year, month, day);
                index++;
            }
        }
    }

    int start_date = 37987;  // Corresponds to 2004-01-01
    int end_date   = 38717;  // Corresponds to 2005-12-31

    year_month_day tmp(2004, 01, 01);

    ::datetime::datetime d(start_date);
    ::datetime::datetime end(end_date + 1);
    int      i = 0;

    while (d < end)
    {
        const auto     tmp2 = dates[i++];
        year_month_day mdy(d);
        EXPECT_EQ(mdy.year, tmp2.year);
        EXPECT_EQ(mdy.month, tmp2.month);
        EXPECT_EQ(mdy.day, tmp2.day);

        EXPECT_EQ(d.as_float(), tmp2.to_datetime());

        ++d;
    }

    ::datetime::datetime       dt(43831.5);  // Corresponds to 2020-01-01 12:00:00
    year_month_day mdy(dt);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromInts)
{
    year_month_day mdy(2020, 1, 1);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromString)
{
    // Test ISO8601 date format
    year_month_day mdy("2020-01-01T12:00:00.000");
    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);

    // Test ISO8601 date without time
    year_month_day mdy2("2020-01-01");
    EXPECT_EQ(mdy2.year, 2020);
    EXPECT_EQ(mdy2.month, 1);
    EXPECT_EQ(mdy2.day, 1);

    // Test month abbreviation format
    year_month_day mdy3(::datetime::datetime(43831.0));  // Reference date: 2020-01-01
    EXPECT_EQ(mdy3.year, 2020);
    EXPECT_EQ(mdy3.month, 1);
    EXPECT_EQ(mdy3.day, 1);

    // Test with reference date for two-digit year
    year_month_day mdy4("Jan99", ::datetime::datetime(43831.0));  // Reference date: 2020-01-01
    EXPECT_EQ(mdy4.year, 2099);
    EXPECT_EQ(mdy4.month, 1);
    EXPECT_EQ(mdy4.day, 1);
}

DATETIMETEST_VOID(MonthDayYearTest, Normalize)
{
    // Test month overflow
    year_month_day mdy(2020, 15, 1);
    mdy.normalize();
    EXPECT_EQ(mdy.year, 2021);
    EXPECT_EQ(mdy.month, 3);
    EXPECT_EQ(mdy.day, 1);

    // Test month underflow
    year_month_day mdy2(2020, -2, 15);
    mdy2.normalize();
    EXPECT_EQ(mdy2.year, 2019);
    EXPECT_EQ(mdy2.month, 10);
    EXPECT_EQ(mdy2.day, 15);

    // Test multiple year overflow
    year_month_day mdy3(2020, 36, 10);
    mdy3.normalize();
    EXPECT_EQ(mdy3.year, 2022);
    EXPECT_EQ(mdy3.month, 12);
    EXPECT_EQ(mdy3.day, 10);

    // Test day overflow in non-leap year
    year_month_day mdy4(2019, 2, 29);
    mdy4.normalize();
    EXPECT_EQ(mdy4.year, 2019);
    EXPECT_EQ(mdy4.month, 3);
    EXPECT_EQ(mdy4.day, 1);

    // Test day overflow in leap year
    year_month_day mdy5(2020, 2, 30);
    mdy5.normalize();
    EXPECT_EQ(mdy5.year, 2020);
    EXPECT_EQ(mdy5.month, 3);
    EXPECT_EQ(mdy5.day, 1);

    // Test complex case with both month and day overflow
    year_month_day mdy6(2020, 13, 32);
    mdy6.normalize();
    EXPECT_EQ(mdy6.year, 2021);
    EXPECT_EQ(mdy6.month, 2);
    EXPECT_EQ(mdy6.day, 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ToDatetime)
{
    // Test current date
    year_month_day mdy(2020, 1, 1);
    auto           dt = mdy.to_datetime();
    EXPECT_DOUBLE_EQ(dt.as_float(), 43831.0);  // Corresponds to 2020-01-01

    // Test historical date - 1900-01-01
    year_month_day historical(1900, 1, 1);
    auto           dt_historical = historical.to_datetime();
    year_month_day historical2(dt_historical);
    EXPECT_DOUBLE_EQ(dt_historical, historical2.to_datetime());  // Excel date for 1900-01-01

    // Test historical date - 1800-01-01 (pre-1900)
    year_month_day pre1900(1800, 1, 1);
    auto           dt_pre1900 = pre1900.to_datetime();
    // Expected value calculated based on the Julian date formula
    EXPECT_NEAR(dt_pre1900, -36522.0, 1e-6);

    // Test future date - 2100-01-01
    year_month_day future(2100, 1, 1);
    auto           dt_future = future.to_datetime();
    // Expected value calculated based on the Julian date formula
    EXPECT_NEAR(dt_future.as_float(), 73051.0, 1e-6);

    // Test round-trip conversion
    for (int year : {1900, 1950, 2000, 2020, 2050, 2100})
    {
        for (int month : {1, 2, 6, 12})
        {
            for (int day : {1, 15, 28})
            {
                // Skip invalid dates like Feb 29 in non-leap years
                if (month == 2 && day == 29 && !datetime_helper::is_leap_year(year))
                {
                    continue;
                }

                year_month_day original(year, month, day);
                auto           dt_converted = original.to_datetime();
                year_month_day roundtrip(dt_converted);

                EXPECT_EQ(roundtrip.year, original.year);
                EXPECT_EQ(roundtrip.month, original.month);
                EXPECT_EQ(roundtrip.day, original.day);
            }
        }
    }
}

DATETIMETEST_VOID(MonthDayYearTest, WeekDay)
{
    year_month_day mdy(2020, 1, 1);
    auto           wd = mdy.week_day();

    EXPECT_EQ(wd, week_day_enum::WEDNESDAY);
}

DATETIMETEST_VOID(MonthDayYearTest, IsWeekend)
{
    // Create a standard SATURDAY_SUNDAY weekend calendar for testing
    calendar cal(weekend_type_enum::SATURDAY_SUNDAY);

    year_month_day mdy(2020, 1, 4);  // Saturday
    EXPECT_TRUE(cal.is_weekend(mdy.to_datetime()));

    mdy = year_month_day(2020, 1, 5);  // Sunday
    EXPECT_TRUE(cal.is_weekend(mdy.to_datetime()));

    mdy = year_month_day(2020, 1, 6);  // Monday
    EXPECT_FALSE(cal.is_weekend(mdy.to_datetime()));
}

DATETIMETEST_VOID(MonthDayYearTest, MoveToEndOfMonth)
{
    year_month_day mdy(2020, 2, 10);
    mdy = mdy.end_of_month(false);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 2);
    EXPECT_EQ(mdy.day, 29);  // Leap year
}

DATETIMETEST_VOID(MonthDayYearTest, NthWeekDayOfMonth)
{
    year_month_day mdy(2020, 1, 1);
    mdy = mdy.nth_week_day_of_month(3, week_day_enum::FRIDAY);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 17);  // Third Friday

    mdy = mdy.nth_week_day_of_month(-3, week_day_enum::FRIDAY);
    EXPECT_EQ(mdy.year, 2019);
    EXPECT_EQ(mdy.month, 12);
    EXPECT_EQ(mdy.day, 13);  // -Third Friday
}

DATETIMETEST_VOID(MonthDayYearTest, LastWeekDayOfMonth)
{
    year_month_day mdy(2020, 1, 1);
    mdy = mdy.last_week_day_of_month(week_day_enum::FRIDAY);

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 31);  // Last Friday
}

DATETIMETEST_VOID(MonthDayYearTest, MoveToFirstOfMonth)
{
    year_month_day mdy(2020, 1, 15);
    mdy = mdy.first_day_of_month();

    EXPECT_EQ(mdy.year, 2020);
    EXPECT_EQ(mdy.month, 1);
    EXPECT_EQ(mdy.day, 1);
}

DATETIMETEST_VOID(MonthDayYearTest, IsEndOfMonth)
{
    year_month_day mdy(2020, 1, 31);
    EXPECT_TRUE(mdy.is_end_of_month());

    mdy = year_month_day(2020, 1, 30);
    EXPECT_FALSE(mdy.is_end_of_month());
}

DATETIMETEST_VOID(MonthDayYearTest, DaysInMonth)
{
    year_month_day mdy(2020, 2, 1);
    EXPECT_EQ(mdy.month_length(false), 29);  // Leap year

    mdy = year_month_day(2020, 2, 1);
    EXPECT_EQ(mdy.month_length(true), 28);  // Leap year

    mdy = year_month_day(2019, 2, 1);
    EXPECT_EQ(mdy.month_length(false), 28);  // Non-leap year
}

DATETIMETEST_VOID(MonthDayYearTest, WholeMonthsBetween)
{
    year_month_day mdy1(2020, 1, 15);
    year_month_day mdy2(2021, 1, 14);

    EXPECT_EQ(mdy1.whole_months_between(mdy2), 11);
    EXPECT_EQ(mdy2.whole_months_between(mdy1), -11);
}

DATETIMETEST_VOID(MonthDayYearTest, ToString)
{
    // Test standard ISO date format
    year_month_day mdy(2020, 1, 1);
    EXPECT_EQ(mdy.to_string(iso_date_enum::ISO8601_DATE), "2020-01-01");

    // Test with custom format strings
    EXPECT_EQ(mdy.to_string("%Y-%m-%d"), "2020-01-01");
    EXPECT_EQ(mdy.to_string("%Y/%m/%d"), "2020/01/01");
    EXPECT_EQ(mdy.to_string("%d-%m-%Y"), "01-01-2020");
    EXPECT_EQ(mdy.to_string("%m/%d/%Y"), "01/01/2020");

    // Test with single-digit months and days
    year_month_day mdy2(2020, 5, 7);
    EXPECT_EQ(mdy2.to_string("%Y-%m-%d"), "2020-05-07");
    EXPECT_EQ(mdy2.to_string("%Y/%m/%d"), "2020/05/07");

    // Test with different year formats
    EXPECT_EQ(mdy.to_string("%y-%m-%d"), "2020-01-01");  // Two-digit year

    // Test with month names
    EXPECT_EQ(mdy.to_string("%b %d, %Y"), "Jan 01, 2020");      // Abbreviated month
    EXPECT_EQ(mdy.to_string("%B %d, %Y"), "January 01, 2020");  // Full month name

    // Test with different separators
    EXPECT_EQ(mdy.to_string("%Y.%m.%d"), "2020.01.01");
    EXPECT_EQ(mdy.to_string("%Y_%m_%d"), "2020_01_01");

    // Test with leap year date
    year_month_day leap_day(2020, 2, 29);
    EXPECT_EQ(leap_day.to_string("%Y-%m-%d"), "2020-02-29");
    EXPECT_EQ(leap_day.to_string("%B %d, %Y"), "February 29, 2020");
}

DATETIMETEST_VOID(MonthDayYearTest, IsDate)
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

DATETIMETEST_VOID(MonthDayYearTest, IsLeapYear)
{
    // Regular leap years (divisible by 4)
    EXPECT_TRUE(datetime_helper::is_leap_year(2020));
    EXPECT_TRUE(datetime_helper::is_leap_year(2024));
    EXPECT_TRUE(datetime_helper::is_leap_year(2016));

    // Regular non-leap years
    EXPECT_FALSE(datetime_helper::is_leap_year(2019));
    EXPECT_FALSE(datetime_helper::is_leap_year(2021));
    EXPECT_FALSE(datetime_helper::is_leap_year(2022));
    EXPECT_FALSE(datetime_helper::is_leap_year(2023));

    // Century years (divisible by 100 but not by 400) are not leap years
    EXPECT_FALSE(datetime_helper::is_leap_year(1900));
    EXPECT_FALSE(datetime_helper::is_leap_year(2100));
    EXPECT_FALSE(datetime_helper::is_leap_year(1800));

    // Years divisible by 400 are leap years
    EXPECT_TRUE(datetime_helper::is_leap_year(2000));
    EXPECT_TRUE(datetime_helper::is_leap_year(1600));
    EXPECT_TRUE(datetime_helper::is_leap_year(2400));
}

DATETIMETEST_VOID(MonthDayYearTest, MonthLength)
{
    // Test February in leap and non-leap years
    EXPECT_EQ(datetime_helper::month_length(2, true), 29);
    EXPECT_EQ(datetime_helper::month_length(2, false), 28);

    // Test 31-day months
    EXPECT_EQ(datetime_helper::month_length(1, false), 31);
    EXPECT_EQ(datetime_helper::month_length(3, false), 31);
    EXPECT_EQ(datetime_helper::month_length(5, false), 31);
    EXPECT_EQ(datetime_helper::month_length(7, false), 31);
    EXPECT_EQ(datetime_helper::month_length(8, false), 31);
    EXPECT_EQ(datetime_helper::month_length(10, false), 31);
    EXPECT_EQ(datetime_helper::month_length(12, false), 31);

    // Test 30-day months
    EXPECT_EQ(datetime_helper::month_length(4, false), 30);
    EXPECT_EQ(datetime_helper::month_length(6, false), 30);
    EXPECT_EQ(datetime_helper::month_length(9, false), 30);
    EXPECT_EQ(datetime_helper::month_length(11, false), 30);

    // Test boundary conditions
    EXPECT_EQ(datetime_helper::month_length(0, false), 0);   // Invalid month
    EXPECT_EQ(datetime_helper::month_length(13, false), 0);  // Invalid month
}

DATETIMETEST_VOID(MonthDayYearTest, NearestIMMDate)
{
    ::datetime::datetime start_date(44204);  // Some Excel date
    ::datetime::datetime imm_date =
        datetime_helper::nearst_imm_dates(start_date, 3, ::datetime::week_day_enum::WEDNESDAY, 1, true);

    EXPECT_NEAR(imm_date.as_float(), 44167, 1e-6);  // Nearest IMM date
}

DATETIMETEST_VOID(MonthDayYearTest, NextIMMDate)
{
    ::datetime::datetime start_date(44204);  // Some Excel date
    ::datetime::datetime imm_date =
        datetime_helper::next_imm_date(start_date, 3, ::datetime::week_day_enum::WEDNESDAY, 1, true);

    EXPECT_NEAR(imm_date.as_float(), 44258, 1e-6);  // Next IMM date
}

DATETIMETEST_VOID(MonthDayYearTest, CreditIMMDate)
{
    ::datetime::datetime start_date(44204);  // Some Excel date
    ::datetime::datetime credit_imm_date = datetime_helper::credit_imm_date(start_date, 3, 20);

    EXPECT_NEAR(credit_imm_date.as_float(), 44275, 1e-6);  // Credit IMM date
}

DATETIMETEST_VOID(MonthDayYearTest, OnOrBeforeWeekday)
{
    year_month_day mdy(2023, 8, 15);  // Tuesday
    year_month_day result = mdy.on_or_before_weekday(10, ::datetime::week_day_enum::MONDAY);

    EXPECT_EQ(result.day, 07);
}

DATETIMETEST_VOID(MonthDayYearTest, OnOrAfterWeekday)
{
    year_month_day mdy(2023, 8, 8);  // Tuesday
    year_month_day result = mdy.on_or_after_weekday(10, ::datetime::week_day_enum::WEDNESDAY);

    EXPECT_EQ(result.day, 16);  // Wednesday is 1 day after Tuesday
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
    DATETIMETEST_CALL(MonthDayYearTest, NthWeekDayOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, LastWeekDayOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, MoveToFirstOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, IsEndOfMonth)
    DATETIMETEST_CALL(MonthDayYearTest, DaysInMonth)
    DATETIMETEST_CALL(MonthDayYearTest, WholeMonthsBetween)
    DATETIMETEST_CALL(MonthDayYearTest, ToString)
    DATETIMETEST_CALL(MonthDayYearTest, IsDate)
    DATETIMETEST_CALL(MonthDayYearTest, IsLeapYear)
    DATETIMETEST_CALL(MonthDayYearTest, MonthLength)
    DATETIMETEST_CALL(MonthDayYearTest, NearestIMMDate)
    DATETIMETEST_CALL(MonthDayYearTest, NextIMMDate)
    DATETIMETEST_CALL(MonthDayYearTest, OnOrBeforeWeekday)
    DATETIMETEST_CALL(MonthDayYearTest, OnOrAfterWeekday)
    DATETIMETEST_CALL(MonthDayYearTest, CreditIMMDate)
    END_TEST();
}

#ifndef NDEBUG
DATETIMETEST(MonthDayYearTest, RejectsOutOfRangeWeekdayOccurrence)
{
    const year_month_day date(2024, 1, 1);
    EXPECT_THROW(date.nth_week_day_of_month(0, week_day_enum::MONDAY), std::runtime_error);
    EXPECT_THROW(date.nth_week_day_of_month(-5, week_day_enum::MONDAY), std::runtime_error);
    EXPECT_THROW(date.nth_week_day_of_month(5, week_day_enum::MONDAY), std::runtime_error);
    EXPECT_NO_THROW(date.nth_week_day_of_month(-4, week_day_enum::MONDAY));
    EXPECT_NO_THROW(date.nth_week_day_of_month(4, week_day_enum::MONDAY));
}
#endif
