// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "calendar/calendar.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "date.h"
#include "datetimeTest.h"
#include "datetimeTesting.h"
#include "tenor/tenor.h"

using namespace datetime;

namespace
{
int year = 2021;

auto valuation_date = ::datetime::date(year, 1, 19);

const std::vector<::datetime::date>& calendar_dates()
{
    static const std::vector<::datetime::date> dates{
        ::datetime::date(year, 1, 18),  // Monday
        ::datetime::date(year, 1, 25),  // Monday
        ::datetime::date(year, 2, 5),   // Friday
        ::datetime::date(year, 2, 20),  // Saturday
        ::datetime::date(year, 2, 28),  // Sunday
        ::datetime::date(year, 3, 2),   // Tuesday
        ::datetime::date(year, 3, 3),   // Wednesday
        ::datetime::date(year, 3, 4)    // Thursday
    };
    return dates;
}

/**
 * @brief Tests the functionality of a calendar object
 *
 * This function tests various aspects of the calendar behavior including:
 * - Business day identification
 * - Adding business days (positive and negative shifts)
 * - Counting business days between dates
 * - Calculating the number of business days in a year
 * - Leap year detection
 *
 * @param cal The calendar object to test
 * @return int Test result code (PASSED or FAILED)
 */
int test_calendar(const ptr_const<calendar>& cal)
{
    bool weekend     = cal->has_weekends();
    bool has_holiday = cal->has_holidays();

    // Test basic business day identification
    auto d = valuation_date;
    EXPECT_TRUE(cal->is_business_day(d));

    // Test that holiday is properly recognized when calendar contains holidays
    d = calendar_dates()[1];  // Monday
    if (has_holiday)
    {
        EXPECT_FALSE(cal->is_business_day(d));
    }

    // Test various business day shifts and business day counting.
    // Strata semantics: shift never counts its start and number_of_business_days
    // counts [start, end), so count(d, shift(d, n)) == n from a business day.
    // From a non-business day (d is a holiday here) a forward shift's count
    // is one short, since the start contributes nothing.
    const auto expected_count = [&](int n)
    { return (n > 0 && !cal->is_business_day(d)) ? n - 1 : n; };
    {
        int  shift = 7;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 7-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = -7;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 7-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = 6;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 6-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = -6;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 6-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = 5;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 5-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = -5;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 5-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = 30;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 30-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = -30;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 30-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = 326;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test long-term 326-day shift
        EXPECT_EQ(num, expected_count(shift));
    }
    {
        int  shift = -326;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative long-term 326-day shift
        EXPECT_EQ(num, expected_count(shift));
    }

    // Log business day information for this year
    DATETIME_LOGF(INFO,
        "Number of business days in year %d is: %d",
        year,
        cal->number_of_business_days_in_year(year));

    // Test leap year functionality
    EXPECT_FALSE(::datetime::calendar_single::is_leap_year(year));
    EXPECT_TRUE(::datetime::calendar_single::is_leap_year(2020));

    return ::datetime::datetimeTesting::PASSED_;
}
}  // namespace

