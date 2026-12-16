// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_generator.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using datetime::calendar_generator;
using datetime::calendar_single;
using datetime::date;
using datetime::weekend_enum;

TEST(CalendarGenerator, USFD2026)
{
    const calendar_generator usfd(R"(
        fixed 01-01
        nth 3 Mon 1
        nth 3 Mon 2
        last Mon 5
        fixed 06-19
        fixed 07-04
        nth 1 Mon 9
        nth 2 Mon 10
        fixed 11-11
        nth 4 Thu 11
        fixed 12-25
    )");
    const std::vector<date>  expected{{2026, 1, 1},
         {2026, 1, 19},
         {2026, 2, 16},
         {2026, 5, 25},
         {2026, 6, 19},
         {2026, 7, 4},
         {2026, 9, 7},
         {2026, 10, 12},
         {2026, 11, 11},
         {2026, 11, 26},
         {2026, 12, 25}};
    const auto               holidays = usfd.generate(2026, 2026);
    EXPECT_EQ(holidays, expected);

    // July 4 falls on Saturday. Both surrounding weekdays remain open.
    const calendar_single calendar(weekend_enum::SATURDAY_SUNDAY, holidays);
    EXPECT_TRUE(calendar.is_business_day(date(2026, 7, 3)));
    EXPECT_TRUE(calendar.is_business_day(date(2026, 7, 6)));
}

TEST(CalendarGenerator, ExpandsMixedRulesIntoCalendarSingle)
{
    const calendar_generator generator(R"(
        # Example closures
        LAST Monday 5
        fixed 01-01 following  # New Year
        nth 3 MON 1
        Easter -2
        easter +1
        date 2023-06-19
        fixed 06-19
        nth 4 Thu 11
        exclude 2023-05-29
    )");
    const std::vector<date>  expected{
         {2023, 1, 2}, {2023, 1, 16}, {2023, 4, 7}, {2023, 4, 10}, {2023, 6, 19}, {2023, 11, 23}};
    const auto holidays = generator.generate(2023, 2023);
    EXPECT_EQ(holidays, expected);
    const calendar_single calendar(weekend_enum::SATURDAY_SUNDAY, holidays);
    EXPECT_EQ(calendar.add_business_days(date(2023, 4, 6), 1), date(2023, 4, 11));
    EXPECT_TRUE(calendar.is_business_day(date(2023, 5, 29)));
    const std::vector<date> next_year{{2024, 1, 1},
        {2024, 1, 15},
        {2024, 3, 29},
        {2024, 4, 1},
        {2024, 5, 27},
        {2024, 6, 19},
        {2024, 11, 28}};
    EXPECT_EQ(generator.generate(2024, 2024), next_year);
}

TEST(CalendarGenerator, ReservesWeekdaysBeforeWeekendSubstitutions)
{
    const calendar_generator generator(
        "fixed 12-26 following\r\nfixed 12-25 following\r\nfixed 12-25 following\r\n"
        "date 2021-12-27");
    const std::vector<date> expected{
        {2021, 12, 27}, {2021, 12, 28}, {2021, 12, 29}, {2022, 12, 26}, {2022, 12, 27}};
    EXPECT_EQ(generator.generate(2021, 2022), expected);
}

TEST(CalendarGenerator, FiltersByObservedYearInBothDirections)
{
    const calendar_generator january("fixed 01-01 nearest");
    EXPECT_EQ(january.generate(2021, 2021), (std::vector<date>{{2021, 1, 1}, {2021, 12, 31}}));
    EXPECT_TRUE(january.generate(2022, 2022).empty());
    EXPECT_EQ(january.generate(2023, 2023), (std::vector<date>{{2023, 1, 2}}));
    const calendar_generator december("fixed 12-31 following");
    EXPECT_EQ(december.generate(2023, 2023), (std::vector<date>{{2023, 1, 2}}));
}

TEST(CalendarGenerator, UsesSelectedWeekendAndKeepsUnadjustedDates)
{
    const calendar_generator generator(
        "fixed 01-05 preceding\nfixed 01-06\nfixed 01-07 following", weekend_enum::FRIDAY_SATURDAY);
    EXPECT_EQ(generator.generate(2024, 2024),
        (std::vector<date>{{2024, 1, 4}, {2024, 1, 6}, {2024, 1, 7}}));
    EXPECT_EQ(calendar_generator("easter following", weekend_enum::NONE).generate(2024, 2024),
        (std::vector<date>{{2024, 3, 31}}));
}

TEST(CalendarGenerator, SkipsMissingOccurrencesWithoutRollingIntoMarch)
{
    const calendar_generator generator("fixed 02-29\nnth 5 THU 2\nnth 5 Mon 2");
    EXPECT_EQ(generator.generate(2023, 2025), (std::vector<date>{{2024, 2, 29}}));
    EXPECT_TRUE(generator.generate(1900, 1900).empty());
    EXPECT_EQ(generator.generate(2000, 2000), (std::vector<date>{{2000, 2, 29}}));
    EXPECT_TRUE(calendar_generator(" # empty\n").generate(2024, 2024).empty());
}

TEST(CalendarGenerator, RejectsMalformedRulesWithLineNumber)
{
    for (const std::string bad : {"bogus",
             "fixed",
             "fixed 04-31",
             "fixed 01-01 maybe",
             "date 2023-02-29",
             "exclude 2024-1-1",
             "nth 0 MON 5",
             "nth 6 MON 5",
             "nth 1 MON 13",
             "last ABC 1",
             "easter 2x",
             "easter +-1",
             "easter 99999999999"})
    {
        try
        {
            (void)calendar_generator("fixed 12-25\n# comment\n" + bad);
            FAIL() << "Accepted " << bad;
        }
        catch (const std::invalid_argument& error)
        {
            EXPECT_NE(std::string(error.what()).find("line 3"), std::string::npos) << bad;
        }
    }
}

TEST(CalendarGenerator, ValidatesYearRange)
{
    const calendar_generator generator("fixed 03-01");
    EXPECT_THROW((void)generator.generate(2025, 2024), std::invalid_argument);
    EXPECT_THROW((void)generator.generate(0, 2025), std::invalid_argument);
    EXPECT_THROW((void)generator.generate(2025, 10000), std::invalid_argument);
    EXPECT_EQ(generator.generate(1, 9999).size(), 9999U);
}
}  // namespace
