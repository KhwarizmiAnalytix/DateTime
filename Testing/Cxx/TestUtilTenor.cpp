// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <algorithm>
#include <cctype>
#include <string>

#include "common/datetime_macros.h"
#include "datetimeTest.h"
#include "tenor/tenor.h"

using namespace datetime;

DATETIMETEST(Util, Tenor)
{
    START_LOG_TO_FILE(Tenor);
    {
        auto t = ::datetime::tenor();
        EXPECT_EQ(t.n(), 0);
    }
    {
        std::string str("1d");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = ::datetime::tenor(1, ::datetime::tenor_unit_enum::DAY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "1d");
    }
    {
        std::string str("1w");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = ::datetime::tenor(1, ::datetime::tenor_unit_enum::WEEK);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "1w");
    }
    {
        std::string str("2w");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = ::datetime::tenor(2, ::datetime::tenor_unit_enum::WEEK);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "2w");
    }
    {
        std::string str("2m");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = ::datetime::tenor(2, ::datetime::tenor_unit_enum::MONTH);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "2m");
    }
    {
        std::string str("5d");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        int n = 5;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::DAY);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "5d");
    }
    {
        std::string str("8w");
        int         n = 8;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::WEEK);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), "8w");
    }
    {
        std::string str("8m");
        int         n = 8;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::MONTH);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), "8m");
    }
    {
        std::string str("8m");
        int         n = 8;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::MONTH);
        auto t2 = ::datetime::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), "8m");
    }
    {
        ::datetime::tenor t2;
        std::string       str("15y");
        int               n = 15;

        auto t1 = ::datetime::tenor(n, ::datetime::tenor_unit_enum::YEAR);
        t2      = ::datetime::tenor::from_string(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), "15y");
    }

    END_LOG_TO_FILE(Tenor);
    END_TEST();
}