DATETIMETEST(Util, Calendar)
{
    START_LOG_TO_FILE_NAME(Calendar);

    auto type = ::datetime::weekend_enum::NONE;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::FRIDAY_SATURDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::FRIDAY_SATURDAY_SUNDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::SATURDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::SATURDAY_SUNDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::SUNDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::THURSDAY_FRIDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::THURSDAY_FRIDAY_SATURDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY;
    {
        auto cal_h =
            ::datetime::util::make_ptr_const<::datetime::calendar_single>(type, calendar_dates());
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar_single>(type);
        test_calendar(cal_no_h);
    }

    // Testing the new weekend_enum functionality
    DATETIME_LOG(INFO, "Testing weekend_enum::SATURDAY calendar");
    auto cal_sat = ::datetime::util::make_ptr_const<::datetime::calendar_single>(
        ::datetime::weekend_enum::SATURDAY);

    // Check that only Saturday is a weekend day
    auto saturday = ::datetime::date(year, 2, 20);  // Saturday
    auto sunday   = ::datetime::date(year, 2, 21);  // Sunday
    EXPECT_FALSE(cal_sat->is_business_day(saturday));
    EXPECT_TRUE(cal_sat->is_business_day(sunday));

    DATETIME_LOG(INFO, "Testing weekend_enum::SUNDAY calendar");
    auto cal_sun = ::datetime::util::make_ptr_const<::datetime::calendar_single>(
        ::datetime::weekend_enum::SUNDAY);

    // Check that only Sunday is a weekend day
    EXPECT_TRUE(cal_sun->is_business_day(saturday));
    EXPECT_FALSE(cal_sun->is_business_day(sunday));

    DATETIME_LOG(INFO, "Testing weekend_enum::SATURDAY_SUNDAY calendar");
    auto cal_sat_sun = ::datetime::util::make_ptr_const<::datetime::calendar_single>(
        ::datetime::weekend_enum::SATURDAY_SUNDAY);

    // Check that both Saturday and Sunday are weekend days
    EXPECT_FALSE(cal_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(cal_sat_sun->is_business_day(sunday));

    // Test the FRIDAY_SATURDAY weekend type
    DATETIME_LOG(INFO, "Testing weekend_enum::FRIDAY_SATURDAY calendar");
    auto cal_fri_sat = ::datetime::util::make_ptr_const<::datetime::calendar_single>(
        ::datetime::weekend_enum::FRIDAY_SATURDAY);

    // Set up days for testing
    auto friday = ::datetime::date(year, 2, 19);  // Friday
    auto monday = ::datetime::date(year, 2, 22);  // Monday

    // Check that Friday and Saturday are weekend days but Sunday is not
    EXPECT_FALSE(cal_fri_sat->is_business_day(friday));
    EXPECT_FALSE(cal_fri_sat->is_business_day(saturday));
    EXPECT_TRUE(cal_fri_sat->is_business_day(sunday));
    EXPECT_TRUE(cal_fri_sat->is_business_day(monday));

    // Test the THURSDAY_FRIDAY weekend type
    DATETIME_LOG(INFO, "Testing weekend_enum::THURSDAY_FRIDAY calendar");
    auto cal_thu_fri = ::datetime::util::make_ptr_const<::datetime::calendar_single>(
        ::datetime::weekend_enum::THURSDAY_FRIDAY);

    // Set up Thursday for testing
    auto thursday = ::datetime::date(year, 2, 18);  // Thursday

    // Check that Thursday and Friday are weekend days but Saturday and Sunday are not
    EXPECT_FALSE(cal_thu_fri->is_business_day(thursday));
    EXPECT_FALSE(cal_thu_fri->is_business_day(friday));
    EXPECT_TRUE(cal_thu_fri->is_business_day(saturday));
    EXPECT_TRUE(cal_thu_fri->is_business_day(sunday));

    // Test adding business days with different weekend configurations
    // With SATURDAY as weekend, adding 1 business day to Friday should be Sunday
    auto next_day = cal_sat->add_business_days(friday, 1);
    EXPECT_EQ(next_day, sunday);

    // With SUNDAY as weekend, adding 1 business day to Friday should be Saturday
    next_day = cal_sun->add_business_days(friday, 1);
    EXPECT_EQ(next_day, saturday);

    // With SATURDAY_SUNDAY as weekend, adding 1 business day to Friday should be Monday
    next_day = cal_sat_sun->add_business_days(friday, 1);
    EXPECT_EQ(next_day, monday);

    // With FRIDAY_SATURDAY as weekend, adding 1 business day to Thursday should be Sunday
    next_day = cal_fri_sat->add_business_days(thursday, 1);
    EXPECT_EQ(next_day, sunday);

    // With THURSDAY_FRIDAY as weekend, adding 1 business day to Wednesday should be Saturday
    auto wednesday = ::datetime::date(year, 2, 17);  // Wednesday
    next_day       = cal_thu_fri->add_business_days(wednesday, 1);
    EXPECT_EQ(next_day, saturday);

    // Test merging calendars with different weekend types
    DATETIME_LOG(INFO, "Testing merged calendars with different weekend types");
    auto merged_sat_sun = ::datetime::util::make_ptr_const<::datetime::calendar_sequence>(
        std::vector<::datetime::ptr_const<::datetime::calendar>>{cal_sat, cal_sun});

    // Merged calendar should treat both Saturday and Sunday as weekends
    EXPECT_FALSE(merged_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(merged_sat_sun->is_business_day(sunday));

    // Test merging calendars with FRIDAY_SATURDAY and SUNDAY weekend types
    auto merged_fri_sat_sun = ::datetime::util::make_ptr_const<::datetime::calendar_sequence>(
        std::vector<::datetime::ptr_const<::datetime::calendar>>{cal_fri_sat, cal_sun});

    // Merged calendar should treat Friday, Saturday and Sunday as weekends
    EXPECT_FALSE(merged_fri_sat_sun->is_business_day(friday));
    EXPECT_FALSE(merged_fri_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(merged_fri_sat_sun->is_business_day(sunday));

    // Test merging calendars with THURSDAY_FRIDAY and SATURDAY_SUNDAY weekend types
    DATETIME_LOG(INFO, "Testing merging of THURSDAY_FRIDAY and SATURDAY_SUNDAY weekend types");
    auto merged_thu_fri_sat_sun = ::datetime::util::make_ptr_const<::datetime::calendar_sequence>(
        std::vector<::datetime::ptr_const<::datetime::calendar>>{cal_thu_fri, cal_sat_sun});

    // Merged calendar should treat Thursday, Friday, Saturday and Sunday as weekends
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(thursday));
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(friday));
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(sunday));
    EXPECT_TRUE(merged_thu_fri_sat_sun->is_business_day(monday));

    // Test that the merging properly combines bitwise enum values rather than just using the first
    // calendar's weekend type
    auto wednesday_for_test = ::datetime::date(year, 2, 24);  // another Wednesday

    // In this merged calendar, 4 days should be added to Wednesday to get to Tuesday
    // (skipping Thursday, Friday, Saturday, and Sunday)
    next_day             = merged_thu_fri_sat_sun->add_business_days(wednesday_for_test, 1);
    auto monday_for_test = ::datetime::date(year, 3, 1);  // Tuesday (March 2)
    auto tuesday         = ::datetime::date(year, 3, 2);  // Tuesday (March 2)
    EXPECT_EQ(next_day, monday_for_test);

    next_day = merged_thu_fri_sat_sun->add_business_days(wednesday_for_test, 2);
    EXPECT_EQ(next_day, tuesday);

    auto cal3_empty = ::datetime::util::make_ptr_const<::datetime::calendar_single>();

    auto d1 = cal3_empty->add_business_days(valuation_date, 2);
    EXPECT_EQ(d1, valuation_date + 2);

    d1 = cal3_empty->add_business_days(valuation_date, -2);
    EXPECT_EQ(d1, valuation_date - 2);

    // Serialization not available in this build
    // ::datetime::calendar::write_to_json("calendar.json", cal_sat_sun);
    // auto cal_json = ::datetime::calendar::read_from_json("calendar.json");
    // EXPECT_TRUE(cal_json.get() != nullptr);
    // ::datetime::calendar::write_to_binary("calendar.bin", cal_sat_sun);
    // auto cal_binary = ::datetime::calendar::read_from_binary("calendar.bin");
    // EXPECT_TRUE(cal_binary.get() != nullptr);

    END_LOG_TO_FILE_NAME(Calendar);
    END_TEST();
}

