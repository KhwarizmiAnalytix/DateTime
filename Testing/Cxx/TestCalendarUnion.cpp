// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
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
        if (cal->is_business_day(d))
        {
            return true;
        }
    }
    return false;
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

void expect_matches_reference(const dt::calendar& cal, const calendars_t& cals)
{
    const dt::date start(2023, 6, 1);
    for (int offset = 0; offset < 90; ++offset)
    {
        const dt::date d = start + offset;
        EXPECT_EQ(cal.is_business_day(d), ref_is_business_day(cals, d)) << d.to_string();
        EXPECT_EQ(cal.next_business_day(d), ref_step(cals, d, 1)) << d.to_string();
        EXPECT_EQ(cal.previous_business_day(d), ref_step(cals, d, -1)) << d.to_string();
        for (const int n : {-11, -3, -1, 0, 1, 2, 7, 13})
        {
            EXPECT_EQ(cal.add_business_days(d, n), ref_add(cals, d, n))
                << d.to_string() << " + " << n;
        }
        for (const int span : {-40, -6, 0, 1, 5, 9, 33})
        {
            EXPECT_EQ(cal.number_of_business_days(d, d + span), ref_count(cals, d, d + span))
                << d.to_string() << " span " << span;
        }
    }
}
}  // namespace

TEST(CalendarUnion, MatchingWeekendsPreserveLiveMembersAndCivilDays)
{
    for (const auto weekend : {dt::weekend_enum::NONE,
             dt::weekend_enum::SATURDAY_SUNDAY,
             dt::weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY})
    {
        auto a = std::make_shared<dt::calendar_single>(weekend, std::vector{MON_, WED_, SAT_});
        const calendars_t cals{
            a, make_cal(weekend, {MON_, THU_, SAT_}), make_cal(weekend, {MON_, TUE_, THU_})};
        const dt::calendar_sequence seq(cals);
        const dt::calendar_union    un(cals);
        const dt::date              from(2023, 7, 17, 17, 0, 1);
        const dt::date              end(2024, 7, 17, 9, 0, 0);
        for (int pass = 0; pass < 2; ++pass)
        {
            const dt::calendar_single joint(weekend,
                pass == 0 ? std::vector{MON_, TUE_, WED_, THU_, SAT_}
                          : std::vector{MON_, TUE_, THU_, FRI_, SAT_});
            const dt::calendar_single either(
                weekend, pass == 0 ? std::vector{MON_} : std::vector{THU_});
            EXPECT_EQ(
                seq.number_of_business_days(from, end), joint.number_of_business_days(from, end));
            EXPECT_EQ(
                un.number_of_business_days(end, from), either.number_of_business_days(end, from));
            for (int n : {-500, -8, 0, 8, 500})
            {
                EXPECT_EQ(seq.add_business_days(from, n), joint.add_business_days(from, n));
                EXPECT_EQ(un.add_business_days(from, n), either.add_business_days(from, n));
            }
            *a = dt::calendar_single(weekend, {THU_, FRI_});
        }
    }
}

TEST(CalendarUnion, MatchesDayByDayReference)
{
    const calendars_t cals = {
        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_, TUE_, dt::date(2023, 7, 4)}),
        make_cal(dt::weekend_enum::FRIDAY_SATURDAY, {TUE_, dt::date(2023, 8, 15)}),
        make_cal(dt::weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY, {WED_})};
    const dt::calendar_union un(cals);
    expect_matches_reference(un, cals);
    EXPECT_EQ(un.calendars().size(), 3U);
}

TEST(CalendarUnion, BusinessDayInAnyCalendar)
{
    const dt::calendar_union un(
        calendars_t{make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_, TUE_}),
            make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {TUE_, WED_})});

    // A holiday of only one calendar is still a business day of the union.
    EXPECT_TRUE(un.is_business_day(MON_));
    EXPECT_TRUE(un.is_business_day(WED_));
    // A holiday of both is not.
    EXPECT_FALSE(un.is_business_day(TUE_));
    EXPECT_FALSE(un.is_business_day(SAT_));
    EXPECT_EQ(un.next_business_day(TUE_), WED_);
    EXPECT_EQ(un.previous_business_day(TUE_), MON_);
    EXPECT_EQ(un.next_business_day(SAT_), MON_ + 7);
    EXPECT_EQ(un.add_business_days(MON_, 1), WED_);
    EXPECT_EQ(un.number_of_business_days(MON_, SAT_), 4);
    EXPECT_EQ(un.number_of_business_days(SAT_, MON_), -4);
    EXPECT_TRUE(un.has_holidays());
    EXPECT_TRUE(un.has_weekends());
}

TEST(CalendarUnion, WeekendOfEveryCalendarIsWeekend)
{
    const dt::calendar_union un(calendars_t{
        make_cal(dt::weekend_enum::FRIDAY_SATURDAY), make_cal(dt::weekend_enum::SATURDAY_SUNDAY)});

    EXPECT_FALSE(un.is_weekend(THU_));
    EXPECT_FALSE(un.is_weekend(FRI_));
    EXPECT_TRUE(un.is_weekend(SAT_));
    EXPECT_FALSE(un.is_weekend(SUN_));
    EXPECT_TRUE(un.has_weekends());
    EXPECT_FALSE(un.has_holidays());
    EXPECT_EQ(un.add_business_days(FRI_, 1), SUN_);

    // Weekends that never coincide leave the union without weekends.
    const dt::calendar_union disjoint(
        calendars_t{make_cal(dt::weekend_enum::SATURDAY), make_cal(dt::weekend_enum::SUNDAY)});
    EXPECT_FALSE(disjoint.has_weekends());
    EXPECT_EQ(disjoint.number_of_business_days_in_year(2023), 365);
}

