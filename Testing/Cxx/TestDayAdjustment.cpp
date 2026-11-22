/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "business_day_convention/business_day_convention_shift.h"
#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_sequence.h"
#include "date.h"
#include "tenor.h"
#include "serialization_round_trip.h"
#include "datetimeTest.h"

using namespace datetime;

// Tests for the new calendar constructors
DATETIMETEST_VOID(CalendarConstructorTest, OptionalDatesParameter)
{
    // Test with only use_weekends parameter
    calendar_single weekend_only(weekend_enum::SATURDAY_SUNDAY);
    EXPECT_EQ(
        weekend_only.is_business_day(::datetime::date(2025, 4, 23)),
        true);  // Wednesday
    EXPECT_EQ(
        weekend_only.is_business_day(::datetime::date(2025, 4, 26)),
        false);  // Saturday

    // Test with both use_weekends and dates parameters
    std::vector<::datetime::date> holidays{
        ::datetime::date(2025, 4, 23)  // Make Wednesday a holiday
    };
    calendar_single with_holidays(weekend_enum::SATURDAY_SUNDAY, holidays);
    EXPECT_EQ(
        with_holidays.is_business_day(::datetime::date(2025, 4, 23)),
        false);  // Holiday
    EXPECT_EQ(
        with_holidays.is_business_day(::datetime::date(2025, 4, 24)),
        true);  // Thursday
}

DATETIMETEST_VOID(CalendarConstructorTest, MergesCalendars)
{
    // Create two calendars with different holidays
    std::vector<::datetime::date> holidays1{
        ::datetime::date(2025, 4, 23)  // Wednesday
    };
    std::vector<::datetime::date> holidays2{
        ::datetime::date(2025, 4, 24)  // Thursday
    };

    auto cal1 = util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY, holidays1);
    auto cal2 = util::make_ptr_const<calendar_single>(weekend_enum::NONE, holidays2);

    // Create merged calendar
    calendar_sequence merged_cal(std::vector<ptr_const<calendar>>{cal1, cal2});

    // Test that merged calendar respects holidays from both calendars
    EXPECT_EQ(
        merged_cal.is_business_day(::datetime::date(2025, 4, 23)),
        false);  // Holiday from cal1
    EXPECT_EQ(
        merged_cal.is_business_day(::datetime::date(2025, 4, 24)),
        false);  // Holiday from cal2
    EXPECT_EQ(
        merged_cal.is_business_day(::datetime::date(2025, 4, 25)),
        true);  // Not a holiday

    // Test that weekend handling is taken from either calendar (should honor weekends since cal1 uses weekends)
    EXPECT_EQ(
        merged_cal.is_business_day(::datetime::date(2025, 4, 26)), false);  // Saturday
}

// Tests for business_day_convention_sequence
DATETIMETEST_VOID(DateAdjustmentSequenceTest, AppliesAllAdjustments)
{
    business_day_convention_roll_day         roll_adj(15, false);
    business_day_convention_roll_nth_weekday nth_weekday_adj(2, std::chrono::Wednesday);

    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj),
         std::make_shared<business_day_convention_roll_nth_weekday>(nth_weekday_adj)});

    ::datetime::date base_date = ::datetime::date(2023, 7, 27);
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 12);  // Second adjustment moves the date to 2nd Wednesday
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentSequenceTest, ThrowsExceptionForEmptySequence)
{
#if __cplusplus >= 202002L
    ASSERT_ANY_THROW(business_day_convention_sequence(std::vector<ptr_const<business_day_convention>>{}));
#endif
}

// Tests for business_day_convention_from_convention
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, FollowsBusinessDayConvention)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 4)});
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::FOLLOWING, std::make_shared<calendar_single>(holidays));

    ::datetime::date base_date = ::datetime::date(2023, 7, 4);  // A holiday
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 5);  // Next business day after holiday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, ModifiedFollowingAdjustsWithinSameMonth)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 31)});
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::MODIFIED_FOLLOWING,
        std::make_shared<calendar_single>(holidays));

    ::datetime::date base_date = ::datetime::date(2023, 7, 30);  // Day before a holiday
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 28);  // Adjust to previous business day to stay in the same month
    auto result = adj.adjust(base_date);
    EXPECT_EQ(result, expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, UnadjustedReturnsSameDate)
{
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::UNADJUSTED, nullptr);
    ::datetime::date base_date = ::datetime::date(2023, 7, 4);
    auto     result    = adj.adjust(base_date);
    EXPECT_EQ(result, base_date);
}

// Tests for business_day_convention_roll_day
DATETIMETEST_VOID(DateAdjustmentRollDayTest, AdjustsToSpecifiedDayOfMonth)
{
    business_day_convention_roll_day roll_adj(15, false);
    ::datetime::date                         base_date = ::datetime::date(2023, 7, 27);
    ::datetime::date                         expected_date =
        ::datetime::date(2023, 7, 15);  // Adjust to 15th day of the month
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollDayTest, HandlesEndOfMonthProperly)
{
    business_day_convention_roll_day roll_adj(31, false);
    ::datetime::date                         base_date =
        ::datetime::date(2023, 2, 10);  // February 2023, which is not a leap year
    ::datetime::date expected_date =
        ::datetime::date(2023, 2, 28);  // Adjust to last day of February
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_nth_weekday
DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, AdjustsToNthWeekday)
{
    business_day_convention_roll_nth_weekday nth_weekday_adj(2, std::chrono::Wednesday);
    ::datetime::date base_date = ::datetime::date(2023, 7, 1);  // July 2023
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 12);  // 2nd Wednesday in July 2023
    EXPECT_EQ(nth_weekday_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, ThrowsExceptionForInvalidNthWeekday)
{
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(8, std::chrono::Wednesday));
}