namespace
{
// The definitions of a shift and of a count, one calendar day at a time. xbench compares
// both with Strata.
date reference_shift(const calendar& cal, date d, int n)
{
    for (; n > 0; --n)
    {
        d = cal.next_business_day(d + 1);
    }
    for (; n < 0; ++n)
    {
        d = cal.previous_business_day(d - 1);
    }
    return d;
}

int reference_count(const calendar& cal, const date& from, const date& to)
{
    int count = 0;
    for (date d = from; d < to; ++d)
    {
        count += cal.is_business_day(d) ? 1 : 0;
    }
    return count;
}
}  // namespace

TEST(Calendar, TimeOfDayDoesNotHideAHoliday)
{
    // 1 Jan 2026 is a Thursday. The holiday is stored with a clock and queried at another.
    const calendar_single cal(weekend_enum::SATURDAY_SUNDAY, {date(2026, 1, 1, 15, 0, 0)});
    const date            morning(2026, 1, 1, 9, 30, 0);
    const date            plain(2026, 1, 1);

    EXPECT_FALSE(cal.is_business_day(morning));
    EXPECT_EQ(cal.is_business_day(morning), cal.is_business_day(plain));
    EXPECT_EQ(cal.number_of_business_days(morning, date(2026, 1, 1, 18, 0, 0)), 0);
    EXPECT_EQ(cal.number_of_business_days(morning, date(2026, 1, 5, 18, 0, 0)),
        cal.number_of_business_days(plain, date(2026, 1, 5)));
    EXPECT_EQ(cal.add_business_days(morning, 1), date(2026, 1, 2, 9, 30, 0));

    const calendar_sequence seq(
        {util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY)});
    EXPECT_EQ(
        seq.number_of_business_days(date(2026, 1, 5, 9, 0, 0), date(2026, 1, 5, 17, 0, 0)), 0);
    EXPECT_EQ(seq.number_of_business_days(date(2026, 1, 5, 9, 0, 0), date(2026, 1, 6, 17, 0, 0)),
        seq.number_of_business_days(date(2026, 1, 5), date(2026, 1, 6)));
}

