// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "date.h"

namespace dt = datetime;

namespace
{
using calendars_t = std::vector<dt::ptr_const<dt::calendar>>;

dt::ptr_const<dt::calendar> make_cal(
    dt::weekend_enum weekend, const std::vector<dt::date>& holidays = {})
{
    return dt::util::make_ptr_const<dt::calendar_single>(weekend, holidays);
}

// July 2023: Mon 17, Tue 18, Wed 19, Thu 20, Fri 21, Sat 22, Sun 23.
const dt::date MON_ = dt::date(2023, 7, 17);
const dt::date TUE_ = dt::date(2023, 7, 18);
const dt::date WED_ = dt::date(2023, 7, 19);
const dt::date THU_ = dt::date(2023, 7, 20);
const dt::date FRI_ = dt::date(2023, 7, 21);
const dt::date SAT_ = dt::date(2023, 7, 22);
const dt::date SUN_ = dt::date(2023, 7, 23);

// Day-by-day reference built only from the member calendars' is_business_day.
bool ref_is_business_day(const calendars_t& cals, const dt::date& d)
{
    for (const auto& cal : cals)
    {
        if (!cal->is_business_day(d))
        {
            return false;
        }
    }
    return true;
}

dt::date ref_step(const calendars_t& cals, dt::date d, int direction)
{
    while (!ref_is_business_day(cals, d))
    {
        d += direction;
    }
    return d;
}

dt::date ref_add(const calendars_t& cals, dt::date d, int n)
{
    const int direction = n > 0 ? 1 : -1;
    for (int i = 0; i < n * direction; ++i)
    {
        d = ref_step(cals, d + direction, direction);
    }
    return d;
}

int ref_count(const calendars_t& cals, const dt::date& from, const dt::date& to)
{
    int count = 0;
    for (dt::date d = from; d < to; ++d)
    {
        count += ref_is_business_day(cals, d) ? 1 : 0;
    }
    for (dt::date d = to; d < from; ++d)
    {
        count -= ref_is_business_day(cals, d) ? 1 : 0;
    }
    return count;
}

void expect_matches_reference(const dt::calendar& seq, const calendars_t& cals)
{
    const dt::date start(2023, 6, 1);
    for (int offset = 0; offset < 90; ++offset)
    {
        const dt::date d = start + offset;
        EXPECT_EQ(seq.is_business_day(d), ref_is_business_day(cals, d)) << d.to_string();
        EXPECT_EQ(seq.next_business_day(d), ref_step(cals, d, 1)) << d.to_string();
        EXPECT_EQ(seq.previous_business_day(d), ref_step(cals, d, -1)) << d.to_string();
        for (const int n : {-11, -3, -1, 0, 1, 2, 7, 13})
        {
            EXPECT_EQ(seq.add_business_days(d, n), ref_add(cals, d, n))
                << d.to_string() << " + " << n;
        }
        for (const int span : {-40, -6, 0, 1, 5, 9, 33})
        {
            EXPECT_EQ(seq.number_of_business_days(d, d + span), ref_count(cals, d, d + span))
                << d.to_string() << " span " << span;
        }
    }
}
}  // namespace

static void grouped_case_CalendarSequence_MatchesDayByDayReference()
{
    const calendars_t cals = {
        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_, dt::date(2023, 7, 4)}),
        make_cal(dt::weekend_enum::FRIDAY_SATURDAY, {TUE_, dt::date(2023, 8, 15)}),
        make_cal(dt::weekend_enum::NONE, {WED_, THU_, dt::date(2023, 7, 24)})};
    const dt::calendar_sequence seq(cals);
    expect_matches_reference(seq, cals);
    EXPECT_EQ(seq.calendars().size(), 3U);
}

