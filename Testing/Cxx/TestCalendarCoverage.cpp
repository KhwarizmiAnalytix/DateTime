// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <atomic>
#include <random>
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

// The same answers as the calendar it holds, from a type the combined calendars do not
// know: they then ask it one day at a time, which is the reference for their fast paths.
class opaque_calendar : public calendar
{
public:
    explicit opaque_calendar(ptr_const<calendar> held) : held_(std::move(held)) {}
    date add_business_days(const date& from, int n) const override
    {
        return held_->add_business_days(from, n);
    }
    bool is_business_day(const date& day) const override { return held_->is_business_day(day); }
    date next_business_day(const date& day) const override { return held_->next_business_day(day); }
    date previous_business_day(const date& day) const override
    {
        return held_->previous_business_day(day);
    }
    int number_of_business_days(const date& from, const date& to) const override
    {
        return held_->number_of_business_days(from, to);
    }
    bool is_weekend(const date& day) const override { return held_->is_weekend(day); }
    bool has_weekends() const override { return held_->has_weekends(); }
    bool has_holidays() const override { return held_->has_holidays(); }

private:
    ptr_const<calendar> held_;
};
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

TEST(CalendarCoverage, CombinationsDoNotCheckTheRange)
{
    const auto                             plain = open_weekdays();
    const std::vector<ptr_const<calendar>> members{january(), plain};
    const calendar_sequence                both(members);
    const calendar_union                   either(members);
    const date                             outside(2024, 2, 5);  // a Monday
    for (const calendar* combined :
        {static_cast<const calendar*>(&both), static_cast<const calendar*>(&either)})
    {
        EXPECT_TRUE(combined->is_business_day(outside));
        EXPECT_EQ(combined->next_business_day(outside - 1), outside);
        EXPECT_EQ(combined->previous_business_day(outside + 0), outside);
        EXPECT_EQ(combined->add_business_days(last_day, 1), date(2024, 2, 1));
        EXPECT_EQ(combined->number_of_business_days(first_day, date(2024, 3, 1)),
            plain->number_of_business_days(first_day, date(2024, 3, 1)));
    }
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

namespace
{
// A random combination twice over: fast_ as the combined calendars take it apart, and
// slow_ from the same holidays behind opaque_calendar, with no coverage.
struct calendar_pair
{
    ptr_const<calendar> fast_;
    ptr_const<calendar> slow_;
    bool                opens_a_weekday_{true};  // Here and in every combination below.
};

class calendar_trees
{
public:
    int pick(int low, int high) { return std::uniform_int_distribution<int>(low, high)(random_); }

    calendar_pair combination(int depth, bool any_open)
    {
        std::vector<ptr_const<calendar>> fast;
        std::vector<ptr_const<calendar>> slow;
        calendar_pair                    result;
        // Wide enough at times for more nodes than are resolved without allocating.
        const int size = pick(1, depth == 0 ? 6 : 3);
        for (int m = 0; m < size; ++m)
        {
            const auto member =
                depth < 3 && pick(0, 3) == 0 ? combination(depth + 1, !any_open) : single();
            fast.push_back(member.fast_);
            slow.push_back(member.slow_);
            result.opens_a_weekday_ &= member.opens_a_weekday_;
        }
        if (any_open)
        {
            result.fast_ = std::make_shared<calendar_union>(fast);
            result.slow_ = std::make_shared<calendar_union>(slow);
        }
        else
        {
            result.fast_ = std::make_shared<calendar_sequence>(fast);
            result.slow_ = std::make_shared<calendar_sequence>(slow);
        }
        bool open = false;
        for (int weekday = 0; weekday < 7; ++weekday)
        {
            open |= !result.slow_->is_weekend(origin_ + weekday);
        }
        result.opens_a_weekday_ &= open;
        // A wrapped member is read through; the root stays a combination.
        if (depth > 0)
        {
            result.fast_ = wrapped(result.fast_);
        }
        return result;
    }

    const date origin_{2024, 1, 1};

private:
    calendar_pair single()
    {
        const weekend_enum weekends[] = {weekend_enum::NONE,
            weekend_enum::SATURDAY_SUNDAY,
            weekend_enum::FRIDAY_SATURDAY,
            weekend_enum::SUNDAY,
            weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY};
        std::vector<date>  holidays;
        const int          dense = pick(0, 3) == 0 ? 2 : 20;
        for (int day = 0; day < 600; ++day)
        {
            if (pick(0, dense) == 0)
            {
                holidays.push_back(origin_ + day);
            }
        }
        const auto plain = calendar::from_holidays(weekends[pick(0, 4)], holidays);
        return {wrapped(plain), std::make_shared<opaque_calendar>(plain)};
    }

    // None, one or two coverages around @p held.
    ptr_const<calendar> wrapped(ptr_const<calendar> held)
    {
        for (int wrap = pick(-1, 2); wrap > 0; --wrap)
        {
            const date first = origin_ + pick(0, 250);
            held             = calendar::with_coverage(held, first, first + pick(0, 350));
        }
        return held;
    }

    std::mt19937 random_{20261230};  // NOLINT(bugprone-random-generator-seed): repeatable
};
}  // namespace

TEST(CalendarCoverage, CombinedCountsAndShiftsMatchTheDayByDayAnswers)
{
    calendar_trees trees;
    const date     origin   = trees.origin_;
    int            compared = 0;
    for (int round = 0; round < 300; ++round)
    {
        const auto pair      = trees.combination(0, round % 2 != 0);
        const auto quick     = pair.fast_.get();
        const auto reference = pair.slow_.get();
        for (int query = 0; query < 40; ++query)
        {
            const date day = origin + trees.pick(-20, 620);
            const date from(day.year(), day.month(), day.day(), trees.pick(0, 1) * 13, 0, 0);
            const date to = origin + trees.pick(-20, 620);
            const int  n  = trees.pick(0, 1) != 0 ? trees.pick(-6, 6) : trees.pick(-300, 300);
            ASSERT_EQ(quick->number_of_business_days(from, to),
                reference->number_of_business_days(from, to))
                << "round " << round << " count " << from.to_string() << " " << to.to_string();
            ASSERT_EQ(quick->is_business_day(from), reference->is_business_day(from));
            // Where some calendar never opens, the day-by-day search runs a century
            // before it fails.
            if (!pair.opens_a_weekday_)
            {
                continue;
            }
            ASSERT_EQ(quick->add_business_days(from, n), reference->add_business_days(from, n))
                << "round " << round << " shift " << from.to_string() << " " << n;
            ASSERT_EQ(quick->next_business_day(from), reference->next_business_day(from));
            ASSERT_EQ(quick->previous_business_day(from), reference->previous_business_day(from));
            ++compared;
        }
    }
    EXPECT_GT(compared, 5000);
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