TEST(Calendar, AddBusinessDaysAndCountMatchDayByDayReference)
{
    // Holidays on weekdays, on weekends and in a consecutive block, which
    // stress the week-jump path in add_business_days.
    const std::vector<date> holidays{date(2026, 1, 1),
        date(2026, 4, 3),
        date(2026, 4, 6),
        date(2026, 5, 25),
        date(2026, 7, 4),
        date(2026, 8, 31),
        date(2026, 12, 24),
        date(2026, 12, 25),
        date(2026, 12, 28),
        date(2026, 12, 29),
        date(2026, 12, 30),
        date(2026, 12, 31),
        date(2027, 1, 1),
        date(2027, 1, 4),
        date(2027, 3, 26),
        date(2027, 3, 27)};

    const std::vector<calendar_single> calendars{
        calendar_single(weekend_enum::SATURDAY_SUNDAY),
        calendar_single(weekend_enum::SATURDAY_SUNDAY, holidays),
        calendar_single(weekend_enum::FRIDAY_SATURDAY, holidays),
        calendar_single(weekend_enum::SUNDAY, holidays),
        calendar_single(weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY, holidays),
        calendar_single(weekend_enum::NONE, holidays),
    };

    std::vector<int> offsets;
    for (int n = -25; n <= 25; ++n)
    {
        offsets.push_back(n);
    }
    for (int n : {60, 100, 252, 326})
    {
        offsets.push_back(n);
        offsets.push_back(-n);
    }

    int mismatches = 0;
    for (const auto& cal : calendars)
    {
        for (date start(2026, 1, 1); start <= date(2026, 12, 31); ++start)
        {
            for (int n : offsets)
            {
                const date expected = reference_shift(cal, start, n);
                const date actual   = cal.add_business_days(start, n);
                if (actual != expected && ++mismatches <= 10)
                {
                    ADD_FAILURE() << "add_business_days(" << start.to_string() << ", " << n
                                  << ") = " << actual.to_string() << ", expected "
                                  << expected.to_string();
                }

                const int expected_count = n >= 0 ? reference_count(cal, start, expected)
                                                  : -reference_count(cal, expected, start);
                const int actual_count   = cal.number_of_business_days(start, expected);
                if (actual_count != expected_count && ++mismatches <= 10)
                {
                    ADD_FAILURE() << "number_of_business_days(" << start.to_string() << ", "
                                  << expected.to_string() << ") = " << actual_count << ", expected "
                                  << expected_count;
                }
            }
        }
    }
    EXPECT_EQ(mismatches, 0);
}

