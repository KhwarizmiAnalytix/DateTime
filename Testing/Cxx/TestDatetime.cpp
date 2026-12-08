// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <string>

#include "common/datetime_macros.h"
#include "date.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Date, Datetime)
{
    START_LOG_TO_FILE_NAME(Datetime);

    ::datetime::date d(2010, 3, 21);

    EXPECT_EQ(static_cast<int>((d.ymd()).year()), 2010);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d.ymd()).month())), 3);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d.ymd()).day())), 21);

    DATETIME_LOGF(INFO, "date : %s", d.to_string().c_str());

    d = ::datetime::date(2010, 3, 21);
    d += 1;
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d.ymd()).day())), 22);

    ++d;
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d.ymd()).day())), 23);

    --d;
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((d.ymd()).day())), 22);

    ::datetime::date rhs(2010, 3, 17);
    ::datetime::date lhs(2010, 3, 27);

    EXPECT_TRUE(rhs < lhs);
    EXPECT_TRUE(rhs <= lhs);
    EXPECT_TRUE(lhs == lhs);
    EXPECT_TRUE(lhs > rhs);
    EXPECT_TRUE(lhs >= rhs);
    EXPECT_TRUE(lhs != rhs);

    // Test invalid ::datetime::date handling
    {
        ::datetime::date d_invalid;
        EXPECT_TRUE(d_invalid.invalid());

        ::datetime::date d_valid(1899, 12, 31);
        EXPECT_FALSE(d_valid.invalid());
    }

    // Test weekday calculations
    {
        ::datetime::date jan_1_2000(2000, 1, 1);
        EXPECT_EQ(jan_1_2000.weekday(), std::chrono::Saturday);

        ::datetime::date jan_1_2001(2001, 1, 1);
        EXPECT_EQ(jan_1_2001.weekday(), std::chrono::Monday);
    }

    // Test previous_or_same and next_or_same
    {
        ::datetime::date wednesday(2022, 12, 28);

        // Test previous_or_same
        auto prev_monday = wednesday.previous_or_same(std::chrono::Monday);
        EXPECT_EQ(prev_monday.weekday(), std::chrono::Monday);
        EXPECT_EQ((wednesday - prev_monday).count(), 2);

        auto prev_tuesday = wednesday.previous_or_same(std::chrono::Tuesday);
        EXPECT_EQ(prev_tuesday.weekday(), std::chrono::Tuesday);
        EXPECT_EQ((wednesday - prev_tuesday).count(), 1);

        auto prev_wednesday = wednesday.previous_or_same(std::chrono::Wednesday);
        EXPECT_EQ(prev_wednesday.weekday(), std::chrono::Wednesday);
        EXPECT_EQ(prev_wednesday, wednesday);

        auto prev_thursday = wednesday.previous_or_same(std::chrono::Thursday);
        EXPECT_EQ(prev_thursday.weekday(), std::chrono::Thursday);

        auto prev_friday = wednesday.previous_or_same(std::chrono::Friday);
        EXPECT_EQ(prev_friday.weekday(), std::chrono::Friday);

        auto prev_saturday = wednesday.previous_or_same(std::chrono::Saturday);
        EXPECT_EQ(prev_saturday.weekday(), std::chrono::Saturday);

        auto prev_sunday = wednesday.previous_or_same(std::chrono::Sunday);
        EXPECT_EQ(prev_sunday.weekday(), std::chrono::Sunday);

        EXPECT_TRUE(prev_monday <= wednesday);

        auto same_wednesday = wednesday.previous_or_same(std::chrono::Wednesday);
        EXPECT_EQ(same_wednesday, wednesday);

        // Test next_or_same
        auto next_monday = wednesday.next_or_same(std::chrono::Monday);
        EXPECT_EQ(next_monday.weekday(), std::chrono::Monday);

        auto next_tuesday = wednesday.next_or_same(std::chrono::Tuesday);
        EXPECT_EQ(next_tuesday.weekday(), std::chrono::Tuesday);

        auto next_wednesday = wednesday.next_or_same(std::chrono::Wednesday);
        EXPECT_EQ(next_wednesday.weekday(), std::chrono::Wednesday);

        auto next_thursday = wednesday.next_or_same(std::chrono::Thursday);
        EXPECT_EQ(next_thursday.weekday(), std::chrono::Thursday);

        auto next_friday = wednesday.next_or_same(std::chrono::Friday);
        EXPECT_EQ(next_friday.weekday(), std::chrono::Friday);

        auto next_saturday = wednesday.next_or_same(std::chrono::Saturday);
        EXPECT_EQ(next_saturday.weekday(), std::chrono::Saturday);

        auto next_sunday = wednesday.next_or_same(std::chrono::Sunday);
        EXPECT_EQ(next_sunday.weekday(), std::chrono::Sunday);

        EXPECT_TRUE(next_friday >= wednesday);

        auto same_wednesday2 = wednesday.next_or_same(std::chrono::Wednesday);
        EXPECT_EQ(same_wednesday2, wednesday);
    }

    // Test ::datetime::date arithmetic and comparison
    {
        ::datetime::date base(2014, 12, 27);
        ::datetime::date later(2014, 12, 28);
        ::datetime::date earlier(2014, 12, 26);

        EXPECT_TRUE(base < later);
        EXPECT_TRUE(base > earlier);
        EXPECT_TRUE(base == base);
        EXPECT_TRUE(base != later);
        EXPECT_TRUE(base <= base);
        EXPECT_TRUE(base >= base);
        EXPECT_TRUE(later >= base);
        EXPECT_TRUE(earlier <= base);
    }

    // Test boundary conditions
    {
        ::datetime::date large_date(2173, 10, 14);
        EXPECT_FALSE(large_date.invalid());
        EXPECT_EQ(static_cast<int>((large_date.ymd()).year()), 2173);

        ::datetime::date small_date(1899, 12, 31);
        EXPECT_FALSE(small_date.invalid());
        EXPECT_EQ(static_cast<int>((small_date.ymd()).year()), 1899);
    }

    END_LOG_TO_FILE_NAME(Datetime);
    END_TEST();
}