static void grouped_case_CalendarSequence_HolidaysOfAnyCalendarAreHolidays()
{
    const dt::calendar_sequence seq(calendars_t{make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_}),
        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {TUE_}),
        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {WED_})});

    EXPECT_FALSE(seq.is_business_day(MON_));
    EXPECT_FALSE(seq.is_business_day(TUE_));
    EXPECT_FALSE(seq.is_business_day(WED_));
    EXPECT_TRUE(seq.is_business_day(THU_));
    EXPECT_EQ(seq.next_business_day(MON_), THU_);
    EXPECT_EQ(seq.previous_business_day(WED_), FRI_ - 7);
    EXPECT_EQ(seq.add_business_days(FRI_ - 7, 1), THU_);
    EXPECT_EQ(seq.number_of_business_days(MON_, SAT_), 2);
    EXPECT_EQ(seq.number_of_business_days(SAT_, MON_), -2);
    EXPECT_TRUE(seq.has_holidays());
    EXPECT_TRUE(seq.has_weekends());
}

static void grouped_case_CalendarSequence_WeekendOfAnyCalendarIsWeekend()
{
    const dt::calendar_sequence seq(calendars_t{make_cal(dt::weekend_enum::SATURDAY),
        make_cal(dt::weekend_enum::SUNDAY),
        make_cal(dt::weekend_enum::THURSDAY_FRIDAY)});

    EXPECT_FALSE(seq.is_weekend(WED_));
    EXPECT_TRUE(seq.is_weekend(THU_));
    EXPECT_TRUE(seq.is_weekend(FRI_));
    EXPECT_TRUE(seq.is_weekend(SAT_));
    EXPECT_TRUE(seq.is_weekend(SUN_));
    EXPECT_EQ(seq.add_business_days(WED_, 1), MON_ + 7);
    EXPECT_FALSE(seq.has_holidays());
}

static void grouped_case_CalendarSequence_NoWeekendsOrHolidays()
{
    const dt::calendar_sequence seq(calendars_t{make_cal(dt::weekend_enum::NONE)});
    EXPECT_FALSE(seq.has_weekends());
    EXPECT_FALSE(seq.has_holidays());
    EXPECT_EQ(seq.add_business_days(MON_, 10), MON_ + 10);
    EXPECT_EQ(seq.number_of_business_days_in_year(2023), 365);
}

static void grouped_case_CalendarSequence_NestedSequences()
{
    const calendars_t           inner_cals = {make_cal(dt::weekend_enum::SATURDAY, {MON_})};
    const auto                  inner = dt::util::make_ptr_const<dt::calendar_sequence>(inner_cals);
    const calendars_t           outer_cals = {inner, make_cal(dt::weekend_enum::SUNDAY, {TUE_})};
    const dt::calendar_sequence outer(outer_cals);

    EXPECT_EQ(outer.calendars().front(), inner);
    expect_matches_reference(outer, outer_cals);
}

static void grouped_case_CalendarSequence_UsedThroughBaseInterface()
{
    const calendars_t                 cals = {make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_}),
                        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {TUE_})};
    const dt::ptr_const<dt::calendar> cal  = dt::util::make_ptr_const<dt::calendar_sequence>(cals);
    EXPECT_EQ(cal->next_business_day(MON_), WED_);
    EXPECT_EQ(cal->number_of_business_days_in_year(2023), 260 - 2);
}