// The state a calendar is built from can be read back (the Python bindings pickle with it).
TEST(Calendar, SingleCalendarExposesItsWeekendAndHolidays)
{
    const calendar_single calendar(weekend_enum::FRIDAY_SATURDAY,
        {::datetime::date(2026, 12, 25),
            ::datetime::date(2026, 1, 1),
            ::datetime::date(2026, 1, 1)});
    EXPECT_EQ(calendar.weekend_type(), weekend_enum::FRIDAY_SATURDAY);
    const std::vector<::datetime::date> expected = {
        ::datetime::date(2026, 1, 1), ::datetime::date(2026, 12, 25)};
    EXPECT_EQ(calendar.dates(), expected);  // sorted, without the duplicate

    const calendar_single rebuilt(calendar.weekend_type(), calendar.dates());
    for (auto day = ::datetime::date(2026, 12, 20); day < ::datetime::date(2027, 1, 5); day += 1)
    {
        EXPECT_EQ(rebuilt.is_business_day(day), calendar.is_business_day(day));
    }
}

// Lookups read one bit per day over the span of the holidays, or search them when that span is
// too long. Every day must agree with the definition: neither a weekend day nor in dates().
TEST(Calendar, SingleCalendarLookupsMatchItsDefinitionAcrossTheHolidaySpan)
{
    const std::vector<std::vector<::datetime::date>> holiday_lists = {{},
        {{2026, 3, 4}},
        // 63, 64 and 65 days apart: the ends of a 64-day word.
        {{2026, 1, 1}, {2026, 3, 5}, {2026, 3, 6}, {2026, 3, 7}},
        // Longer than 400 years.
        {{1700, 1, 1}, {2026, 1, 1}, {2026, 3, 5}, {2300, 1, 1}}};
    for (const auto weekend : {weekend_enum::NONE,
             weekend_enum::SATURDAY,
             weekend_enum::SUNDAY,
             weekend_enum::SATURDAY_SUNDAY,
             weekend_enum::FRIDAY_SATURDAY,
             weekend_enum::THURSDAY_FRIDAY,
             weekend_enum::FRIDAY_SATURDAY_SUNDAY,
             weekend_enum::THURSDAY_FRIDAY_SATURDAY,
             weekend_enum::THURSDAY_FRIDAY_SUNDAY,
             weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY})
    {
        for (const auto& holidays : holiday_lists)
        {
            calendar_single       replaced(weekend_enum::NONE, {{2026, 2, 2}});
            const calendar_single built(weekend, holidays);
            replaced = built;  // Assignment replaces the lookup with the holidays.
            for (const calendar_single* calendar : {&built, &std::as_const(replaced)})
            {
                const auto open = [&](const ::datetime::date& day)
                {
                    return !calendar->is_weekend(day) &&
                           std::find(holidays.begin(), holidays.end(), day) == holidays.end();
                };
                for (::datetime::date day(2025, 12, 1); day < ::datetime::date(2026, 6, 1); ++day)
                {
                    ASSERT_EQ(calendar->is_business_day(day), open(day)) << day;
                    // The time of day does not hide a holiday.
                    ASSERT_EQ(calendar->is_business_day(
                                  ::datetime::date(day.year(), day.month(), day.day(), 9, 30, 0)),
                        open(day))
                        << day;
                    auto next = day;
                    while (!open(next))
                    {
                        ++next;
                    }
                    ASSERT_EQ(calendar->next_business_day(day), next) << day;
                    auto previous = day;
                    while (!open(previous))
                    {
                        --previous;
                    }
                    ASSERT_EQ(calendar->previous_business_day(day), previous) << day;
                }
            }
        }
    }
}

