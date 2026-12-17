// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "tenor/tenor.h"

#include <gtest/gtest.h>

#include <exception>
#include <vector>

namespace
{
namespace dt = datetime;

TEST(Standalone, TenorsFromCountAndUnit)
{
    EXPECT_EQ(dt::tenor(1, dt::tenor_unit_enum::MONTH).n(), 1);
    EXPECT_EQ(dt::tenor(2, dt::tenor_unit_enum::WEEK).to_string(), "2w");
}

TEST(Standalone, DateParsingValidatesInEveryBuildConfiguration)
{
    const auto january = dt::date::from_string("Jan2026");
    EXPECT_EQ(january.year(), 2026);
    EXPECT_EQ(january.month(), 1);
    for (const auto* invalid : {"2026-02-30", "2026-00-01", "202X-01-01"})
    {
        EXPECT_THROW((void)dt::date::from_string(invalid), std::exception) << invalid;
    }
}

TEST(Standalone, NamedCalendarsRequireExplicitHolidayData)
{
    const dt::date holiday(2026, 12, 25);
    constexpr auto name = "STANDALONE_TEST";
    dt::calendar_registry::register_calendar(name,
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{holiday}));
    const auto restored = dt::calendar_registry::from_string(name);
    dt::calendar_registry::unregister_calendar(name);
    EXPECT_FALSE(restored->is_business_day(holiday));
    EXPECT_EQ(restored->next_business_day(holiday), dt::date(2026, 12, 28));
    EXPECT_THROW((void)dt::calendar_registry::from_string(name), std::exception);
}
}  // namespace
