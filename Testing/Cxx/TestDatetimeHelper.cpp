#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "common/datetime_macros.h"
#include "datetime.h"
#include "datetime_helper.h"
#include "tenor.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Date, DatetimeHelper)
{
    START_LOG_TO_FILE_NAME(DatetimeHelper);

    auto d = make_ymd(2021, 12, 8);

    int year  = year_of(d);
    int month = month_of(d);
    int day   = day_of(d);

    EXPECT_EQ(year, 2021);
    EXPECT_EQ(month, 12);
    EXPECT_EQ(day, 8);

    std::string str = format_date(d, ::datetime::iso_date_enum::ISO8601_DATE);
    DATETIME_LOGF(
        INFO,
        "date (ISO8601_DATE) %s, %f",
        str.c_str(),
        ::datetime::datetime(parse_date(str)).as_float());

    ::datetime::datetime date{d};

    auto date2 = ::datetime::datetime_helper::add_tenor(date, ::datetime::tenor("5d"));
    auto d2    = ::datetime::datetime(date2).ymd();
    EXPECT_EQ(day_of(d2), 13);

    date2 = ::datetime::datetime_helper::add_tenor(date, ::datetime::tenor("1M"));
    d2    = ::datetime::datetime(date2).ymd();
    EXPECT_EQ(day_of(d2), 8);
    EXPECT_EQ(month_of(d2), 1);
    EXPECT_EQ(year_of(d2), 2022);

    date2 = ::datetime::datetime_helper::add_tenor(date, ::datetime::tenor("12M"));
    d2    = ::datetime::datetime(date2).ymd();
    EXPECT_EQ(day_of(d2), 8);
    EXPECT_EQ(month_of(d2), 12);
    EXPECT_EQ(year_of(d2), 2022);

    date2 = ::datetime::datetime_helper::add_tenor(date, ::datetime::tenor("1Y"));
    d2    = ::datetime::datetime(date2).ymd();
    EXPECT_EQ(day_of(d2), 8);
    EXPECT_EQ(month_of(d2), 12);
    EXPECT_EQ(year_of(d2), 2022);

    double d3;

    EXPECT_TRUE(::datetime::datetime_helper::is_date("2021-12-08T16:56:43"));
    EXPECT_TRUE(::datetime::datetime_helper::is_date("2021-12-08"));

    EXPECT_FALSE(::datetime::datetime_helper::is_date("16:56:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("202-112-08T16:56:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-1-208T16:56:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-12-0-T16:56:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-12-08T:1656:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-12-08T165:6:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-12-08T16:564:3"));

    EXPECT_FALSE(::datetime::datetime_helper::is_date("202-112-08"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-1-208"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-12-0-"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2020112-08"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("2021-11208"));

    EXPECT_FALSE(::datetime::datetime_helper::is_date(":1656:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("165:6:43"));
    EXPECT_FALSE(::datetime::datetime_helper::is_date("16:564:3"));

    EXPECT_FALSE(::datetime::datetime_helper::is_date("16:56:4"));

    d3 = ::datetime::datetime(parse_date("2021-12-08T16:56:43")).as_float();
    EXPECT_EQ(::datetime::datetime(d).as_float(), d3);

    d3 = ::datetime::datetime(parse_date("2021-12-08T16:56:43.000")).as_float();
    EXPECT_EQ(::datetime::datetime(d).as_float(), d3);

#ifndef NDEBUG
    ASSERT_ANY_THROW((void)parse_date("2021-1-208"));
    ASSERT_ANY_THROW((void)parse_date("2021-12-0-"));
    ASSERT_ANY_THROW((void)parse_date("202-112-08"));
    ASSERT_ANY_THROW((void)parse_date("2021-1-208"));
    ASSERT_ANY_THROW((void)parse_date("2021-12-0-"));
    ASSERT_ANY_THROW((void)parse_date("2021-120-8"));
#endif

    std::vector<::datetime::datetime> subset_dates = {
        ::datetime::datetime(4258),
        ::datetime::datetime(5824),
    };
    std::vector<::datetime::datetime> dates = {
        ::datetime::datetime(4212),
        ::datetime::datetime(4258),
        ::datetime::datetime(5814),
        ::datetime::datetime(5824),
        ::datetime::datetime(6258)};

    std::vector<size_t> indexs;

    ::datetime::datetime_helper::index_subset_dates(subset_dates, dates, indexs);
    EXPECT_EQ(indexs[0], 1);
    EXPECT_EQ(indexs[1], 3);

    std::vector<::datetime::datetime> subset_dates2 = {
        ::datetime::datetime(4212), ::datetime::datetime(5814), ::datetime::datetime(6258)};

    std::vector<::datetime::datetime> ret;
    ::datetime::datetime_helper::merge_dates(subset_dates2, subset_dates, ret);
    EXPECT_EQ(ret, dates);

    std::vector<size_t> indexs2;
    ::datetime::datetime_helper::interpolate_from_subset_dates(dates, subset_dates, indexs2);

    for (size_t i = 0; i < dates.size(); ++i)
        EXPECT_EQ(::datetime::datetime_helper::date_offset(dates[i], dates), i);

    ::datetime::datetime       d_(38046);
    auto ymd = ::datetime::datetime(d_).ymd();
    EXPECT_EQ(day_of(ymd), 29);
    EXPECT_EQ(month_of(ymd), 2);
    EXPECT_EQ(year_of(ymd), 2004);

    // Test add_tenor with various tenor types and edge cases
    {
        auto base_date = ::datetime::datetime(44927.0);  // A known date

        // Test negative tenors
        auto neg_day_tenor  = ::datetime::tenor("-10D");
        auto result_neg_day = ::datetime::datetime_helper::add_tenor(base_date, neg_day_tenor);
        EXPECT_NEAR(result_neg_day.as_float(), base_date.as_float() - 10.0, 1e-10);

        // Test large multipliers
        auto small_tenor       = ::datetime::tenor("1D");
        auto result_large_mult = ::datetime::datetime_helper::add_tenor(base_date, small_tenor, 100);
        EXPECT_NEAR(result_large_mult.as_float(), base_date.as_float() + 100.0, 1e-10);

        // Test month addition across year boundaries
        auto dec_date          = ::datetime::datetime(2023, 12, 15);
        auto month_tenor       = ::datetime::tenor("2M");
        auto result_cross_year = ::datetime::datetime_helper::add_tenor(dec_date, month_tenor);
        auto result_ymd = ::datetime::datetime(result_cross_year).ymd();
        EXPECT_EQ(year_of(result_ymd), 2024);
        EXPECT_EQ(month_of(result_ymd), 2);
        EXPECT_EQ(day_of(result_ymd), 15);
    }

    // Test leap year edge cases
    {
        // Test leap year February 29th
        EXPECT_TRUE(::datetime::datetime_helper::is_leap_year(2024));
        EXPECT_EQ(::datetime::datetime_helper::month_length(2, true), 29);

        // Test century years
        EXPECT_FALSE(::datetime::datetime_helper::is_leap_year(1700));
        EXPECT_FALSE(::datetime::datetime_helper::is_leap_year(1800));
        EXPECT_FALSE(::datetime::datetime_helper::is_leap_year(1900));
        EXPECT_TRUE(::datetime::datetime_helper::is_leap_year(2000));

        // Test adding months to leap year dates
        auto leap_feb29 = ::datetime::datetime(2024, 2, 29);
        auto year_later = ::datetime::datetime_helper::add_tenor(leap_feb29, ::datetime::tenor("12M"));
        auto result_leap = ::datetime::datetime(year_later).ymd();
        // Feb-29 + 12M clamps to Feb-28 in the non-leap target year 2025
        EXPECT_EQ(year_of(result_leap), 2025);
        EXPECT_EQ(month_of(result_leap), 2);
        EXPECT_EQ(day_of(result_leap), 28);
    }

    // Test weekend detection with various weekend types
    {
        ::datetime::datetime friday(44932);    // A known Friday
        ::datetime::datetime thursday(44931);  // A known Thursday

        // Test FRIDAY_SATURDAY weekend
        EXPECT_TRUE(
            ::datetime::datetime_helper::is_weekend(
                friday, ::datetime::weekend_type_enum::FRIDAY_SATURDAY));
        EXPECT_FALSE(
            ::datetime::datetime_helper::is_weekend(
                thursday, ::datetime::weekend_type_enum::FRIDAY_SATURDAY));

        // Test THURSDAY_FRIDAY weekend
        EXPECT_TRUE(
            ::datetime::datetime_helper::is_weekend(
                friday, ::datetime::weekend_type_enum::THURSDAY_FRIDAY));
        EXPECT_TRUE(
            ::datetime::datetime_helper::is_weekend(
                thursday, ::datetime::weekend_type_enum::THURSDAY_FRIDAY));
    }

    // Test boundary conditions and error scenarios
    {
        // Test very large dates
        auto large_date   = ::datetime::datetime(100000.0);
        auto day_tenor    = ::datetime::tenor("1D");
        auto result_large = ::datetime::datetime_helper::add_tenor(large_date, day_tenor);
        EXPECT_NEAR(result_large.as_float(), 100001.0, 1e-10);

        // Test very small dates
        auto small_date   = ::datetime::datetime(1.0);
        auto result_small = ::datetime::datetime_helper::add_tenor(small_date, day_tenor);
        EXPECT_NEAR(result_small.as_float(), 2.0, 1e-10);
    }

    END_LOG_TO_FILE_NAME(DatetimeHelper);

    END_TEST();
}