// Shifts read 64 days at a time. Walk across every edge of that window: the ends of the holiday
// span, closures longer than a window, and days before 1970, whose serials are negative.
TEST(Calendar, SingleCalendarShiftsMatchDayByDaySteps)
{
    using ::datetime::date;
    std::vector<date> closure{{1969, 6, 2}, {1970, 6, 1}};
    for (date day(1969, 12, 1); day < date(1970, 4, 20); ++day)
    {
        closure.push_back(day);
    }
    auto sparse = closure;
    sparse.insert(sparse.end(), {{1500, 1, 1}, {2000, 1, 3}});  // Too long for one bit per day.
    for (const auto weekend : {weekend_enum::NONE,
             weekend_enum::SATURDAY_SUNDAY,
             weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY})
    {
        for (const auto& holidays : {std::vector<date>{}, closure, sparse})
        {
            const calendar_single calendar(weekend, holidays);
            for (date day(1969, 2, 1, 9, 30, 0); day < date(1970, 10, 1); ++day)
            {
                for (const int direction : {-1, 1})
                {
                    auto expected = day;
                    for (int n = 1; n <= 8; ++n)
                    {
                        do
                        {
                            expected += direction;
                        } while (!calendar.is_business_day(expected));
                        ASSERT_EQ(calendar.add_business_days(day, direction * n), expected)
                            << day << " by " << direction * n;
                    }
                }
            }
        }
    }
}

TEST(Calendar, BusinessDaysListsTheOpenDaysOfAHalfOpenInterval)
{
    using ::datetime::date;
    const auto single = util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY,
        std::vector<date>{{2025, 12, 25}, {2025, 12, 26}, {2026, 1, 1}, {2026, 1, 6}});
    const auto other  = util::make_ptr_const<calendar_single>(
        weekend_enum::FRIDAY_SATURDAY, std::vector<date>{{2025, 12, 31}, {2026, 1, 6}});
    const std::vector<ptr_const<calendar>> calendars{single,
        other,
        util::make_ptr_const<calendar_single>(),
        util::make_ptr_const<calendar_sequence>(std::vector<ptr_const<calendar>>{single, other}),
        util::make_ptr_const<calendar_union>(std::vector<ptr_const<calendar>>{single, other})};
    const date                             first(2025, 12, 20, 9, 30, 0);
    for (const auto& calendar : calendars)
    {
        for (int from = 0; from < 25; ++from)
        {
            for (int to = 0; to < 25; ++to)
            {
                std::vector<date> expected;
                for (int i = from; i < to; ++i)
                {
                    if (calendar->is_business_day(first + i))
                    {
                        expected.push_back(first + i);
                    }
                }
                ASSERT_EQ(calendar->business_days(first + from, first + to), expected)
                    << from << " to " << to;
            }
        }
        EXPECT_THROW((void)calendar->business_days(date(), first), std::invalid_argument);
        EXPECT_THROW((void)calendar->business_days(first, date()), std::invalid_argument);
    }
}

// Counts and shifts skip over days; a walk over every day is the reference. Weekends differ
// between members, ranges leave the span of the holidays, and one calendar spans too many
// years for a bit per day.
TEST(CalendarDayByDayReference, CountsAndShiftsAgreeWithAWalkOverEveryDay)
{
    using namespace datetime;
    // A fixed seed, so that a failure reproduces.
    std::mt19937 random(20261230);  // NOLINT(bugprone-random-generator-seed)
    const auto   draw = [&random](int low, int high)
    { return std::uniform_int_distribution<int>(low, high)(random); };
    const date origin(2024, 1, 1);

    const auto single = [&](bool sparse) -> ptr_const<calendar>
    {
        std::vector<date> holidays;
        const int         count = draw(0, 120);
        holidays.reserve(static_cast<std::size_t>(count) + 2);
        for (int i = 0; i < count; ++i)
        {
            holidays.push_back(origin + draw(-700, 1400));
        }
        if (sparse)
        {
            holidays.push_back(date(1500, 3, 1));
            holidays.push_back(date(2500, 3, 1));
        }
        return util::make_ptr_const<calendar_single>(
            static_cast<weekend_enum>(draw(0, 9)), holidays);
    };

    for (int round = 0; round < 200; ++round)
    {
        std::vector<ptr_const<calendar>> members;
        const int                        size = draw(1, 3);
        members.reserve(static_cast<std::size_t>(size));
        for (int i = 0; i < size; ++i)
        {
            members.push_back(single(round % 17 == 0 && i == 0));
        }
        const std::vector<ptr_const<calendar>> calendars{members.front(),
            util::make_ptr_const<calendar_sequence>(members),
            util::make_ptr_const<calendar_union>(members)};
        for (const auto& cal : calendars)
        {
            const date from     = origin + draw(-1500, 2200);
            const date to       = from + draw(-900, 900);
            int        expected = 0;
            for (date day = std::min(from, to); day < std::max(from, to); ++day)
            {
                expected += cal->is_business_day(day) ? 1 : 0;
            }
            ASSERT_EQ(cal->number_of_business_days(from, to), to < from ? -expected : expected)
                << round << " " << from.to_string() << " " << to.to_string();

            // A sequence of unlike weekends can open no day at all.
            if (cal->number_of_business_days(from, from + 800) < 100 ||
                cal->number_of_business_days(from - 800, from) < 100)
            {
                continue;
            }
            const int n         = draw(-60, 60);
            const int direction = n < 0 ? -1 : 1;
            date      walked    = from;
            for (int left = std::abs(n); left > 0;)
            {
                walked += direction;
                left -= cal->is_business_day(walked) ? 1 : 0;
            }
            ASSERT_EQ(cal->add_business_days(from, n), walked)
                << round << " " << from.to_string() << " " << n;
        }
    }
}

