// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <stdexcept>
#include <string>
#include <string_view>

#include "common/datetime_macros.h"
#include "date.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Util, Datetime)
{
    START_LOG_TO_FILE(Datetime);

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

    bool check_failed = false;
    try
    {
        DATETIME_CHECK(false, "Formatted value {}", 42);
    }
    catch (const std::runtime_error& error)
    {
        check_failed = true;
        EXPECT_NE(
            std::string_view(error.what()).find("Formatted value 42"), std::string_view::npos);
    }
    EXPECT_TRUE(check_failed);

    END_LOG_TO_FILE(Datetime);
    END_TEST();
}