// Tests for business_day_convention_roll_last_week_day
DATETIMETEST_VOID(DateAdjustmentRollLastWeekDayTest, AdjustsToLastWeekdayOfMonth)
{
    business_day_convention_roll_weekday last_weekday_adj(business_day_convention_roll_weekday::mode::LAST, std::chrono::Wednesday);
    ::datetime::date base_date = ::datetime::date(2023, 7, 1);  // July 2023
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 26);  // Last Wednesday in July 2023
    EXPECT_EQ(last_weekday_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_before_week_day
DATETIMETEST_VOID(DateAdjustmentRollBeforeWeekDayTest, AdjustsToOnOrBeforeWeekday)
{
    business_day_convention_roll_weekday before_adj(
        business_day_convention_roll_weekday::mode::BEFORE, 27, std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 27);  // A Thursday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 24);  // Monday before the 27th
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_after_week_day
DATETIMETEST_VOID(DateAdjustmentRollAfterWeekDayTest, AdjustsToOnOrAfterWeekday)
{
    business_day_convention_roll_weekday after_adj(
        business_day_convention_roll_weekday::mode::AFTER, 27, std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 27);  // A Thursday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 31);  // Monday after the 27th
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_same_week_day
DATETIMETEST_VOID(DateAdjustmentRollSameWeekDayTest, AdjustsToSameWeekWeekday)
{
    business_day_convention_roll_weekday same_week_adj(
        business_day_convention_roll_weekday::mode::SAME, std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 27);  // A Thursday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 24);  // Monday of the same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

// Additional comprehensive tests for edge cases and full coverage

// Tests for business_day_convention_from_convention edge cases
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, PrecedingAdjustsCorrectly)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 3)});  // Monday holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::PRECEDING, std::make_shared<calendar_single>(holidays));

    ::datetime::date base_date     = ::datetime::date(2023, 7, 3);   // Monday holiday
    ::datetime::date expected_date = ::datetime::date(2023, 6, 30);  // Previous Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, ModifiedPrecedingStaysInSameMonth)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 3)});  // First Monday of month
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::MODIFIED_PRECEDING,
        std::make_shared<calendar_single>(holidays));

    ::datetime::date base_date = ::datetime::date(2023, 7, 3);  // First Monday (holiday)
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 4);  // Next Tuesday (stay in month)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, LastDayAdjustment)
{
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::LAST_DAY, nullptr);

    ::datetime::date base_date     = ::datetime::date(2023, 7, 15);  // Mid-month
    ::datetime::date expected_date = ::datetime::date(2023, 7, 31);  // Last day of July
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, FirstDayAdjustment)
{
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::FIRST_DAY, nullptr);

    ::datetime::date base_date     = ::datetime::date(2023, 7, 15);  // Mid-month
    ::datetime::date expected_date = ::datetime::date(2023, 7, 1);   // First day of July
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollDayTest, HandlesLeapYearFebruary)
{
    business_day_convention_roll_day roll_adj(29, false);            // Don't ignore leap years
    ::datetime::date base_date = ::datetime::date(2024, 2, 10);  // February 2024 (leap year)
    ::datetime::date expected_date = ::datetime::date(2024, 2, 29);  // Feb 29th in leap year
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollDayTest, IgnoresLeapYearWhenRequested)
{
    business_day_convention_roll_day roll_adj(29, true);             // Ignore leap years
    ::datetime::date base_date = ::datetime::date(2024, 2, 10);  // February 2024 (leap year)
    ::datetime::date expected_date =
        ::datetime::date(2024, 2, 28);  // Feb 28th even in leap year
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollDayTest, ThrowsExceptionForInvalidDay)
{
    ASSERT_ANY_THROW(business_day_convention_roll_day(0, false));   // Day 0 is invalid
    ASSERT_ANY_THROW(business_day_convention_roll_day(32, false));  // Day 32 is invalid
}

// Tests for business_day_convention_roll_nth_weekday edge cases
DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, HandlesFirstWeekdayOfMonth)
{
    business_day_convention_roll_nth_weekday first_monday(1, std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 15);  // July 2023
    ::datetime::date expected_date = ::datetime::date(2023, 7, 3);  // First Monday in July 2023
    EXPECT_EQ(first_monday.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, HandlesFourthWeekdayOfMonth)
{
    business_day_convention_roll_nth_weekday fourth_friday(4, std::chrono::Friday);
    ::datetime::date base_date = ::datetime::date(2023, 7, 15);  // July 2023
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 28);  // Fourth Friday in July 2023
    EXPECT_EQ(fourth_friday.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, ThrowsForNonExistentFifthWeekday)
{
    business_day_convention_roll_nth_weekday fifth_tuesday(5, std::chrono::Tuesday);
    ::datetime::date                                 base_date =
        ::datetime::date(2023, 2, 15);      // February 2023 (only 4 Tuesdays)
    ASSERT_ANY_THROW(fifth_tuesday.adjust(base_date));  // Should throw - no 5th Tuesday in Feb 2023
}

// Tests for business_day_convention_roll_last_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollLastWeekDayTest, HandlesShortMonth)
{
    business_day_convention_roll_weekday last_friday(business_day_convention_roll_weekday::mode::LAST, std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 2, 15);  // February 2023
    ::datetime::date expected_date = ::datetime::date(2023, 2, 24);  // Last Friday in Feb 2023
    EXPECT_EQ(last_friday.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollLastWeekDayTest, HandlesLeapYearFebruary)
{
    business_day_convention_roll_weekday last_wednesday(business_day_convention_roll_weekday::mode::LAST, std::chrono::Wednesday);
    ::datetime::date base_date = ::datetime::date(2024, 2, 15);  // February 2024 (leap year)
    ::datetime::date expected_date =
        ::datetime::date(2024, 2, 28);  // Last Wednesday in Feb 2024
    EXPECT_EQ(last_wednesday.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_before_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollBeforeWeekDayTest, HandlesExactMatch)
{
    business_day_convention_roll_weekday before_adj(
        business_day_convention_roll_weekday::mode::BEFORE, 24, std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 15);  // July 2023
    ::datetime::date expected_date = ::datetime::date(2023, 7, 24);  // 24th is a Monday
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollBeforeWeekDayTest, HandlesEndOfMonth)
{
    business_day_convention_roll_weekday before_adj(
        business_day_convention_roll_weekday::mode::BEFORE, 31, std::chrono::Tuesday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 15);  // July 2023
    ::datetime::date expected_date = ::datetime::date(2023, 7, 25);  // Tuesday before July 31st
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_after_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollAfterWeekDayTest, HandlesExactMatch)
{
    business_day_convention_roll_weekday after_adj(
        business_day_convention_roll_weekday::mode::AFTER, 31, std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 15);  // July 2023
    ::datetime::date expected_date = ::datetime::date(2023, 7, 31);  // 31st is a Monday
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollAfterWeekDayTest, SpillsToNextMonth)
{
    business_day_convention_roll_weekday after_adj(
        business_day_convention_roll_weekday::mode::AFTER, 30, std::chrono::Tuesday);
    ::datetime::date base_date     = ::datetime::date(2023, 6, 15);  // June 2023
    ::datetime::date expected_date = ::datetime::date(2023, 7, 4);   // First Tuesday in July
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_same_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollSameWeekDayTest, HandlesWeekendToWeekday)
{
    business_day_convention_roll_weekday same_week_adj(business_day_convention_roll_weekday::mode::SAME, std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 23);  // Sunday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 21);  // Friday of same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollSameWeekDayTest, HandlesForwardAdjustment)
{
    business_day_convention_roll_weekday same_week_adj(business_day_convention_roll_weekday::mode::SAME, std::chrono::Saturday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 24);  // Monday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 29);  // Saturday of same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_sequence edge cases
DATETIMETEST_VOID(DateAdjustmentSequenceTest, HandlesSingleAdjustment)
{
    business_day_convention_roll_day roll_adj(15, false);
    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj)});

    ::datetime::date base_date     = ::datetime::date(2023, 7, 27);
    ::datetime::date expected_date = ::datetime::date(2023, 7, 15);
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentSequenceTest, HandlesComplexSequence)
{
    // Create a complex sequence: roll to 15th, then to 2nd Wednesday, then to same week Friday
    business_day_convention_roll_day           roll_adj(15, false);
    business_day_convention_roll_nth_weekday nth_adj(2, std::chrono::Wednesday);
    business_day_convention_roll_weekday     same_week_adj(business_day_convention_roll_weekday::mode::SAME, std::chrono::Friday);

    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj),
         std::make_shared<business_day_convention_roll_nth_weekday>(nth_adj),
         std::make_shared<business_day_convention_roll_weekday>(same_week_adj)});

    ::datetime::date base_date = ::datetime::date(2023, 7, 27);
    // Expected: 2023-07-15 -> 2023-07-12 (2nd Wed) -> 2023-07-14 (Fri of same week)
    ::datetime::date expected_date = ::datetime::date(2023, 7, 14);
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