// Saturday/Sunday and Thursday/Friday together open every day of the week, so eight days fit
// into the eight that are left.
TEST(CalendarDayByDayReference, UnionOfUnlikeWeekendsOpensEveryDayNearTheLimit)
{
    using namespace datetime;
    const calendar_union either(std::vector<ptr_const<calendar>>{
        util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY),
        util::make_ptr_const<calendar_single>(weekend_enum::THURSDAY_FRIDAY)});
    EXPECT_EQ(either.add_business_days(date(32767, 12, 23), 8), date(32767, 12, 31));
}

namespace
{
// A custom calendar whose "next" and "previous" business days are a fixed number of days
// from the date asked: every one of these breaks the calendar contract.
class broken_calendar final : public calendar
{
public:
    explicit broken_calendar(int next_offset) : next_offset_(next_offset) {}

    date add_business_days(const date& from, int /*n*/) const override { return from; }
    bool is_business_day(const date& /*date*/) const override { return false; }
    date next_business_day(const date& date) const override { return date + next_offset_; }
    date previous_business_day(const date& date) const override { return date - next_offset_; }
    int  number_of_business_days(const date& /*from*/, const date& /*to*/) const override
    {
        return 0;
    }
    bool is_weekend(const date& /*date*/) const override { return false; }
    bool has_weekends() const override { return false; }
    bool has_holidays() const override { return false; }

private:
    int next_offset_;
};

ptr_const<calendar> broken(int next_offset)
{
    return util::make_ptr_const<broken_calendar>(next_offset);
}
}  // namespace

TEST(CalendarContract, ASequenceFailsWhenAMemberStepsTheWrongWay)
{
    const calendar_sequence sequence(
        {calendar::from_holidays(weekend_enum::SATURDAY_SUNDAY), broken(-1)});
    const date monday(2024, 1, 1);
    EXPECT_THROW((void)sequence.next_business_day(monday), std::invalid_argument);
    EXPECT_THROW((void)sequence.previous_business_day(monday), std::invalid_argument);
    EXPECT_THROW((void)sequence.add_business_days(monday, 3), std::invalid_argument);
}

TEST(CalendarContract, ASequenceFailsWhenItsMembersNeverAgree)
{
    const calendar_sequence sequence({broken(1)});
    const date              monday(2024, 1, 1);
    EXPECT_THROW((void)sequence.next_business_day(monday), std::invalid_argument);
    EXPECT_THROW((void)sequence.previous_business_day(monday), std::invalid_argument);
}

TEST(CalendarContract, AUnionFailsWhenAMemberStepsTheWrongWay)
{
    const calendar_union combined(
        {calendar::from_holidays(weekend_enum::SATURDAY_SUNDAY), broken(-1)});
    const date monday(2024, 1, 1);
    EXPECT_THROW((void)combined.next_business_day(monday), std::invalid_argument);
    EXPECT_THROW((void)combined.previous_business_day(monday), std::invalid_argument);
}
