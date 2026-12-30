// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <atomic>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "calendar/calendar.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_union.h"
#include "datetimeTest.h"
#include "day_count_fraction/day_count_fraction.h"

using namespace datetime;

namespace
{
// Monday 2024-01-01 to Wednesday 2024-01-31, closed on the holidays of that month.
const date first_day(2024, 1, 1);
const date last_day(2024, 1, 31);

ptr_const<calendar> open_weekdays()
{
    return calendar::from_holidays(weekend_enum::SATURDAY_SUNDAY, {date(2024, 1, 15)});
}

ptr_const<calendar> january()
{
    return calendar::with_coverage(open_weekdays(), first_day, last_day);
}
}  // namespace

TEST(CalendarCoverage, AnswersAsItsCalendarInsideTheRange)
{
    const auto bounded = january();
    const auto plain   = open_weekdays();
    for (date day = first_day; day <= last_day; ++day)
    {
        EXPECT_EQ(bounded->is_business_day(day), plain->is_business_day(day));
    }
    // The interval ends the day after the range: it holds no day outside it.
    EXPECT_EQ(bounded->number_of_business_days(first_day, last_day + 1),
        plain->number_of_business_days(first_day, last_day + 1));
    EXPECT_EQ(bounded->business_days(first_day, last_day + 1),
        plain->business_days(first_day, last_day + 1));
    EXPECT_EQ(bounded->add_business_days(first_day - 1, 1), first_day);
    EXPECT_EQ(bounded->add_business_days(last_day + 1, -1), last_day);
}

TEST(CalendarCoverage, FailsForADayOutsideTheRange)
{
    const auto bounded = january();
    EXPECT_THROW((void)bounded->is_business_day(first_day - 1), std::invalid_argument);
    EXPECT_THROW((void)bounded->next_business_day(last_day + 1), std::invalid_argument);
    EXPECT_THROW((void)bounded->previous_business_day(first_day - 1), std::invalid_argument);
    EXPECT_THROW((void)bounded->add_business_days(last_day, 1), std::invalid_argument);
    EXPECT_THROW((void)bounded->add_business_days(first_day, -1), std::invalid_argument);
    EXPECT_THROW(
        (void)bounded->number_of_business_days(first_day, last_day + 2), std::invalid_argument);
    EXPECT_THROW((void)bounded->business_days(first_day - 1, last_day), std::invalid_argument);
    // A weekend is a rule, not data: it needs no range.
    EXPECT_TRUE(bounded->is_weekend(date(2030, 1, 5)));
}

TEST(CalendarCoverage, CombinationsKeepTheRange)
{
    const auto plain = calendar::from_holidays(weekend_enum::SATURDAY_SUNDAY);
    const std::vector<ptr_const<calendar>> members{january(), plain};
    const calendar_sequence                both(members);
    const calendar_union                   either(members);
    // Counts and lists up to the end of the range look at no later day.
    EXPECT_EQ(both.number_of_business_days(first_day, last_day + 1), 22);
    EXPECT_EQ(either.number_of_business_days(first_day, last_day + 1), 23);
    EXPECT_EQ(both.business_days(first_day, last_day + 1).size(), 22U);
    EXPECT_EQ(both.add_business_days(first_day, 21), last_day);
    EXPECT_THROW((void)both.add_business_days(first_day, 22), std::invalid_argument);
    EXPECT_THROW(
        (void)both.number_of_business_days(first_day, last_day + 3), std::invalid_argument);
}

TEST(CalendarCoverage, EqualByContentAndRejectsABadRange)
{
    const day_count_fraction one(day_count_fraction_enum::BUS_252, january());
    const day_count_fraction two(day_count_fraction_enum::BUS_252, january());
    const day_count_fraction wider(day_count_fraction_enum::BUS_252,
        calendar::with_coverage(open_weekdays(), first_day, last_day + 1));
    EXPECT_TRUE(one == two);
    EXPECT_EQ(one.hash(), two.hash());
    EXPECT_FALSE(one == wider);
    EXPECT_THROW(
        (void)calendar::with_coverage(nullptr, first_day, last_day), std::invalid_argument);
    EXPECT_THROW(
        (void)calendar::with_coverage(open_weekdays(), last_day, first_day), std::invalid_argument);
    EXPECT_THROW(
        (void)calendar::with_coverage(open_weekdays(), date{}, last_day), std::invalid_argument);
}

TEST(CalendarRegistration, SeveralCalendarsAreRegisteredTogetherOrNotAtAll)
{
    const auto a = open_weekdays();
    const auto b = january();
    calendar::register_calendars({"BATCH_A", "BATCH_B", "BATCH_A2"}, {a, b, a});
    EXPECT_EQ(calendar::from_string("BATCH_A"), a);
    EXPECT_EQ(calendar::from_string("BATCH_B"), b);
    EXPECT_EQ(a->to_string(), "BATCH_A");  // the first name, as one at a time
    for (const std::vector<std::string>& names : {std::vector<std::string>{"BATCH_C", "bad,name"},
             std::vector<std::string>{"BATCH_C", "BATCH_C"},
             std::vector<std::string>{"BATCH_C"}})
    {
        EXPECT_THROW(calendar::register_calendars(names, {a, a}), std::invalid_argument);
        EXPECT_FALSE(calendar::is_registered("BATCH_C"));
    }
    for (const char* name : {"BATCH_A", "BATCH_B", "BATCH_A2"})
    {
        calendar::unregister_calendar(name);
    }
}

TEST(CalendarRegistration, AReaderNeverSeesHalfAReload)
{
    const auto closed_on = [](int day)
    { return calendar::from_holidays(weekend_enum::NONE, {date(2024, 1, day)}); };
    calendar::register_calendars({"GEN_A", "GEN_B"}, {closed_on(1), closed_on(1)});
    std::atomic<bool> done{false};
    std::thread       writer(
        [&]
        {
            for (int i = 0; i < 50000; ++i)
            {
                const int day = 1 + i % 2;
                calendar::register_calendars({"GEN_A", "GEN_B"}, {closed_on(day), closed_on(day)});
            }
            done = true;
        });
    int mixed = 0;
    while (!done)
    {
        // Both calendars of one generation close the same day, so their union closes one.
        const auto combined = calendar::from_string("GEN_A~GEN_B");
        mixed += combined->number_of_business_days(date(2024, 1, 1), date(2024, 1, 3)) != 1;
    }
    writer.join();
    EXPECT_EQ(mixed, 0);
    calendar::unregister_calendar("GEN_A");
    calendar::unregister_calendar("GEN_B");
}