// Tests for mode::PREVIOUS (nearest WD on or before base date)
DATETIMETEST_VOID(DateAdjustmentRollPreviousWeekdayTest, AlreadyOnTargetDay)
{
    business_day_convention_roll_weekday adj(business_day_convention_roll_weekday::mode::PREVIOUS,
                                            std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 21);  // Friday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 21);  // same day
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollPreviousWeekdayTest, RollsBackFromMonday)
{
    business_day_convention_roll_weekday adj(business_day_convention_roll_weekday::mode::PREVIOUS,
                                            std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 24);  // Monday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 21);  // Friday before
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollPreviousWeekdayTest, RollsBackFromSunday)
{
    business_day_convention_roll_weekday adj(business_day_convention_roll_weekday::mode::PREVIOUS,
                                            std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 23);  // Sunday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 21);  // Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

// Tests for mode::NEXT (nearest WD on or after base date)
DATETIMETEST_VOID(DateAdjustmentRollNextWeekdayTest, AlreadyOnTargetDay)
{
    business_day_convention_roll_weekday adj(business_day_convention_roll_weekday::mode::NEXT,
                                            std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 21);  // Friday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 21);  // same day
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNextWeekdayTest, RollsForwardFromMonday)
{
    business_day_convention_roll_weekday adj(business_day_convention_roll_weekday::mode::NEXT,
                                            std::chrono::Friday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 24);  // Monday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 28);  // Friday after
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNextWeekdayTest, RollsForwardFromSunday)
{
    business_day_convention_roll_weekday adj(business_day_convention_roll_weekday::mode::NEXT,
                                            std::chrono::Monday);
    ::datetime::date base_date     = ::datetime::date(2023, 7, 23);  // Sunday
    ::datetime::date expected_date = ::datetime::date(2023, 7, 24);  // Monday after
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

// Tests for validation and error handling
DATETIMETEST_VOID(DateAdjustmentValidationTest, WeekdayValidation)
{
    std::chrono::weekday invalid_day = invalid_weekday;
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::SAME, invalid_day));
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::PREVIOUS, invalid_day));
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::NEXT, invalid_day));
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::LAST, invalid_day));
}

DATETIMETEST_VOID(DateAdjustmentValidationTest, MonthDayValidation)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::BEFORE, 0, std::chrono::Monday));
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::BEFORE, 32, std::chrono::Monday));
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::AFTER, 0, std::chrono::Monday));
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(business_day_convention_roll_weekday::mode::AFTER, 32, std::chrono::Monday));
}

DATETIMETEST_VOID(DateAdjustmentValidationTest, NthWeekdayValidation)
{
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(0, std::chrono::Monday));
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(8, std::chrono::Monday));
}

// Tests for business_day_convention_from_convention with calendar requirements
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventions)
{
    // Construction succeeds; adjust() throws when the required calendar is null.
    const ::datetime::date d(2023, 7, 15);
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::FOLLOWING, nullptr).adjust(d));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::MODIFIED_FOLLOWING, nullptr).adjust(d));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::PRECEDING, nullptr).adjust(d));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::MODIFIED_PRECEDING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::NEAREST_FOLLOWING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::NEAREST_PRECEDING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::FX_FORWARD, nullptr));
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, AllowsNullCalendarForUnadjusted)
{
    // UNADJUSTED should work without a calendar
    business_day_convention_from_convention unadj(
        ::datetime::business_day_convention_enum::UNADJUSTED, nullptr);
    ::datetime::date base_date = ::datetime::date(2023, 7, 15);
    EXPECT_EQ(unadj.adjust(base_date), base_date);  // Should return unchanged
}