static void grouped_case_CalendarSequence_FromRegisteredNames()
{
    dt::calendar_registry::register_calendar(
        "CALSEQ_A", make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_}));
    dt::calendar_registry::register_calendar(
        "CALSEQ_B", make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {TUE_}));

    // One name is the registered calendar itself, a list a calendar_sequence.
    const auto a = dt::calendar_registry::from_string("CALSEQ_A");
    EXPECT_EQ(a->next_business_day(MON_), TUE_);
    EXPECT_EQ(a, dt::calendar_registry::from_string("CALSEQ_A"));

    const auto ab  = dt::calendar_registry::from_string("CALSEQ_A+CALSEQ_B");
    const auto seq = std::dynamic_pointer_cast<const dt::calendar_sequence>(ab);
    ASSERT_NE(seq, nullptr);
    EXPECT_EQ(seq->calendars().size(), 2U);
    EXPECT_EQ(ab->next_business_day(MON_), WED_);

    // to_string gives the text from_string reads back: the registered name or the expression.
    EXPECT_EQ(a->to_string(), "CALSEQ_A");
    EXPECT_EQ(ab->to_string(), "CALSEQ_A+CALSEQ_B");
    EXPECT_EQ(dt::calendar_registry::from_string("CALSEQ_A~CALSEQ_B+CALSEQ_A")->to_string(),
        "CALSEQ_A~CALSEQ_B+CALSEQ_A");
    EXPECT_TRUE(make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_})->to_string().empty());

    // A registered sequence stays a sequence, now under its name.
    dt::calendar_registry::register_calendar("CALSEQ_AB", ab);
    EXPECT_TRUE(dt::calendar_registry::is_registered("CALSEQ_AB"));
    EXPECT_EQ(dt::calendar_registry::from_string("CALSEQ_AB"), ab);
    EXPECT_EQ(ab->to_string(), "CALSEQ_AB");
}

TEST(CalendarSequence, Errors)
{
    dt::calendar_registry::register_calendar(
        "CALSEQ_A", make_cal(dt::weekend_enum::SATURDAY_SUNDAY));

    EXPECT_ANY_THROW(dt::calendar_sequence{calendars_t{}});
    EXPECT_ANY_THROW(dt::calendar_sequence{calendars_t{nullptr}});
    EXPECT_ANY_THROW(
        (dt::calendar_sequence{calendars_t{make_cal(dt::weekend_enum::SATURDAY), nullptr}}));

    for (const char* names : {"",
             "+",
             "CALSEQ_A+",
             "+CALSEQ_A",
             "CALSEQ_A++CALSEQ_A",
             "CALSEQ_A,CALSEQ_A",
             "CALSEQ_UNREGISTERED",
             "CALSEQ_A+CALSEQ_UNREGISTERED"})
    {
        EXPECT_ANY_THROW((void)dt::calendar_registry::from_string(names)) << names;
    }
    EXPECT_ANY_THROW(
        dt::calendar_registry::register_calendar("", make_cal(dt::weekend_enum::NONE)));
    EXPECT_ANY_THROW(
        dt::calendar_registry::register_calendar("A,B", make_cal(dt::weekend_enum::NONE)));
    EXPECT_ANY_THROW(
        dt::calendar_registry::register_calendar("A+B", make_cal(dt::weekend_enum::NONE)));
    EXPECT_ANY_THROW(dt::calendar_registry::register_calendar("CALSEQ_NULL", nullptr));
}

// Related cases share scenario-level test results; each helper keeps fatal failures local.
TEST(CalendarSequence, BusinessDayIntersectionRules)
{
    {
        SCOPED_TRACE("MatchesDayByDayReference");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_MatchesDayByDayReference());
    }
    {
        SCOPED_TRACE("HolidaysOfAnyCalendarAreHolidays");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_HolidaysOfAnyCalendarAreHolidays());
    }
    {
        SCOPED_TRACE("WeekendOfAnyCalendarIsWeekend");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_WeekendOfAnyCalendarIsWeekend());
    }
    {
        SCOPED_TRACE("NoWeekendsOrHolidays");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_NoWeekendsOrHolidays());
    }
}

TEST(CalendarSequence, CompositionAndBaseInterface)
{
    {
        SCOPED_TRACE("NestedSequences");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_NestedSequences());
    }
    {
        SCOPED_TRACE("UsedThroughBaseInterface");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_UsedThroughBaseInterface());
    }
}

TEST(CalendarSequence, NamedCalendarResolution)
{
    {
        SCOPED_TRACE("FromRegisteredNames");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CalendarSequence_FromRegisteredNames());
    }
}
