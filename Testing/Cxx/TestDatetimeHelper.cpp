// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <string>

#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "common/datetime_macros.h"
#include "date.h"
#include "datetimeTest.h"
#include "tenor/tenor.h"

using namespace datetime;

DATETIMETEST(Date, DatetimeHelper)
{
    START_LOG_TO_FILE_NAME(DatetimeHelper);

    auto d = ::datetime::date(2021, 12, 8).ymd();

    int year  = static_cast<int>((d).year());
    int month = static_cast<int>(static_cast<unsigned>((d).month()));
    int day   = static_cast<int>(static_cast<unsigned>((d).day()));

    EXPECT_EQ(year, 2021);
    EXPECT_EQ(month, 12);
    EXPECT_EQ(day, 8);

    std::string str = format_date(d, "%Y-%m-%d");
    EXPECT_EQ(str, "2021-12-08");
    DATETIME_LOGF(INFO, "date (ISO8601_DATE) %s", str.c_str());

    ::datetime::date date{d};

    auto date2 = date + ::datetime::tenor("5d");
    auto d2    = ::datetime::date(date2).ymd();
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).day())), 13);

    date2 = date + ::datetime::tenor("1M");
    d2    = ::datetime::date(date2).ymd();
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).day())), 8);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).month())), 1);
    EXPECT_EQ(static_cast<int>((d2).year()), 2022);

    date2 = date + ::datetime::tenor("12M");
    d2    = ::datetime::date(date2).ymd();
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).day())), 8);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).month())), 12);
    EXPECT_EQ(static_cast<int>((d2).year()), 2022);

    date2 = date + ::datetime::tenor("1Y");
    d2    = ::datetime::date(date2).ymd();
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).day())), 8);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d2).month())), 12);
    EXPECT_EQ(static_cast<int>((d2).year()), 2022);

    EXPECT_TRUE(::datetime::date::is_date("2021-12-08T16:56:43"));
    EXPECT_TRUE(::datetime::date::is_date("2021-12-08"));

    EXPECT_FALSE(::datetime::date::is_date("16:56:43"));
    EXPECT_FALSE(::datetime::date::is_date("202-112-08T16:56:43"));
    EXPECT_FALSE(::datetime::date::is_date("2021-1-208T16:56:43"));
    EXPECT_FALSE(::datetime::date::is_date("2021-12-0-T16:56:43"));
    EXPECT_FALSE(::datetime::date::is_date("2021-12-08T:1656:43"));
    EXPECT_FALSE(::datetime::date::is_date("2021-12-08T165:6:43"));
    EXPECT_FALSE(::datetime::date::is_date("2021-12-08T16:564:3"));

    EXPECT_FALSE(::datetime::date::is_date("202-112-08"));
    EXPECT_FALSE(::datetime::date::is_date("2021-1-208"));
    EXPECT_FALSE(::datetime::date::is_date("2021-12-0-"));
    EXPECT_FALSE(::datetime::date::is_date("2020112-08"));
    EXPECT_FALSE(::datetime::date::is_date("2021-11208"));

    EXPECT_FALSE(::datetime::date::is_date(":1656:43"));
    EXPECT_FALSE(::datetime::date::is_date("165:6:43"));
    EXPECT_FALSE(::datetime::date::is_date("16:564:3"));

    EXPECT_FALSE(::datetime::date::is_date("16:56:4"));

    EXPECT_EQ(::datetime::date(2021, 12, 8, 16, 56, 43),
        ::datetime::date::from_string("2021-12-08T16:56:43"));
    EXPECT_EQ(::datetime::date(2021, 12, 8, 16, 56, 43),
        ::datetime::date::from_string("2021-12-08T16:56:43.000"));

    ASSERT_ANY_THROW((void)::datetime::date::from_string("2021-1-208"));
    ASSERT_ANY_THROW((void)::datetime::date::from_string("2021-12-0-"));
    ASSERT_ANY_THROW((void)::datetime::date::from_string("202-112-08"));
    ASSERT_ANY_THROW((void)::datetime::date::from_string("2021-1-208"));
    ASSERT_ANY_THROW((void)::datetime::date::from_string("2021-12-0-"));
    ASSERT_ANY_THROW((void)::datetime::date::from_string("2021-120-8"));

    ::datetime::date d_(2004, 2, 29);
    auto             ymd = d_.ymd();
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((ymd).day())), 29);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((ymd).month())), 2);
    EXPECT_EQ(static_cast<int>((ymd).year()), 2004);

    // Test add_tenor with various tenor types and edge cases
    {
        auto base_date = ::datetime::date(2023, 1, 1);

        // Test negative tenors
        auto neg_day_tenor  = ::datetime::tenor("-10D");
        auto result_neg_day = base_date + neg_day_tenor;
        EXPECT_EQ(result_neg_day, base_date - 10);

        // Test large multipliers (tenor already encodes the count)
        auto result_large_mult =
            base_date + ::datetime::tenor(100, ::datetime::tenor_unit_enum::DAY);
        EXPECT_EQ(result_large_mult, base_date + 100);

        // Test month addition across year boundaries
        auto dec_date          = ::datetime::date(2023, 12, 15);
        auto month_tenor       = ::datetime::tenor("2M");
        auto result_cross_year = dec_date + month_tenor;
        auto result_ymd        = ::datetime::date(result_cross_year).ymd();
        EXPECT_EQ(static_cast<int>((result_ymd).year()), 2024);
        EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result_ymd).month())), 2);
        EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result_ymd).day())), 15);
    }

    // Test leap year edge cases
    {
        // Test leap year February 29th
        EXPECT_TRUE(::datetime::date::is_leap_year(2024));
        EXPECT_EQ(::datetime::date::days_in_month(2024, 2), 29);

        // Test century years
        EXPECT_FALSE(::datetime::date::is_leap_year(1700));
        EXPECT_FALSE(::datetime::date::is_leap_year(1800));
        EXPECT_FALSE(::datetime::date::is_leap_year(1900));
        EXPECT_TRUE(::datetime::date::is_leap_year(2000));

        // Test adding months to leap year dates
        auto leap_feb29  = ::datetime::date(2024, 2, 29);
        auto year_later  = leap_feb29 + ::datetime::tenor("12M");
        auto result_leap = ::datetime::date(year_later).ymd();
        // Feb-29 + 12M clamps to Feb-28 in the non-leap target year 2025
        EXPECT_EQ(static_cast<int>((result_leap).year()), 2025);
        EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result_leap).month())), 2);
        EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result_leap).day())), 28);
    }

    // Test weekend detection with various weekend types
    {
        ::datetime::date friday(2023, 1, 6);
        ::datetime::date thursday(2023, 1, 5);

        // Test FRIDAY_SATURDAY weekend
        ::datetime::calendar_single fri_sat_cal(::datetime::weekend_enum::FRIDAY_SATURDAY);
        EXPECT_TRUE(fri_sat_cal.is_weekend(friday));
        EXPECT_FALSE(fri_sat_cal.is_weekend(thursday));

        // Test THURSDAY_FRIDAY weekend
        ::datetime::calendar_single thu_fri_cal(::datetime::weekend_enum::THURSDAY_FRIDAY);
        EXPECT_TRUE(thu_fri_cal.is_weekend(friday));
        EXPECT_TRUE(thu_fri_cal.is_weekend(thursday));
    }

    // Test boundary conditions and error scenarios
    {
        auto large_date   = ::datetime::date(2173, 10, 14);
        auto day_tenor    = ::datetime::tenor("1D");
        auto result_large = large_date + day_tenor;
        EXPECT_EQ(result_large, large_date + 1);

        auto small_date   = ::datetime::date(1899, 12, 31);
        auto result_small = small_date + day_tenor;
        EXPECT_EQ(result_small, small_date + 1);
    }

    END_LOG_TO_FILE_NAME(DatetimeHelper);

    END_TEST();
}