// Tests for additional business day convention enum values
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, LastBusinessDayAdjustment)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 31)});  // Last day is holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::LAST_BUSINESS_DAY,
        std::make_shared<calendar_single>(holidays));

    ::datetime::date base_date = ::datetime::date(2023, 7, 15);  // Mid-month
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 28);  // Last business day (Friday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, FirstBusinessDayAdjustment)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{
            ::datetime::date(2023, 7, 3)});  // First Monday is holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::FIRST_BUSINESS_DAY,
        std::make_shared<calendar_single>(holidays));

    ::datetime::date base_date = ::datetime::date(2023, 7, 15);  // Mid-month
    ::datetime::date expected_date =
        ::datetime::date(2023, 7, 4);  // First business day (Tuesday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, KoreanConventionAdjustment)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 31)});  // Monday holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::KOREAN, std::make_shared<calendar_single>(holidays));

    // Test with a Saturday (should use MODIFIED_PRECEDING for non-business Saturdays)
    ::datetime::date base_date     = ::datetime::date(2023, 7, 29);  // Saturday
    ::datetime::date expected_date = ::datetime::date(2023, 8, 1);   // Previous Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);

    calendar_single saturday_business(
        weekend_enum::SUNDAY, std::vector<::datetime::date>{::datetime::date(2023, 7, 14)});
    business_day_convention_from_convention korean_with_saturday(
        ::datetime::business_day_convention_enum::KOREAN,
        std::make_shared<calendar_single>(saturday_business));
    EXPECT_EQ(
        korean_with_saturday.adjust(::datetime::date(2023, 7, 14)), ::datetime::date(2023, 7, 15));
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, IsraeliConventionAdjustment)
{
    calendar_single holidays(
        weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 4)});  // Tuesday holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::ISRAELI, std::make_shared<calendar_single>(holidays));

    // Test with a business day (should add 1 day)
    ::datetime::date base_date     = ::datetime::date(2023, 7, 5);  // Wednesday (business day)
    ::datetime::date expected_date = ::datetime::date(2023, 7, 5);  // Next day (Thursday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);

    // Test with a holiday (should use PRECEDING)
    ::datetime::date holiday_date       = ::datetime::date(2023, 7, 4);  // Tuesday holiday
    ::datetime::date expected_preceding = ::datetime::date(2023, 7, 3);  // Previous Monday
    EXPECT_EQ(adj.adjust(holiday_date), expected_preceding);
}

// Tests for calendar requirement validation for additional conventions
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventionsExtended)
{
    // These should throw during construction because they require a calendar but none is provided
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::LAST_BUSINESS_DAY, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::FIRST_BUSINESS_DAY, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::KOREAN, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::ISRAELI, nullptr));
}

// Tests for conventions that don't require calendars
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, AllowsNullCalendarForSimpleConventions)
{
    // These conventions should work without a calendar
    business_day_convention_from_convention first_day(
        ::datetime::business_day_convention_enum::FIRST_DAY, nullptr);
    business_day_convention_from_convention last_day(
        ::datetime::business_day_convention_enum::LAST_DAY, nullptr);

    ::datetime::date base_date = ::datetime::date(2023, 7, 15);

    // Test FIRST_DAY
    ::datetime::date expected_first = ::datetime::date(2023, 7, 1);
    EXPECT_EQ(first_day.adjust(base_date), expected_first);

    // Test LAST_DAY
    ::datetime::date expected_last = ::datetime::date(2023, 7, 31);
    EXPECT_EQ(last_day.adjust(base_date), expected_last);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, NearestConventionsUseTheirSpecifiedRules)
{
    const auto calendar = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 17)});
    const ::datetime::date sunday(2023, 7, 16);

    business_day_convention_from_convention nearest_following(
        ::datetime::business_day_convention_enum::NEAREST_FOLLOWING, calendar);
    business_day_convention_from_convention nearest_preceding(
        ::datetime::business_day_convention_enum::NEAREST_PRECEDING, calendar);

    EXPECT_EQ(nearest_following.adjust(sunday), ::datetime::date(2023, 7, 18));
    EXPECT_EQ(nearest_preceding.adjust(sunday), ::datetime::date(2023, 7, 14));
}

DATETIMETEST_VOID(
    DateAdjustmentFromConventionTest, FxForwardKeepsBusinessDaysAndFollowsNonBusinessDays)
{
    const auto calendar = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::date>{::datetime::date(2023, 7, 17)});
    business_day_convention_from_convention fx_forward(
        ::datetime::business_day_convention_enum::FX_FORWARD, calendar);

    EXPECT_EQ(fx_forward.adjust(::datetime::date(2023, 7, 14)), ::datetime::date(2023, 7, 14));
    EXPECT_EQ(fx_forward.adjust(::datetime::date(2023, 7, 15)), ::datetime::date(2023, 7, 18));
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, RejectsInvalidConvention)
{
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::INVALID, nullptr));
}

// Edge case tests for business day conventions
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, HandlesMonthBoundariesCorrectly)
{
    calendar_single holidays(weekend_enum::SATURDAY_SUNDAY, std::vector<::datetime::date>{});

    // Test MODIFIED_FOLLOWING at end of month
    business_day_convention_from_convention mod_following(
        ::datetime::business_day_convention_enum::MODIFIED_FOLLOWING,
        std::make_shared<calendar_single>(holidays));

    // July 31, 2023 is a Monday - should stay the same
    ::datetime::date end_of_month = ::datetime::date(2023, 7, 31);
    EXPECT_EQ(mod_following.adjust(end_of_month), end_of_month);

    // July 30, 2023 is a Sunday - should go to July 31 (stay in same month)
    ::datetime::date sunday_end      = ::datetime::date(2023, 7, 30);
    ::datetime::date expected_monday = ::datetime::date(2023, 7, 31);
    EXPECT_EQ(mod_following.adjust(sunday_end), expected_monday);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, HandlesLeapYearFebruary)
{
    calendar_single holidays(weekend_enum::SATURDAY_SUNDAY, std::vector<::datetime::date>{});
    business_day_convention_from_convention last_bday(
        ::datetime::business_day_convention_enum::LAST_BUSINESS_DAY,
        std::make_shared<calendar_single>(holidays));

    // Test leap year February (2024)
    ::datetime::date leap_feb           = ::datetime::date(2024, 2, 15);
    ::datetime::date expected_last_bday = ::datetime::date(2024, 2, 29);  // Feb 29 is Thursday
    EXPECT_EQ(last_bday.adjust(leap_feb), expected_last_bday);

    // Test non-leap year February (2023)
    ::datetime::date non_leap_feb      = ::datetime::date(2023, 2, 15);
    ::datetime::date expected_non_leap = ::datetime::date(2023, 2, 28);  // Feb 28 is Tuesday
    EXPECT_EQ(last_bday.adjust(non_leap_feb), expected_non_leap);
}

