#include "calendar.h"
#include "datetime.h"
#include "datetime_helper.h"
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
            int maxDay = datetime_helper::DAYS_IN_MONTH[month - 1];
            if (month == 2 && datetime_helper::is_leap_year(year))
            {
                maxDay = 29;  // February in leap year
            }

            for (int day = 1; day <= maxDay; ++day)
            {
                dates.push_back(make_ymd(year, month, day));
                index++;
            }
        }
    }

    int start_date = 37987;  // Corresponds to 2004-01-01
    int end_date   = 38717;  // Corresponds to 2005-12-31

    auto tmp = make_ymd(2004, 01, 01);

    ::datetime::datetime d(start_date);
    ::datetime::datetime end(end_date + 1);
    int      i = 0;

    while (d < end)
    {
        const auto     tmp2 = dates[i++];
        auto mdy = ::datetime::datetime(d).ymd();
        EXPECT_EQ(year_of(mdy), year_of(tmp2));
        EXPECT_EQ(month_of(mdy), month_of(tmp2));
        EXPECT_EQ(day_of(mdy), day_of(tmp2));

        EXPECT_EQ(d, ::datetime::datetime(tmp2));

        ++d;
    }

    ::datetime::datetime       dt(43831.5);  // Corresponds to 2020-01-01 12:00:00
    auto mdy = ::datetime::datetime(dt).ymd();

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromInts)
{
    auto mdy = make_ymd(2020, 1, 1);

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ConstructorFromString)
{
    // Test ISO8601 date format
    auto mdy = parse_date("2020-01-01T12:00:00.000");
    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);

    // Test ISO8601 date without time
    auto mdy2 = parse_date("2020-01-01");
    EXPECT_EQ(year_of(mdy2), 2020);
    EXPECT_EQ(month_of(mdy2), 1);
    EXPECT_EQ(day_of(mdy2), 1);

    // Test month abbreviation format
    auto mdy3 = ::datetime::datetime(::datetime::datetime(43831.0)).ymd();  // Reference date: 2020-01-01
    EXPECT_EQ(year_of(mdy3), 2020);
    EXPECT_EQ(month_of(mdy3), 1);
    EXPECT_EQ(day_of(mdy3), 1);

    // Test with reference date for two-digit year
    auto mdy4 = parse_date("Jan99", ::datetime::datetime(43831.0));  // Reference date: 2020-01-01
    EXPECT_EQ(year_of(mdy4), 2099);
    EXPECT_EQ(month_of(mdy4), 1);
    EXPECT_EQ(day_of(mdy4), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, Normalize)
{
    // Test month overflow
    auto mdy = make_ymd(2020, 15, 1);
    EXPECT_EQ(year_of(mdy), 2021);
    EXPECT_EQ(month_of(mdy), 3);
    EXPECT_EQ(day_of(mdy), 1);

    // Test month underflow
    auto mdy2 = make_ymd(2020, -2, 15);
    EXPECT_EQ(year_of(mdy2), 2019);
    EXPECT_EQ(month_of(mdy2), 10);
    EXPECT_EQ(day_of(mdy2), 15);

    // Test multiple year overflow
    auto mdy3 = make_ymd(2020, 36, 10);
    EXPECT_EQ(year_of(mdy3), 2022);
    EXPECT_EQ(month_of(mdy3), 12);
    EXPECT_EQ(day_of(mdy3), 10);

    // Test day overflow in non-leap year
    auto mdy4 = make_ymd(2019, 2, 29);
    EXPECT_EQ(year_of(mdy4), 2019);
    EXPECT_EQ(month_of(mdy4), 3);
    EXPECT_EQ(day_of(mdy4), 1);

    // Test day overflow in leap year
    auto mdy5 = make_ymd(2020, 2, 30);
    EXPECT_EQ(year_of(mdy5), 2020);
    EXPECT_EQ(month_of(mdy5), 3);
    EXPECT_EQ(day_of(mdy5), 1);

    // Test complex case with both month and day overflow
    auto mdy6 = make_ymd(2020, 13, 32);
    EXPECT_EQ(year_of(mdy6), 2021);
    EXPECT_EQ(month_of(mdy6), 2);
    EXPECT_EQ(day_of(mdy6), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, ToDatetime)
{
    // Test current date
    auto mdy = make_ymd(2020, 1, 1);
    auto           dt = ::datetime::datetime(mdy);
    EXPECT_DOUBLE_EQ(dt.as_float(), 43831.0);  // Corresponds to 2020-01-01

    // Test historical date - 1900-01-01
    auto historical = make_ymd(1900, 1, 1);
    auto           dt_historical = ::datetime::datetime(historical);
    auto historical2 = ::datetime::datetime(dt_historical).ymd();
    EXPECT_EQ(dt_historical, ::datetime::datetime(historical2));  // Excel date for 1900-01-01

    // Test historical date - 1800-01-01 (pre-1900)
    auto pre1900 = make_ymd(1800, 1, 1);
    auto           dt_pre1900 = ::datetime::datetime(pre1900);
    // Expected value calculated based on the Julian date formula
    EXPECT_EQ(dt_pre1900.serial(), -36522);

    // Test future date - 2100-01-01
    auto future = make_ymd(2100, 1, 1);
    auto           dt_future = ::datetime::datetime(future);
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

                auto original = make_ymd(year, month, day);
                auto           dt_converted = ::datetime::datetime(original);
                auto roundtrip = ::datetime::datetime(dt_converted).ymd();

                EXPECT_EQ(year_of(roundtrip), year_of(original));
                EXPECT_EQ(month_of(roundtrip), month_of(original));
                EXPECT_EQ(day_of(roundtrip), day_of(original));
            }
        }
    }
}

