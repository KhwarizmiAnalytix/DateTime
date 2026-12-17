// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <string>

#include "common/datetime_macros.h"
#include "date.h"
#include "datetimeTest.h"
#include "tenor/tenor.h"

using namespace datetime;

DATETIMETEST(Util, DatetimeHelper)
{
    START_LOG_TO_FILE(DatetimeHelper);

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

    END_LOG_TO_FILE(DatetimeHelper);

    END_TEST();
}