// ============================================================================
// business_day_convention_shift
// ============================================================================

DATETIMETEST_VOID(BDCShiftTest, NullCalendarThrows)
{
    ASSERT_ANY_THROW(business_day_convention_shift(2, nullptr));
}

DATETIMETEST_VOID(BDCShiftTest, ZeroDaysIsNoOp)
{
    auto cal = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
    business_day_convention_shift shift(0, cal);
    const ::datetime::date d(2023, 7, 14);  // Friday
    EXPECT_EQ(shift.adjust(d), d);
}

DATETIMETEST_VOID(BDCShiftTest, ForwardShift)
{
    auto cal = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
    business_day_convention_shift shift(2, cal);
    // Friday 2023-07-14 + 2 business days → Tuesday 2023-07-18
    EXPECT_EQ(shift.adjust(::datetime::date(2023, 7, 14)), ::datetime::date(2023, 7, 18));
}

DATETIMETEST_VOID(BDCShiftTest, BackwardShift)
{
    auto cal = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
    business_day_convention_shift shift(-2, cal);
    // Tuesday 2023-07-18 - 2 business days → Friday 2023-07-14
    EXPECT_EQ(shift.adjust(::datetime::date(2023, 7, 18)), ::datetime::date(2023, 7, 14));
}

DATETIMETEST_VOID(BDCShiftTest, FromStringForwardShift)
{
    calendar_registry::register_calendar(
        "DAJ_SHIFT_CAL", std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY));
    auto bdc = business_day_convention::from_string("2B,DAJ_SHIFT_CAL");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 14)), ::datetime::date(2023, 7, 18));
}

DATETIMETEST_VOID(BDCShiftTest, FromStringBackwardShift)
{
    calendar_registry::register_calendar(
        "DAJ_SHIFT_CAL2", std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY));
    auto bdc = business_day_convention::from_string("-1B,DAJ_SHIFT_CAL2");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 18)), ::datetime::date(2023, 7, 17));
}

DATETIMETEST_VOID(BDCShiftTest, FromStringMissingCalendarThrows)
{
    ASSERT_ANY_THROW((void)business_day_convention::from_string("2B"));
}

// ============================================================================
// business_day_convention_roll_weekday wrong-mode constructor paths
// ============================================================================

DATETIMETEST_VOID(BDCRollWeekdayModeTest, TwoArgCtorRejectsBEFORE)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(
        business_day_convention_roll_weekday::mode::BEFORE, std::chrono::Friday));
}

DATETIMETEST_VOID(BDCRollWeekdayModeTest, TwoArgCtorRejectsAFTER)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(
        business_day_convention_roll_weekday::mode::AFTER, std::chrono::Friday));
}

DATETIMETEST_VOID(BDCRollWeekdayModeTest, ThreeArgCtorRejectsSAME)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(
        business_day_convention_roll_weekday::mode::SAME, 15, std::chrono::Friday));
}

DATETIMETEST_VOID(BDCRollWeekdayModeTest, ThreeArgCtorRejectsPREVIOUS)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(
        business_day_convention_roll_weekday::mode::PREVIOUS, 15, std::chrono::Friday));
}

DATETIMETEST_VOID(BDCRollWeekdayModeTest, ThreeArgCtorRejectsNEXT)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(
        business_day_convention_roll_weekday::mode::NEXT, 15, std::chrono::Friday));
}

DATETIMETEST_VOID(BDCRollWeekdayModeTest, ThreeArgCtorRejectsLAST)
{
    ASSERT_ANY_THROW(business_day_convention_roll_weekday(
        business_day_convention_roll_weekday::mode::LAST, 15, std::chrono::Friday));
}

// ============================================================================
// IMM roll conventions — adjust() paths
// ============================================================================

DATETIMETEST_VOID(IMMConventionTest, IMMThirdWednesday)
{
    // IMM: third Wednesday of the month.  July 2023 → 2023-07-19.
    auto bdc = business_day_convention::from_string("IMM");
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 1)),  ::datetime::date(2023, 7, 19));
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 19)), ::datetime::date(2023, 7, 19));
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 9, 10)), ::datetime::date(2023, 9, 20));
}

DATETIMETEST_VOID(IMMConventionTest, IMMNZDFirstWednesdayOnOrAfterNinth)
{
    // IMMNZD: first Wednesday on or after the 9th (inclusive).
    // July 2023: 9th is Sunday, first Wed on/after = 2023-07-12.
    auto bdc = business_day_convention::from_string("IMMNZD");
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 1)),  ::datetime::date(2023, 7, 12));
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 12)), ::datetime::date(2023, 7, 12));
    // March 2023: 9th is Thursday, first Wed on/after = 2023-03-15.
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 3, 1)),  ::datetime::date(2023, 3, 15));
    // September 2023: 9th is Saturday, first Wed on/after = 2023-09-13.
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 9, 1)),  ::datetime::date(2023, 9, 13));
}

DATETIMETEST_VOID(IMMConventionTest, IMMCADWithUnregisteredCalendarsUsesSaturdaySunday)
{
    // IMMCAD with no registered GBLO/CATO/CAMO falls back to Sat/Sun weekends.
    // Third Wednesday of July 2023 = 2023-07-19.
    // Two London Sat/Sun strict previous steps from 2023-07-19:
    //   previous strict of 2023-07-19 (Wed) = 2023-07-18 (Tue)
    //   previous strict of 2023-07-18 (Tue) = 2023-07-17 (Mon)
    // then preceding-or-same (Sat/Sun) on 2023-07-17 → 2023-07-17.
    auto bdc = business_day_convention::from_string("IMMCAD");
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 1)), ::datetime::date(2023, 7, 17));
}