TEST(CalendarUnion, HolidaysRequireDaysOffInEveryCalendar)
{
    const dt::calendar_union un(calendars_t{
        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_}), make_cal(dt::weekend_enum::NONE)});
    EXPECT_FALSE(un.has_holidays());
    EXPECT_FALSE(un.has_weekends());
    EXPECT_EQ(un.add_business_days(MON_, 10), MON_ + 10);
}

TEST(CalendarUnion, ComposesWithSequences)
{
    const calendars_t seq_cals = {make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_}),
        make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {TUE_})};
    const auto        seq      = dt::util::make_ptr_const<dt::calendar_sequence>(seq_cals);
    const calendars_t un_cals  = {seq, make_cal(dt::weekend_enum::FRIDAY_SATURDAY, {WED_})};
    const dt::ptr_const<dt::calendar> un = dt::util::make_ptr_const<dt::calendar_union>(un_cals);

    expect_matches_reference(*un, un_cals);
    EXPECT_TRUE(un->is_business_day(SUN_));
    EXPECT_TRUE(un->is_business_day(MON_));
}

TEST(CalendarUnion, FromRegisteredNames)
{
    // Business days: A all but MON_ and TUE_, B all but TUE_ and WED_, C all but SUN_.
    dt::calendar_registry::register_calendar(
        "CALUNI_A", make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {MON_, TUE_}));
    dt::calendar_registry::register_calendar(
        "CALUNI_B", make_cal(dt::weekend_enum::SATURDAY_SUNDAY, {TUE_, WED_}));
    dt::calendar_registry::register_calendar("CALUNI_C", make_cal(dt::weekend_enum::SUNDAY));

    const auto ab = dt::calendar_registry::from_string("CALUNI_A~CALUNI_B");
    const auto un = std::dynamic_pointer_cast<const dt::calendar_union>(ab);
    ASSERT_NE(un, nullptr);
    EXPECT_EQ(un->calendars().size(), 2U);
    EXPECT_EQ(un->calendars().front(), dt::calendar_registry::from_string("CALUNI_A"));
    EXPECT_TRUE(ab->is_business_day(MON_));
    EXPECT_FALSE(ab->is_business_day(TUE_));
    EXPECT_EQ(ab->next_business_day(TUE_), WED_);

    // Spaces and tabs around names and operators are ignored.
    const auto spaced = dt::calendar_registry::from_string("\tCALUNI_A  ~\tCALUNI_B ");
    EXPECT_NE(std::dynamic_pointer_cast<const dt::calendar_union>(spaced), nullptr);
    EXPECT_EQ(dt::calendar_registry::from_string(" CALUNI_A "),
        dt::calendar_registry::from_string("CALUNI_A"));

    // '+' binds tighter than '~': (A+B)~C.
    const auto mixed = dt::calendar_registry::from_string("CALUNI_A+CALUNI_B~CALUNI_C");
    const auto top   = std::dynamic_pointer_cast<const dt::calendar_union>(mixed);
    ASSERT_NE(top, nullptr);
    ASSERT_EQ(top->calendars().size(), 2U);
    EXPECT_NE(
        std::dynamic_pointer_cast<const dt::calendar_sequence>(top->calendars().front()), nullptr);
    EXPECT_TRUE(mixed->is_business_day(TUE_));   // C
    EXPECT_TRUE(mixed->is_business_day(SAT_));   // C
    EXPECT_FALSE(mixed->is_business_day(SUN_));  // weekend of all

    for (const char* names : {"~",
             "CALUNI_A~",
             "~CALUNI_A",
             "CALUNI_A~~CALUNI_B",
             "CALUNI_A~CALUNI_B+",
             "CALUNI_A+~CALUNI_B",
             "CALUNI_A~CALUNI_UNREGISTERED"})
    {
        EXPECT_ANY_THROW((void)dt::calendar_registry::from_string(names)) << names;
    }
    EXPECT_ANY_THROW(
        dt::calendar_registry::register_calendar("A~B", make_cal(dt::weekend_enum::NONE)));
}

TEST(CalendarRegistry, UnregisteredCalendarStaysUsableByItsHolders)
{
    const std::string name = "CALREG_REMOVED";
    dt::calendar_registry::register_calendar(name, make_cal(dt::weekend_enum::SATURDAY_SUNDAY));
    const auto held = dt::calendar_registry::from_string(name);

    dt::calendar_registry::unregister_calendar(name);
    EXPECT_FALSE(dt::calendar_registry::is_registered(name));
    EXPECT_ANY_THROW((void)dt::calendar_registry::from_string(name));
    EXPECT_TRUE(held->is_business_day(MON_));
    EXPECT_FALSE(held->is_business_day(SAT_));

    EXPECT_NO_THROW(dt::calendar_registry::unregister_calendar(name));  // already gone
}

TEST(CalendarUnion, InvalidDatesAndErrors)
{
    EXPECT_ANY_THROW(dt::calendar_union{calendars_t{}});
    EXPECT_ANY_THROW(dt::calendar_union{calendars_t{nullptr}});
    EXPECT_ANY_THROW(
        (dt::calendar_union{calendars_t{make_cal(dt::weekend_enum::SATURDAY), nullptr}}));

    const dt::calendar_union un(calendars_t{make_cal(dt::weekend_enum::SATURDAY_SUNDAY)});
    const dt::date           bad{};
    ASSERT_TRUE(bad.invalid());
    EXPECT_TRUE(un.next_business_day(bad).invalid());
    EXPECT_TRUE(un.previous_business_day(bad).invalid());
    EXPECT_TRUE(un.add_business_days(bad, 3).invalid());
    EXPECT_ANY_THROW((void)un.number_of_business_days(bad, MON_));
}
