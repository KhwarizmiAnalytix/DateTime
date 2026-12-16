// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_generator.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "date.h"

#include <gtest/gtest.h>

#include <vector>

namespace
{
namespace dt = datetime;
using dt::date;

// A test fixture for 2023 closures, independent of any market data service.
constexpr auto nyse_rules = R"(
    fixed 01-01 following
    nth 3 Mon 1
    nth 3 Mon 2
    easter -2
    last Mon 5
    fixed 06-19 nearest
    fixed 07-04 nearest
    nth 1 Mon 9
    nth 4 Thu 11
    fixed 12-25 nearest
)";

TEST(MarketHolidays, ObservedDatesAndBusinessDayShifts)
{
    const auto              holidays = dt::calendar_generator(nyse_rules).generate(2023, 2023);
    const std::vector<date> expected{{2023, 1, 2},
        {2023, 1, 16},
        {2023, 2, 20},
        {2023, 4, 7},
        {2023, 5, 29},
        {2023, 6, 19},
        {2023, 7, 4},
        {2023, 9, 4},
        {2023, 11, 23},
        {2023, 12, 25}};
    EXPECT_EQ(holidays, expected);
    const dt::calendar_single nyse(dt::weekend_enum::SATURDAY_SUNDAY, holidays);
    for (const auto& holiday : expected)
    {
        EXPECT_FALSE(nyse.is_business_day(holiday));
    }
    const date friday(2023, 1, 13);
    const date monday(2023, 1, 23);
    EXPECT_EQ(nyse.add_business_days(friday, 1), date(2023, 1, 17));
    EXPECT_EQ(nyse.add_business_days(friday, 5), monday);
    EXPECT_EQ(nyse.add_business_days(friday, -1), date(2023, 1, 12));
    EXPECT_EQ(nyse.number_of_business_days(friday, monday), 5);
    EXPECT_EQ(nyse.number_of_business_days(monday, friday), -5);
}

TEST(MarketHolidays, JointCalendarSkipsClosuresInEitherMarketAcrossYears)
{
    const auto nyse = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, dt::calendar_generator(nyse_rules).generate(2023, 2024));
    const auto london =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY,
            dt::calendar_generator(
                "fixed 12-25 following\nfixed 12-26 following\nfixed 01-01 following")
                .generate(2023, 2024));
    const dt::calendar_sequence joint({nyse, london});
    EXPECT_TRUE(london->is_business_day(date(2023, 7, 4)));
    EXPECT_FALSE(joint.is_business_day(date(2023, 7, 4)));
    EXPECT_TRUE(nyse->is_business_day(date(2023, 12, 26)));
    EXPECT_EQ(joint.add_business_days(date(2023, 12, 22), 1), date(2023, 12, 27));
    EXPECT_EQ(joint.add_business_days(date(2023, 12, 29), 1), date(2024, 1, 2));
}
}  // namespace