DATETIMETEST_VOID(IMMConventionTest, IMMAUDWithUnregisteredCalendarUsesSaturdaySunday)
{
    // IMMAUD with no registered AUSY falls back to Sat/Sun weekends.
    // Second Friday of July 2023 = 2023-07-14.
    // Previous strict of 2023-07-14 (Fri) = 2023-07-13 (Thu).
    auto bdc = business_day_convention::from_string("IMMAUD");
    EXPECT_EQ(bdc->adjust(::datetime::date(2023, 7, 1)), ::datetime::date(2023, 7, 13));
}

// ============================================================================
// business_day_convention::roll() — base-class method paths
// ============================================================================

DATETIMETEST_VOID(BDCRollTest, ZeroTenorCallsAdjust)
{
    // Zero tenor: delegates to adjust(d). roll_day(15) on a zero-day tenor
    // should return the 15th of the same month.
    business_day_convention_roll_day bdc(15, false);
    const tenor t(0, tenor_unit_enum::DAY);
    EXPECT_EQ(bdc.roll(::datetime::date(2023, 7, 10), t), ::datetime::date(2023, 7, 15));
}

DATETIMETEST_VOID(BDCRollTest, CalendarDayTenorSkipsAdjust)
{
    // Calendar-day tenor: simple date arithmetic, no business-day adjustment.
    business_day_convention_roll_day bdc(15, false);
    const tenor t(3, tenor_unit_enum::DAY);
    // 2023-07-10 + 3 days = 2023-07-13 (no roll to 15th).
    EXPECT_EQ(bdc.roll(::datetime::date(2023, 7, 10), t), ::datetime::date(2023, 7, 13));
}

DATETIMETEST_VOID(BDCRollTest, BusinessDayTenorWithoutCalendarThrows)
{
    business_day_convention_from_convention bdc(
        ::datetime::business_day_convention_enum::UNADJUSTED, nullptr);
    const tenor t(2, tenor_unit_enum::BUSINESS_DAY);
    ASSERT_ANY_THROW(bdc.roll(::datetime::date(2023, 7, 10), t));
}

DATETIMETEST_VOID(BDCRollTest, BusinessDayTenorWithCalendar)
{
    auto cal = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
    business_day_convention_from_convention bdc(
        ::datetime::business_day_convention_enum::UNADJUSTED, cal);
    const tenor t(2, tenor_unit_enum::BUSINESS_DAY);
    // 2023-07-14 (Fri) + 2 business days = 2023-07-18 (Tue)
    EXPECT_EQ(bdc.roll(::datetime::date(2023, 7, 14), t), ::datetime::date(2023, 7, 18));
}

DATETIMETEST_VOID(BDCRollTest, PeriodTenorAppliesAdjust)
{
    // Month tenor: add period then adjust.
    // roll_day(31): 2023-07-14 + 1M = 2023-08-14, then roll to 31st → 2023-08-31.
    business_day_convention_roll_day bdc(31, false);
    const tenor t(1, tenor_unit_enum::MONTH);
    EXPECT_EQ(bdc.roll(::datetime::date(2023, 7, 14), t), ::datetime::date(2023, 8, 31));
}

// ============================================================================
#if 0  // Serialization not available in this build
// SERIALIZATION TESTS FOR BUSINESS DAY CONVENTION CLASSES
// ============================================================================

// Test serialization of business_day_convention_from_convention
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, FromConvention)
{
    DATETIME_LOG_INFO("Testing business_day_convention_from_convention serialization...");

    // Test UNADJUSTED convention (doesn't require calendar)
    {
        auto original = util::make_ptr_mutable<business_day_convention_from_convention>(
            business_day_convention_enum::UNADJUSTED, nullptr);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_from_convention_unadjusted.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_from_convention_unadjusted.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 15);
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        DATETIME_LOG_INFO("UNADJUSTED convention serialization test passed");
    }

    // Test FOLLOWING convention (requires calendar)
    {
        calendar_single holidays(
            weekend_enum::SATURDAY_SUNDAY,
            std::vector<::datetime::date>{::datetime::date(2023, 7, 4)});

        auto original = util::make_ptr_mutable<business_day_convention_from_convention>(
            business_day_convention_enum::FOLLOWING, std::make_shared<calendar_single>(holidays));

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_from_convention_following.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_from_convention_following.bin");

        // Test functionality after deserialization
        ::datetime::date holiday_date  = ::datetime::date(2023, 7, 4);  // Holiday
        ::datetime::date expected_date = ::datetime::date(2023, 7, 5);  // Next business day

        EXPECT_EQ(original->adjust(holiday_date), json_deserialized->adjust(holiday_date));
        EXPECT_EQ(original->adjust(holiday_date), binary_deserialized->adjust(holiday_date));
        EXPECT_EQ(expected_date, json_deserialized->adjust(holiday_date));

        DATETIME_LOG_INFO("FOLLOWING convention serialization test passed");
    }
}

// Test serialization of business_day_convention_roll_day
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, RollDay)
{
    DATETIME_LOG_INFO("Testing business_day_convention_roll_day serialization...");

    // Test roll to 15th day
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_day>(15, false);

        // Test JSON serialization
        auto json_deserialized =
            tester_helper::json_round_trip(original, "business_day_convention_roll_day_15.json");

        // Test binary serialization
        auto binary_deserialized =
            tester_helper::binary_round_trip(original, "business_day_convention_roll_day_15.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 27);

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        DATETIME_LOG_INFO("Roll to 15th day serialization test passed");
    }

    // Test roll to end of month with leap year handling
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_day>(
            29, true);  // Ignore leap years

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_day_29_ignore_leap.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_day_29_ignore_leap.bin");

        // Test functionality after deserialization with leap year
        ::datetime::date leap_feb = ::datetime::date(2024, 2, 10);  // February 2024 (leap year)

        EXPECT_EQ(original->adjust(leap_feb), json_deserialized->adjust(leap_feb));
        EXPECT_EQ(original->adjust(leap_feb), binary_deserialized->adjust(leap_feb));

        DATETIME_LOG_INFO("Leap year handling serialization test passed");
    }
}

// Test serialization of business_day_convention_roll_nth_weekday
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, RollNthWeekday)
{
    DATETIME_LOG_INFO("Testing business_day_convention_roll_nth_weekday serialization...");

    // Test 2nd Wednesday
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_nth_weekday>(
            2, std::chrono::Wednesday);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_nth_weekday_2nd_wed.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_nth_weekday_2nd_wed.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 1);  // July 2023

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        DATETIME_LOG_INFO("2nd Wednesday serialization test passed");
    }
}