DATETIMETEST_VOID(MonthDayYearTest, WeekDay)
{
    auto mdy = make_ymd(2020, 1, 1);
    auto           wd = ::datetime::datetime(mdy).weekday();

    EXPECT_EQ(wd, std::chrono::Wednesday);
}

DATETIMETEST_VOID(MonthDayYearTest, IsWeekend)
{
    // Create a standard SATURDAY_SUNDAY weekend calendar for testing
    calendar cal(weekend_type_enum::SATURDAY_SUNDAY);

    auto mdy = make_ymd(2020, 1, 4);  // Saturday
    EXPECT_TRUE(cal.is_weekend(::datetime::datetime(mdy)));

    mdy = make_ymd(2020, 1, 5);  // Sunday
    EXPECT_TRUE(cal.is_weekend(::datetime::datetime(mdy)));

    mdy = make_ymd(2020, 1, 6);  // Monday
    EXPECT_FALSE(cal.is_weekend(::datetime::datetime(mdy)));
}

DATETIMETEST_VOID(MonthDayYearTest, MoveToEndOfMonth)
{
    auto mdy = make_ymd(2020, 2, 10);
    mdy = end_of_month(mdy, false);

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 2);
    EXPECT_EQ(day_of(mdy), 29);  // Leap year
}

DATETIMETEST_VOID(MonthDayYearTest, MoveToFirstOfMonth)
{
    auto mdy = make_ymd(2020, 1, 15);
    mdy = first_day_of_month(mdy);

    EXPECT_EQ(year_of(mdy), 2020);
    EXPECT_EQ(month_of(mdy), 1);
    EXPECT_EQ(day_of(mdy), 1);
}

DATETIMETEST_VOID(MonthDayYearTest, IsEndOfMonth)
{
    auto mdy = make_ymd(2020, 1, 31);
    EXPECT_TRUE(is_end_of_month(mdy));

    mdy = make_ymd(2020, 1, 30);
    EXPECT_FALSE(is_end_of_month(mdy));
}

DATETIMETEST_VOID(MonthDayYearTest, DaysInMonth)
{
    auto mdy = make_ymd(2020, 2, 1);
    EXPECT_EQ(month_length(mdy, false), 29);  // Leap year

    mdy = make_ymd(2020, 2, 1);
    EXPECT_EQ(month_length(mdy, true), 28);  // Leap year

    mdy = make_ymd(2019, 2, 1);
    EXPECT_EQ(month_length(mdy, false), 28);  // Non-leap year
}

DATETIMETEST_VOID(MonthDayYearTest, ToString)
{
    // Test standard ISO date format
    auto mdy = make_ymd(2020, 1, 1);
    EXPECT_EQ(format_date(mdy, iso_date_enum::ISO8601_DATE), "2020-01-01");

    // Test with custom format strings
    EXPECT_EQ(format_date(mdy, "%Y-%m-%d"), "2020-01-01");
    EXPECT_EQ(format_date(mdy, "%Y/%m/%d"), "2020/01/01");
    EXPECT_EQ(format_date(mdy, "%d-%m-%Y"), "01-01-2020");
    EXPECT_EQ(format_date(mdy, "%m/%d/%Y"), "01/01/2020");

    // Test with single-digit months and days
    auto mdy2 = make_ymd(2020, 5, 7);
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
    auto leap_day = make_ymd(2020, 2, 29);
    EXPECT_EQ(format_date(leap_day, "%Y-%m-%d"), "2020-02-29");
    EXPECT_EQ(format_date(leap_day, "%B %d, %Y"), "February 29, 2020");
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
