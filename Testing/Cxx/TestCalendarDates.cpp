// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_dates.h"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using datetime::calendar_dates;
using datetime::date;

static_assert(std::is_nothrow_move_constructible_v<calendar_dates>);
static_assert(std::is_nothrow_move_assignable_v<calendar_dates>);

TEST(CalendarDates, RelativeToAnyListedDay)
{
    const date           first(2027, 2, 4);
    const date           middle(2027, 3, 18);
    const date           last(2027, 4, 29);
    const calendar_dates events({first, middle, last});
    EXPECT_EQ(events.relative_date(first, 2), last);
    EXPECT_EQ(events.relative_date(middle, -1), first);
    EXPECT_EQ(events.relative_date(middle, 0), middle);
    EXPECT_EQ(events.relative_date(middle, 1), last);
    EXPECT_EQ(events.relative_date(last, -2), first);
    EXPECT_THROW((void)events.relative_date(first, -1), std::out_of_range);
    EXPECT_THROW((void)events.relative_date(last, 1), std::out_of_range);
}

TEST(CalendarDates, RequiresAnExistingReferenceEvenForZero)
{
    const date           first(2027, 2, 4);
    const date           last(2027, 4, 29);
    const calendar_dates events({first, last});
    for (const auto& missing : {first - 1, first + 1, last + 1, date{}})
    {
        for (const int shift : {-1, 0, 1})
        {
            EXPECT_THROW((void)events.relative_date(missing, shift), std::invalid_argument);
        }
    }
    const calendar_dates empty({});
    EXPECT_THROW((void)empty.relative_date(first, 0), std::invalid_argument);
}

TEST(CalendarDates, OwnsSortedUniqueCivilDaysIncludingWeekends)
{
    const date           leap_day(2024, 2, 29);
    const date           saturday(2024, 3, 2);
    const date           sunday(2024, 3, 3);
    std::vector<date>    input{leap_day, {2024, 3, 2, 23, 59, 59}, saturday, sunday, sunday};
    const auto           original = input;
    const calendar_dates events(input);
    EXPECT_EQ(input, original);
    input.clear();
    const date noon(2024, 3, 2, 12, 0, 0);
    EXPECT_EQ(events.relative_date(noon, -1), leap_day);
    EXPECT_EQ(events.relative_date(noon, 0), saturday);
    EXPECT_EQ(events.relative_date(noon, 1), sunday);
    EXPECT_THROW((void)events.relative_date(noon, 2), std::out_of_range);
}

TEST(CalendarDates, MovesVectorAndCalendarWhilePreservingUniqueDays)
{
    const date        day(2027, 3, 18);
    std::vector<date> input{day - 1, day - 1, {2027, 3, 18, 12, 0, 0}, day, day + 1, day + 1};
    calendar_dates    source(std::move(input));
    calendar_dates    moved(std::move(source));
    calendar_dates    events({});
    events = std::move(moved);

    EXPECT_EQ(events.relative_date(day, -1), day - 1);
    EXPECT_EQ(events.relative_date(day, 0), day);
    EXPECT_EQ(events.relative_date(day, 1), day + 1);
    EXPECT_THROW((void)events.relative_date(day, 2), std::out_of_range);
}

TEST(CalendarDates, ValidatesMovedInputAfterDuplicates)
{
    const date        day(2027, 3, 18);
    std::vector<date> invalid{day, day, day + 1, date{}};
    std::vector<date> descending{day, day, day + 1, day};
    EXPECT_THROW((void)calendar_dates(std::move(invalid)), std::invalid_argument);
    EXPECT_THROW((void)calendar_dates(std::move(descending)), std::invalid_argument);
}

TEST(CalendarDates, RejectsDescendingDaysAnywhereInTheInput)
{
    const date day(2027, 3, 18);
    EXPECT_THROW((void)calendar_dates({day, day - 1}), std::invalid_argument);
    EXPECT_THROW((void)calendar_dates({day - 2, day, day - 1, day + 1}), std::invalid_argument);
    EXPECT_THROW((void)calendar_dates({day, day, day + 2, day + 1}), std::invalid_argument);
}

TEST(CalendarDates, SingleDayAndExtremeIndices)
{
    const date           day(2027, 1, 1);
    const calendar_dates only({day});
    EXPECT_EQ(only.relative_date(day, 0), day);
    EXPECT_THROW((void)only.relative_date(day, std::numeric_limits<int>::min()), std::out_of_range);
    const calendar_dates pair({day - 1, day});
    EXPECT_THROW((void)pair.relative_date(day, std::numeric_limits<int>::max()), std::out_of_range);
}

TEST(CalendarDates, RejectsInvalidEventDates)
{
    const date day(2027, 1, 1);
    EXPECT_THROW((void)calendar_dates({date{}, day}), std::invalid_argument);
    EXPECT_THROW((void)calendar_dates({day, date{}}), std::invalid_argument);
}

TEST(CalendarDates, EveryReferenceAndTargetInEverySubsetOfAShortWindow)
{
    const date start(2026, 12, 29);
    for (unsigned mask = 1U; mask < 128; ++mask)
    {
        std::vector<date> dates;
        for (int i = 0; i < 7; ++i)
        {
            if ((mask & (1U << static_cast<unsigned>(i))) != 0)
            {
                dates.push_back(start + i);
            }
        }
        const calendar_dates events(dates);
        for (std::size_t i = 0; i < dates.size(); ++i)
        {
            for (std::size_t j = 0; j < dates.size(); ++j)
            {
                const int shift = static_cast<int>(j) - static_cast<int>(i);
                EXPECT_EQ(events.relative_date(dates[i], shift), dates[j]);
            }
        }
    }
}
}  // namespace