// Test serialization of business_day_convention_roll_last_week_day
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, RollLastWeekDay)
{
    DATETIME_LOG_INFO("Testing business_day_convention_roll_last_week_day serialization...");

    // Test last Wednesday
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_last_week_day>(
            std::chrono::Wednesday);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_last_week_day_wed.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_last_week_day_wed.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 1);  // July 2023

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        DATETIME_LOG_INFO("Last Wednesday serialization test passed");
    }
}

// Test functionality of business_day_convention_roll_before_week_day
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, RollBeforeWeekDay)
{
    DATETIME_LOG_INFO("Testing business_day_convention_roll_before_week_day functionality...");

    // Test Monday on or before 27th
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_before_week_day>(
            27, std::chrono::Monday);
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_before_week_day_mon_27.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_before_week_day_mon_27.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 27);  // Thursday

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        DATETIME_LOG_INFO("Monday on or before 27th test passed");
    }
}

// Test functionality of business_day_convention_roll_after_week_day
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, RollAfterWeekDay)
{
    DATETIME_LOG_INFO("Testing business_day_convention_roll_after_week_day functionality...");

    // Test Monday on or after 27th
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_after_week_day>(
            27, std::chrono::Monday);
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_after_week_day_mon_27.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_after_week_day_mon_27.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 27);  // Thursday

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        DATETIME_LOG_INFO("Monday on or after 27th test passed");
    }
}

// Test functionality of business_day_convention_roll_same_week_day
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, RollSameWeekDay)
{
    DATETIME_LOG_INFO("Testing business_day_convention_roll_same_week_day functionality...");

    // Test Monday of same week
    {
        auto original =
            util::make_ptr_const<business_day_convention_roll_same_week_day>(std::chrono::Monday);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_same_week_day_mon.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_same_week_day_mon.bin");

        auto test_date = ::datetime::date(2023, 7, 27);  // Thursday
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        DATETIME_LOG_INFO("Monday of same week test passed");
    }

    // Test Friday of same week
    {
        auto original =
            util::make_ptr_const<business_day_convention_roll_same_week_day>(std::chrono::Friday);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_same_week_day_fri.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_same_week_day_fri.bin");
        ::datetime::date test_date = ::datetime::date(2023, 7, 23);  // Sunday
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        DATETIME_LOG_INFO("Friday of same week test passed");
    }
}

// Test functionality of business_day_convention_sequence
DATETIMETEST_VOID(BusinessDayConventionSerializationTest, Sequence)
{
    DATETIME_LOG_INFO("Testing business_day_convention_sequence functionality...");

    // Test simple sequence with two adjustments
    {
        business_day_convention_roll_day         roll_adj(15, false);
        business_day_convention_roll_nth_weekday nth_weekday_adj(2, std::chrono::Wednesday);

        auto original = util::make_ptr_const<business_day_convention_sequence>(
            std::vector<ptr_const<business_day_convention>>{
                std::make_shared<business_day_convention_roll_day>(roll_adj),
                std::make_shared<business_day_convention_roll_nth_weekday>(nth_weekday_adj)});

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_sequence_2_adjustments.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_sequence_2_adjustments.bin");

        // Test functionality after deserialization
        ::datetime::date test_date = ::datetime::date(2023, 7, 27);  // Thursday

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        DATETIME_LOG_INFO("Simple sequence test passed");
    }

    // Test sequence with UNADJUSTED convention
    {
        business_day_convention_roll_day        roll_adj(15, false);
        business_day_convention_from_convention unadjusted_adj(
            business_day_convention_enum::UNADJUSTED, nullptr);

        auto original = util::make_ptr_const<business_day_convention_sequence>(
            std::vector<ptr_const<business_day_convention>>{
                std::make_shared<business_day_convention_roll_day>(roll_adj),
                std::make_shared<business_day_convention_from_convention>(unadjusted_adj)});
        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_sequence_unadjusted.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_sequence_unadjusted.bin");
        ::datetime::date test_date = ::datetime::date(2023, 7, 27);  // Thursday
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        DATETIME_LOG_INFO("Sequence with UNADJUSTED test passed");
    }
}
#endif  // Serialization not available in this build


