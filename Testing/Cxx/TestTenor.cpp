// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <algorithm>
#include <cctype>
#include <string>

#include "common/datetime_macros.h"
#include "datetimeTest.h"
#include "tenor.h"

using namespace datetime;

DATETIMETEST(Date, Tenor)
{
    START_LOG_TO_FILE_NAME(Tenor);
    {
        auto t = ::datetime::tenor();
        EXPECT_EQ(t.n(), 0);
    }
    {
        std::string str("1d");
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        auto t1 = ::datetime::tenor(::datetime::frequency_enum::DAILY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("1w");
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        auto t1 = ::datetime::tenor(::datetime::frequency_enum::WEEKLY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("2w");
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        auto t1 = ::datetime::tenor(::datetime::frequency_enum::BIWEEKLY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "2w");
    }
    {
        std::string str("2m");
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        auto t1 = ::datetime::tenor(1, ::datetime::frequency_enum::BIMONTHLY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "2m");
    }
    {
        std::string str("5d");
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        int n = 5;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::DAY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("8w");
        int         n = 8;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::WEEK);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("8m");
        int         n = 8;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::MONTH);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("8m");
        int         n = 8;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::MONTH);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        ::datetime::tenor t2;
        std::string       str("15y");
        int               n = 15;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::YEAR);
        t2      = ::datetime::tenor::from_string(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);

        EXPECT_EQ(t1.to_string(), str);
    }

    // Test error handling for invalid tenor strings
    {
        // Test empty string
        try
        {
            auto t_empty = ::datetime::tenor("");
            EXPECT_TRUE(t_empty.empty());
        }
        catch (...)
        {
            SUCCEED() << "Invalid tenor rejected";
        }

        // Test invalid unit
        try
        {
            auto t_invalid = ::datetime::tenor("5X");
            EXPECT_TRUE(t_invalid.empty());
        }
        catch (...)
        {
            SUCCEED() << "Invalid tenor rejected";
        }

        // Test invalid number
        try
        {
            auto t_invalid_num = ::datetime::tenor("abcM");
            EXPECT_TRUE(t_invalid_num.empty());
        }
        catch (...)
        {
            SUCCEED() << "Invalid tenor rejected";
        }
    }

    // Test boundary values
    {
        auto t_large_day = ::datetime::tenor("365D");
        EXPECT_EQ(t_large_day.n(), 365);
        EXPECT_EQ(t_large_day.unit(), ::datetime::tenor_unit_enum::DAY);

        auto t_large_month = ::datetime::tenor("120M");
        EXPECT_EQ(t_large_month.n(), 120);
        EXPECT_EQ(t_large_month.unit(), ::datetime::tenor_unit_enum::MONTH);

        auto t_large_year = ::datetime::tenor("50Y");
        EXPECT_EQ(t_large_year.n(), 50);
        EXPECT_EQ(t_large_year.unit(), ::datetime::tenor_unit_enum::YEAR);
    }

    // Test negative tenors
    {
        auto t_neg_day = ::datetime::tenor("-30D");
        EXPECT_EQ(t_neg_day.n(), -30);
        EXPECT_EQ(t_neg_day.unit(), ::datetime::tenor_unit_enum::DAY);

        auto t_neg_month = ::datetime::tenor("-6M");
        EXPECT_EQ(t_neg_month.n(), -6);
        EXPECT_EQ(t_neg_month.unit(), ::datetime::tenor_unit_enum::MONTH);
    }

    // Test tenor comparison and arithmetic
    {
        auto t1 = ::datetime::tenor("3M");
        auto t2 = ::datetime::tenor("6M");
        auto t3 = ::datetime::tenor("3M");

        EXPECT_TRUE(t1.has_same_units(t2));
        EXPECT_TRUE(t1.has_same_units(t3));
        EXPECT_EQ(t1.compare(t2), -3);
        EXPECT_EQ(t1.compare(t3), 0);
        EXPECT_EQ(t2.compare(t1), 3);

        // Test negation operator
        auto t_neg = -t1;
        EXPECT_EQ(t_neg.n(), -3);
        EXPECT_EQ(t_neg.unit(), ::datetime::tenor_unit_enum::MONTH);
    }

    // Test month-based interval detection
    {
        auto t_day   = ::datetime::tenor("30D");
        auto t_week  = ::datetime::tenor("4W");
        auto t_month = ::datetime::tenor("3M");
        auto t_year  = ::datetime::tenor("2Y");

        EXPECT_FALSE(t_day.is_month_based_interval());
        EXPECT_FALSE(t_week.is_month_based_interval());
        EXPECT_TRUE(t_month.is_month_based_interval());
        EXPECT_TRUE(t_year.is_month_based_interval());
    }

    // Test conversion methods
    {
        auto t_month    = ::datetime::tenor("6M");
        auto months_opt = t_month.months();
        EXPECT_TRUE(months_opt.has_value());
        if (months_opt.has_value())
        {
            EXPECT_EQ(*months_opt, 6);
        }
        else
        {
            ADD_FAILURE() << "Expected an optional result value";
        }

        auto t_year          = ::datetime::tenor("2Y");
        auto months_opt_year = t_year.months();
        EXPECT_TRUE(months_opt_year.has_value());
        if (months_opt.has_value() && months_opt_year.has_value())
        {
            EXPECT_EQ(*months_opt_year, 24);
        }
        else
        {
            ADD_FAILURE() << "Expected an optional result value";
        }

        auto t_day    = ::datetime::tenor("30D");
        auto days_opt = t_day.days(true);  // strict mode
        EXPECT_TRUE(days_opt.has_value());
        if (days_opt.has_value())
        {
            EXPECT_EQ(*days_opt, 30);
        }
        else
        {
            ADD_FAILURE() << "Expected an optional result value";
        }

        auto t_week        = ::datetime::tenor("2W");
        auto days_opt_week = t_week.days(false);  // non-strict mode
        EXPECT_TRUE(days_opt_week.has_value());
        if (days_opt.has_value() && days_opt_week.has_value())
        {
            EXPECT_EQ(*days_opt_week, 14);
        }
        else
        {
            ADD_FAILURE() << "Expected an optional result value";
        }
    }

    END_LOG_TO_FILE_NAME(Tenor);
    END_TEST();
}

TEST(Tenor, FromStringRejectsMalformedNumber)
{
    EXPECT_ANY_THROW((void)::datetime::tenor("3oopsM"));
    EXPECT_ANY_THROW((void)::datetime::tenor("3 M"));
    EXPECT_ANY_THROW((void)::datetime::tenor("1.5Y"));
    EXPECT_ANY_THROW((void)::datetime::tenor("M"));

    EXPECT_EQ(::datetime::tenor("3M").n(), 3);
    EXPECT_EQ(::datetime::tenor("-2Y").n(), -2);
    EXPECT_EQ(::datetime::tenor("+10D").n(), 10);
}