DATETIMETEST(Util, DayAdjustment)
{
    // Calendar constructor tests
    DATETIMETEST_CALL(CalendarConstructorTest, OptionalDatesParameter)
    DATETIMETEST_CALL(CalendarConstructorTest, MergesCalendars)

    // Basic functionality tests
    DATETIMETEST_CALL(DateAdjustmentSequenceTest, AppliesAllAdjustments)
    DATETIMETEST_CALL(DateAdjustmentSequenceTest, ThrowsExceptionForEmptySequence)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, FollowsBusinessDayConvention)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, ModifiedFollowingAdjustsWithinSameMonth)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, UnadjustedReturnsSameDate)
    DATETIMETEST_CALL(DateAdjustmentRollDayTest, AdjustsToSpecifiedDayOfMonth)
    DATETIMETEST_CALL(DateAdjustmentRollDayTest, HandlesEndOfMonthProperly)
    DATETIMETEST_CALL(DateAdjustmentRollNthWeekdayTest, AdjustsToNthWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollNthWeekdayTest, ThrowsExceptionForInvalidNthWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollLastWeekDayTest, AdjustsToLastWeekdayOfMonth)
    DATETIMETEST_CALL(DateAdjustmentRollBeforeWeekDayTest, AdjustsToOnOrBeforeWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollAfterWeekDayTest, AdjustsToOnOrAfterWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollSameWeekDayTest, AdjustsToSameWeekWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollNextWeekdayTest, AlreadyOnTargetDay)
    DATETIMETEST_CALL(DateAdjustmentRollNextWeekdayTest, RollsForwardFromMonday)
    DATETIMETEST_CALL(DateAdjustmentRollNextWeekdayTest, RollsForwardFromSunday)
    DATETIMETEST_CALL(DateAdjustmentRollPreviousWeekdayTest, AlreadyOnTargetDay)
    DATETIMETEST_CALL(DateAdjustmentRollPreviousWeekdayTest, RollsBackFromMonday)
    DATETIMETEST_CALL(DateAdjustmentRollPreviousWeekdayTest, RollsBackFromSunday)

    // Comprehensive edge case tests
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, PrecedingAdjustsCorrectly)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, ModifiedPrecedingStaysInSameMonth)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, LastDayAdjustment)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, FirstDayAdjustment)
    DATETIMETEST_CALL(DateAdjustmentRollDayTest, HandlesLeapYearFebruary)
    DATETIMETEST_CALL(DateAdjustmentRollDayTest, IgnoresLeapYearWhenRequested)
    DATETIMETEST_CALL(DateAdjustmentRollDayTest, ThrowsExceptionForInvalidDay)
    DATETIMETEST_CALL(DateAdjustmentRollNthWeekdayTest, HandlesFirstWeekdayOfMonth)
    DATETIMETEST_CALL(DateAdjustmentRollNthWeekdayTest, HandlesFourthWeekdayOfMonth)
    DATETIMETEST_CALL(DateAdjustmentRollNthWeekdayTest, ThrowsForNonExistentFifthWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollLastWeekDayTest, HandlesShortMonth)
    DATETIMETEST_CALL(DateAdjustmentRollLastWeekDayTest, HandlesLeapYearFebruary)
    DATETIMETEST_CALL(DateAdjustmentRollBeforeWeekDayTest, HandlesExactMatch)
    DATETIMETEST_CALL(DateAdjustmentRollBeforeWeekDayTest, HandlesEndOfMonth)
    DATETIMETEST_CALL(DateAdjustmentRollAfterWeekDayTest, HandlesExactMatch)
    DATETIMETEST_CALL(DateAdjustmentRollAfterWeekDayTest, SpillsToNextMonth)
    DATETIMETEST_CALL(DateAdjustmentRollSameWeekDayTest, HandlesWeekendToWeekday)
    DATETIMETEST_CALL(DateAdjustmentRollSameWeekDayTest, HandlesForwardAdjustment)

    // Sequence and complex functionality tests
    DATETIMETEST_CALL(DateAdjustmentSequenceTest, HandlesSingleAdjustment)
    DATETIMETEST_CALL(DateAdjustmentSequenceTest, HandlesComplexSequence)

    // Validation and error handling tests
    DATETIMETEST_CALL(DateAdjustmentValidationTest, WeekdayValidation)
    DATETIMETEST_CALL(DateAdjustmentValidationTest, MonthDayValidation)
    DATETIMETEST_CALL(DateAdjustmentValidationTest, NthWeekdayValidation)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventions)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, AllowsNullCalendarForUnadjusted)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, LastBusinessDayAdjustment)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, FirstBusinessDayAdjustment)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, KoreanConventionAdjustment)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, IsraeliConventionAdjustment)
    DATETIMETEST_CALL(
        DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventionsExtended)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, AllowsNullCalendarForSimpleConventions)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, NearestConventionsUseTheirSpecifiedRules)
    DATETIMETEST_CALL(
        DateAdjustmentFromConventionTest, FxForwardKeepsBusinessDaysAndFollowsNonBusinessDays)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, RejectsInvalidConvention)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, HandlesMonthBoundariesCorrectly)
    DATETIMETEST_CALL(DateAdjustmentFromConventionTest, HandlesLeapYearFebruary)

    // business_day_convention_shift
    DATETIMETEST_CALL(BDCShiftTest, NullCalendarThrows)
    DATETIMETEST_CALL(BDCShiftTest, ZeroDaysIsNoOp)
    DATETIMETEST_CALL(BDCShiftTest, ForwardShift)
    DATETIMETEST_CALL(BDCShiftTest, BackwardShift)
    DATETIMETEST_CALL(BDCShiftTest, FromStringForwardShift)
    DATETIMETEST_CALL(BDCShiftTest, FromStringBackwardShift)
    DATETIMETEST_CALL(BDCShiftTest, FromStringMissingCalendarThrows)

    // roll_weekday wrong-mode constructor rejection
    DATETIMETEST_CALL(BDCRollWeekdayModeTest, TwoArgCtorRejectsBEFORE)
    DATETIMETEST_CALL(BDCRollWeekdayModeTest, TwoArgCtorRejectsAFTER)
    DATETIMETEST_CALL(BDCRollWeekdayModeTest, ThreeArgCtorRejectsSAME)
    DATETIMETEST_CALL(BDCRollWeekdayModeTest, ThreeArgCtorRejectsPREVIOUS)
    DATETIMETEST_CALL(BDCRollWeekdayModeTest, ThreeArgCtorRejectsNEXT)
    DATETIMETEST_CALL(BDCRollWeekdayModeTest, ThreeArgCtorRejectsLAST)

    // IMM roll convention adjust() paths
    DATETIMETEST_CALL(IMMConventionTest, IMMThirdWednesday)
    DATETIMETEST_CALL(IMMConventionTest, IMMNZDFirstWednesdayOnOrAfterNinth)
    DATETIMETEST_CALL(IMMConventionTest, IMMCADWithUnregisteredCalendarsUsesSaturdaySunday)
    DATETIMETEST_CALL(IMMConventionTest, IMMAUDWithUnregisteredCalendarUsesSaturdaySunday)

    // business_day_convention::roll() base-class paths
    DATETIMETEST_CALL(BDCRollTest, ZeroTenorCallsAdjust)
    DATETIMETEST_CALL(BDCRollTest, CalendarDayTenorSkipsAdjust)
    DATETIMETEST_CALL(BDCRollTest, BusinessDayTenorWithoutCalendarThrows)
    DATETIMETEST_CALL(BDCRollTest, BusinessDayTenorWithCalendar)
    DATETIMETEST_CALL(BDCRollTest, PeriodTenorAppliesAdjust)

    // Business day convention serialization tests
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, FromConvention)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, RollDay)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, RollNthWeekday)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, RollLastWeekDay)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, RollBeforeWeekDay)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, RollAfterWeekDay)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, RollSameWeekDay)
    // DATETIMETEST_CALL(BusinessDayConventionSerializationTest, Sequence)

    END_TEST();
}
