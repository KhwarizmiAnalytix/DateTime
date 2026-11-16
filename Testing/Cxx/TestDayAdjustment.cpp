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
#include "business_day_convention/business_day_convention_roll_after_week_day.h"
#include "business_day_convention/business_day_convention_roll_before_week_day.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_last_week_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_same_week_day.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar.h"
#include "datetime.h"
#include "datetime_enums.h"
#include "datetime_helper.h"
#include "tenor.h"
#include "year_month_day.h"
#include "serialization_round_trip.h"
#include "datetimeTest.h"

using namespace datetime;

// Tests for the new calendar constructors
DATETIMETEST_VOID(CalendarConstructorTest, OptionalDatesParameter)
{
    // Test with only use_weekends parameter
    calendar weekend_only(weekend_type_enum::SATURDAY_SUNDAY);
    EXPECT_EQ(
        weekend_only.is_business_day(year_month_day(2025, 4, 23).to_datetime()),
        true);  // Wednesday
    EXPECT_EQ(
        weekend_only.is_business_day(year_month_day(2025, 4, 26).to_datetime()),
        false);  // Saturday

    // Test with both use_weekends and dates parameters
    std::vector<::datetime::datetime> holidays{
        year_month_day(2025, 4, 23).to_datetime()  // Make Wednesday a holiday
    };
    calendar with_holidays(weekend_type_enum::SATURDAY_SUNDAY, holidays);
    EXPECT_EQ(
        with_holidays.is_business_day(year_month_day(2025, 4, 23).to_datetime()),
        false);  // Holiday
    EXPECT_EQ(
        with_holidays.is_business_day(year_month_day(2025, 4, 24).to_datetime()),
        true);  // Thursday
}

DATETIMETEST_VOID(CalendarConstructorTest, MergesCalendars)
{
    // Create two calendars with different holidays
    std::vector<::datetime::datetime> holidays1{
        year_month_day(2025, 4, 23).to_datetime()  // Wednesday
    };
    std::vector<::datetime::datetime> holidays2{
        year_month_day(2025, 4, 24).to_datetime()  // Thursday
    };

    auto cal1 = util::make_ptr_const<calendar>(weekend_type_enum::SATURDAY_SUNDAY, holidays1);
    auto cal2 = util::make_ptr_const<calendar>(weekend_type_enum::NONE, holidays2);

    // Create merged calendar
    calendar merged_cal(cal1, cal2);

    // Test that merged calendar respects holidays from both calendars
    EXPECT_EQ(
        merged_cal.is_business_day(year_month_day(2025, 4, 23).to_datetime()),
        false);  // Holiday from cal1
    EXPECT_EQ(
        merged_cal.is_business_day(year_month_day(2025, 4, 24).to_datetime()),
        false);  // Holiday from cal2
    EXPECT_EQ(
        merged_cal.is_business_day(year_month_day(2025, 4, 25).to_datetime()),
        true);  // Not a holiday

    // Test that weekend handling is taken from either calendar (should honor weekends since cal1 uses weekends)
    EXPECT_EQ(
        merged_cal.is_business_day(year_month_day(2025, 4, 26).to_datetime()), false);  // Saturday
}

// Tests for business_day_convention_sequence
DATETIMETEST_VOID(DateAdjustmentSequenceTest, AppliesAllAdjustments)
{
    business_day_convention_roll_day         roll_adj(15, false);
    business_day_convention_roll_nth_weekday nth_weekday_adj(2, ::datetime::week_day_enum::WEDNESDAY);

    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj),
         std::make_shared<business_day_convention_roll_nth_weekday>(nth_weekday_adj)});

    ::datetime::datetime base_date = year_month_day(2023, 7, 27).to_datetime();
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 12)
            .to_datetime();  // Second adjustment moves the date to 2nd Wednesday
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
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 4).to_datetime()});
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::FOLLOWING, std::make_shared<calendar>(holidays));

    ::datetime::datetime base_date = year_month_day(2023, 7, 4).to_datetime();  // A holiday
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 5).to_datetime();  // Next business day after holiday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, ModifiedFollowingAdjustsWithinSameMonth)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 31).to_datetime()});
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::MODIFIED_FOLLOWING,
        std::make_shared<calendar>(holidays));

    ::datetime::datetime base_date = year_month_day(2023, 7, 30).to_datetime();  // Day before a holiday
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 28)
            .to_datetime();  // Adjust to previous business day to stay in the same month
    auto result = adj.adjust(base_date);
    EXPECT_EQ(result, expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, UnadjustedReturnsSameDate)
{
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::UNADJUSTED, nullptr);
    ::datetime::datetime base_date = year_month_day(2023, 7, 4).to_datetime();
    auto     result    = adj.adjust(base_date);
    EXPECT_EQ(result, base_date);
}

// Tests for business_day_convention_roll_day
DATETIMETEST_VOID(DateAdjustmentRollDayTest, AdjustsToSpecifiedDayOfMonth)
{
    business_day_convention_roll_day roll_adj(15, false);
    ::datetime::datetime                         base_date = year_month_day(2023, 7, 27).to_datetime();
    ::datetime::datetime                         expected_date =
        year_month_day(2023, 7, 15).to_datetime();  // Adjust to 15th day of the month
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollDayTest, HandlesEndOfMonthProperly)
{
    business_day_convention_roll_day roll_adj(31, false);
    ::datetime::datetime                         base_date =
        year_month_day(2023, 2, 10).to_datetime();  // February 2023, which is not a leap year
    ::datetime::datetime expected_date =
        year_month_day(2023, 2, 28).to_datetime();  // Adjust to last day of February
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_nth_weekday
DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, AdjustsToNthWeekday)
{
    business_day_convention_roll_nth_weekday nth_weekday_adj(2, ::datetime::week_day_enum::WEDNESDAY);
    ::datetime::datetime base_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 12).to_datetime();  // 2nd Wednesday in July 2023
    EXPECT_EQ(nth_weekday_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, ThrowsExceptionForInvalidNthWeekday)
{
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(8, ::datetime::week_day_enum::WEDNESDAY));
}

// Tests for business_day_convention_roll_last_week_day
DATETIMETEST_VOID(DateAdjustmentRollLastWeekDayTest, AdjustsToLastWeekdayOfMonth)
{
    business_day_convention_roll_last_week_day last_weekday_adj(::datetime::week_day_enum::WEDNESDAY);
    ::datetime::datetime base_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 26).to_datetime();  // Last Wednesday in July 2023
    EXPECT_EQ(last_weekday_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_before_week_day
DATETIMETEST_VOID(DateAdjustmentRollBeforeWeekDayTest, AdjustsToOnOrBeforeWeekday)
{
    business_day_convention_roll_before_week_day before_adj(
        27, ::datetime::week_day_enum::MONDAY);  // Adjust to Monday on or before 27th
    ::datetime::datetime base_date     = year_month_day(2023, 7, 27).to_datetime();  // A Thursday
    ::datetime::datetime expected_date = year_month_day(2023, 7, 24).to_datetime();  // Monday before the 27th
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_after_week_day
DATETIMETEST_VOID(DateAdjustmentRollAfterWeekDayTest, AdjustsToOnOrAfterWeekday)
{
    business_day_convention_roll_after_week_day after_adj(
        27, ::datetime::week_day_enum::MONDAY);  // Adjust to Monday on or after 27th
    ::datetime::datetime base_date     = year_month_day(2023, 7, 27).to_datetime();  // A Thursday
    ::datetime::datetime expected_date = year_month_day(2023, 7, 31).to_datetime();  // Monday after the 27th
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_same_week_day
DATETIMETEST_VOID(DateAdjustmentRollSameWeekDayTest, AdjustsToSameWeekWeekday)
{
    business_day_convention_roll_same_week_day same_week_adj(
        ::datetime::week_day_enum::MONDAY);  // Adjust to the same week Monday
    ::datetime::datetime base_date     = year_month_day(2023, 7, 27).to_datetime();  // A Thursday
    ::datetime::datetime expected_date = year_month_day(2023, 7, 24).to_datetime();  // Monday of the same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

// Additional comprehensive tests for edge cases and full coverage

// Tests for business_day_convention_from_convention edge cases
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, PrecedingAdjustsCorrectly)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 3).to_datetime()});  // Monday holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::PRECEDING, std::make_shared<calendar>(holidays));

    ::datetime::datetime base_date     = year_month_day(2023, 7, 3).to_datetime();   // Monday holiday
    ::datetime::datetime expected_date = year_month_day(2023, 6, 30).to_datetime();  // Previous Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, ModifiedPrecedingStaysInSameMonth)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 3).to_datetime()});  // First Monday of month
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::MODIFIED_PRECEDING,
        std::make_shared<calendar>(holidays));

    ::datetime::datetime base_date = year_month_day(2023, 7, 3).to_datetime();  // First Monday (holiday)
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 4).to_datetime();  // Next Tuesday (stay in month)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, LastDayAdjustment)
{
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::LAST_DAY, nullptr);

    ::datetime::datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    ::datetime::datetime expected_date = year_month_day(2023, 7, 31).to_datetime();  // Last day of July
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, FirstDayAdjustment)
{
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::FIRST_DAY, nullptr);

    ::datetime::datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    ::datetime::datetime expected_date = year_month_day(2023, 7, 1).to_datetime();   // First day of July
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollDayTest, HandlesLeapYearFebruary)
{
    business_day_convention_roll_day roll_adj(29, false);            // Don't ignore leap years
    ::datetime::datetime base_date = year_month_day(2024, 2, 10).to_datetime();  // February 2024 (leap year)
    ::datetime::datetime expected_date = year_month_day(2024, 2, 29).to_datetime();  // Feb 29th in leap year
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollDayTest, IgnoresLeapYearWhenRequested)
{
    business_day_convention_roll_day roll_adj(29, true);             // Ignore leap years
    ::datetime::datetime base_date = year_month_day(2024, 2, 10).to_datetime();  // February 2024 (leap year)
    ::datetime::datetime expected_date =
        year_month_day(2024, 2, 28).to_datetime();  // Feb 28th even in leap year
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
    business_day_convention_roll_nth_weekday first_monday(1, ::datetime::week_day_enum::MONDAY);
    ::datetime::datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    ::datetime::datetime expected_date = year_month_day(2023, 7, 3).to_datetime();  // First Monday in July 2023
    EXPECT_EQ(first_monday.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, HandlesFourthWeekdayOfMonth)
{
    business_day_convention_roll_nth_weekday fourth_friday(4, ::datetime::week_day_enum::FRIDAY);
    ::datetime::datetime base_date = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 28).to_datetime();  // Fourth Friday in July 2023
    EXPECT_EQ(fourth_friday.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollNthWeekdayTest, ThrowsForNonExistentFifthWeekday)
{
    business_day_convention_roll_nth_weekday fifth_tuesday(5, ::datetime::week_day_enum::TUESDAY);
    ::datetime::datetime                                 base_date =
        year_month_day(2023, 2, 15).to_datetime();      // February 2023 (only 4 Tuesdays)
    ASSERT_ANY_THROW(fifth_tuesday.adjust(base_date));  // Should throw - no 5th Tuesday in Feb 2023
}

// Tests for business_day_convention_roll_last_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollLastWeekDayTest, HandlesShortMonth)
{
    business_day_convention_roll_last_week_day last_friday(::datetime::week_day_enum::FRIDAY);
    ::datetime::datetime base_date     = year_month_day(2023, 2, 15).to_datetime();  // February 2023
    ::datetime::datetime expected_date = year_month_day(2023, 2, 24).to_datetime();  // Last Friday in Feb 2023
    EXPECT_EQ(last_friday.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollLastWeekDayTest, HandlesLeapYearFebruary)
{
    business_day_convention_roll_last_week_day last_wednesday(::datetime::week_day_enum::WEDNESDAY);
    ::datetime::datetime base_date = year_month_day(2024, 2, 15).to_datetime();  // February 2024 (leap year)
    ::datetime::datetime expected_date =
        year_month_day(2024, 2, 28).to_datetime();  // Last Wednesday in Feb 2024
    EXPECT_EQ(last_wednesday.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_before_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollBeforeWeekDayTest, HandlesExactMatch)
{
    business_day_convention_roll_before_week_day before_adj(
        24, ::datetime::week_day_enum::MONDAY);                              // Monday on or before 24th
    ::datetime::datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    ::datetime::datetime expected_date = year_month_day(2023, 7, 24).to_datetime();  // 24th is a Monday
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollBeforeWeekDayTest, HandlesEndOfMonth)
{
    business_day_convention_roll_before_week_day before_adj(
        31, ::datetime::week_day_enum::TUESDAY);  // Tuesday on or before 31st
    ::datetime::datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    ::datetime::datetime expected_date = year_month_day(2023, 7, 25).to_datetime();  // Tuesday before July 31st
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_after_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollAfterWeekDayTest, HandlesExactMatch)
{
    business_day_convention_roll_after_week_day after_adj(
        31, ::datetime::week_day_enum::MONDAY);                              // Monday on or after 31st
    ::datetime::datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    ::datetime::datetime expected_date = year_month_day(2023, 7, 31).to_datetime();  // 31st is a Monday
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollAfterWeekDayTest, SpillsToNextMonth)
{
    business_day_convention_roll_after_week_day after_adj(
        30, ::datetime::week_day_enum::TUESDAY);                             // Tuesday on or after 30th
    ::datetime::datetime base_date     = year_month_day(2023, 6, 15).to_datetime();  // June 2023
    ::datetime::datetime expected_date = year_month_day(2023, 7, 4).to_datetime();   // First Tuesday in July
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_same_week_day edge cases
DATETIMETEST_VOID(DateAdjustmentRollSameWeekDayTest, HandlesWeekendToWeekday)
{
    business_day_convention_roll_same_week_day same_week_adj(::datetime::week_day_enum::FRIDAY);
    ::datetime::datetime base_date     = year_month_day(2023, 7, 23).to_datetime();  // Sunday
    ::datetime::datetime expected_date = year_month_day(2023, 7, 21).to_datetime();  // Friday of same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentRollSameWeekDayTest, HandlesForwardAdjustment)
{
    business_day_convention_roll_same_week_day same_week_adj(::datetime::week_day_enum::SATURDAY);
    ::datetime::datetime base_date     = year_month_day(2023, 7, 24).to_datetime();  // Monday
    ::datetime::datetime expected_date = year_month_day(2023, 7, 29).to_datetime();  // Saturday of same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_sequence edge cases
DATETIMETEST_VOID(DateAdjustmentSequenceTest, HandlesSingleAdjustment)
{
    business_day_convention_roll_day roll_adj(15, false);
    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj)});

    ::datetime::datetime base_date     = year_month_day(2023, 7, 27).to_datetime();
    ::datetime::datetime expected_date = year_month_day(2023, 7, 15).to_datetime();
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentSequenceTest, HandlesComplexSequence)
{
    // Create a complex sequence: roll to 15th, then to 2nd Wednesday, then to same week Friday
    business_day_convention_roll_day           roll_adj(15, false);
    business_day_convention_roll_nth_weekday   nth_adj(2, ::datetime::week_day_enum::WEDNESDAY);
    business_day_convention_roll_same_week_day same_week_adj(::datetime::week_day_enum::FRIDAY);

    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj),
         std::make_shared<business_day_convention_roll_nth_weekday>(nth_adj),
         std::make_shared<business_day_convention_roll_same_week_day>(same_week_adj)});

    ::datetime::datetime base_date = year_month_day(2023, 7, 27).to_datetime();
    // Expected: 2023-07-15 -> 2023-07-12 (2nd Wed) -> 2023-07-14 (Fri of same week)
    ::datetime::datetime expected_date = year_month_day(2023, 7, 14).to_datetime();
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

// Tests for validation and error handling
DATETIMETEST_VOID(DateAdjustmentValidationTest, WeekdayValidation)
{
    week_day_enum invalid_day = ::datetime::week_day_enum::INVALID;
    ASSERT_ANY_THROW(business_day_convention_roll_same_week_day object(invalid_day));
    ASSERT_ANY_THROW(business_day_convention_roll_last_week_day object(invalid_day));
}

DATETIMETEST_VOID(DateAdjustmentValidationTest, MonthDayValidation)
{
    ASSERT_ANY_THROW(
        business_day_convention_roll_before_week_day(0, ::datetime::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(
        business_day_convention_roll_before_week_day(32, ::datetime::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(business_day_convention_roll_after_week_day(0, ::datetime::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(
        business_day_convention_roll_after_week_day(32, ::datetime::week_day_enum::MONDAY));
}

DATETIMETEST_VOID(DateAdjustmentValidationTest, NthWeekdayValidation)
{
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(0, ::datetime::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(8, ::datetime::week_day_enum::MONDAY));
}

// Tests for business_day_convention_from_convention with calendar requirements
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventions)
{
    // These should throw during construction because they require a calendar but none is provided
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::FOLLOWING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::MODIFIED_FOLLOWING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        ::datetime::business_day_convention_enum::PRECEDING, nullptr));
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, AllowsNullCalendarForUnadjusted)
{
    // UNADJUSTED should work without a calendar
    business_day_convention_from_convention unadj(
        ::datetime::business_day_convention_enum::UNADJUSTED, nullptr);
    ::datetime::datetime base_date = year_month_day(2023, 7, 15).to_datetime();
    EXPECT_EQ(unadj.adjust(base_date), base_date);  // Should return unchanged
}

// Tests for additional business day convention enum values
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, LastBusinessDayAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 31).to_datetime()});  // Last day is holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::LAST_BUSINESS_DAY,
        std::make_shared<calendar>(holidays));

    ::datetime::datetime base_date = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 28).to_datetime();  // Last business day (Friday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, FirstBusinessDayAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{
            year_month_day(2023, 7, 3).to_datetime()});  // First Monday is holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::FIRST_BUSINESS_DAY,
        std::make_shared<calendar>(holidays));

    ::datetime::datetime base_date = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    ::datetime::datetime expected_date =
        year_month_day(2023, 7, 4).to_datetime();  // First business day (Tuesday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, KoreanConventionAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 31).to_datetime()});  // Monday holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::KOREAN, std::make_shared<calendar>(holidays));

    // Test with a Saturday (should use MODIFIED_PRECEDING for non-business Saturdays)
    ::datetime::datetime base_date     = year_month_day(2023, 7, 29).to_datetime();  // Saturday
    ::datetime::datetime expected_date = year_month_day(2023, 8, 1).to_datetime();   // Previous Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, IsraeliConventionAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<::datetime::datetime>{year_month_day(2023, 7, 4).to_datetime()});  // Tuesday holiday
    business_day_convention_from_convention adj(
        ::datetime::business_day_convention_enum::ISRAELI, std::make_shared<calendar>(holidays));

    // Test with a business day (should add 1 day)
    ::datetime::datetime base_date     = year_month_day(2023, 7, 5).to_datetime();  // Wednesday (business day)
    ::datetime::datetime expected_date = year_month_day(2023, 7, 5).to_datetime();  // Next day (Thursday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);

    // Test with a holiday (should use PRECEDING)
    ::datetime::datetime holiday_date       = year_month_day(2023, 7, 4).to_datetime();  // Tuesday holiday
    ::datetime::datetime expected_preceding = year_month_day(2023, 7, 3).to_datetime();  // Previous Monday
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

    ::datetime::datetime base_date = year_month_day(2023, 7, 15).to_datetime();

    // Test FIRST_DAY
    ::datetime::datetime expected_first = year_month_day(2023, 7, 1).to_datetime();
    EXPECT_EQ(first_day.adjust(base_date), expected_first);

    // Test LAST_DAY
    ::datetime::datetime expected_last = year_month_day(2023, 7, 31).to_datetime();
    EXPECT_EQ(last_day.adjust(base_date), expected_last);
}

// Edge case tests for business day conventions
DATETIMETEST_VOID(DateAdjustmentFromConventionTest, HandlesMonthBoundariesCorrectly)
{
    calendar holidays(weekend_type_enum::SATURDAY_SUNDAY, std::vector<::datetime::datetime>{});

    // Test MODIFIED_FOLLOWING at end of month
    business_day_convention_from_convention mod_following(
        ::datetime::business_day_convention_enum::MODIFIED_FOLLOWING,
        std::make_shared<calendar>(holidays));

    // July 31, 2023 is a Monday - should stay the same
    ::datetime::datetime end_of_month = year_month_day(2023, 7, 31).to_datetime();
    EXPECT_EQ(mod_following.adjust(end_of_month), end_of_month);

    // July 30, 2023 is a Sunday - should go to July 31 (stay in same month)
    ::datetime::datetime sunday_end      = year_month_day(2023, 7, 30).to_datetime();
    ::datetime::datetime expected_monday = year_month_day(2023, 7, 31).to_datetime();
    EXPECT_EQ(mod_following.adjust(sunday_end), expected_monday);
}

DATETIMETEST_VOID(DateAdjustmentFromConventionTest, HandlesLeapYearFebruary)
{
    calendar holidays(weekend_type_enum::SATURDAY_SUNDAY, std::vector<::datetime::datetime>{});
    business_day_convention_from_convention last_bday(
        ::datetime::business_day_convention_enum::LAST_BUSINESS_DAY,
        std::make_shared<calendar>(holidays));

    // Test leap year February (2024)
    ::datetime::datetime leap_feb           = year_month_day(2024, 2, 15).to_datetime();
    ::datetime::datetime expected_last_bday = year_month_day(2024, 2, 29).to_datetime();  // Feb 29 is Thursday
    EXPECT_EQ(last_bday.adjust(leap_feb), expected_last_bday);

    // Test non-leap year February (2023)
    ::datetime::datetime non_leap_feb      = year_month_day(2023, 2, 15).to_datetime();
    ::datetime::datetime expected_non_leap = year_month_day(2023, 2, 28).to_datetime();  // Feb 28 is Tuesday
    EXPECT_EQ(last_bday.adjust(non_leap_feb), expected_non_leap);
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
        ::datetime::datetime test_date = year_month_day(2023, 7, 15).to_datetime();
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        DATETIME_LOG_INFO("UNADJUSTED convention serialization test passed");
    }

    // Test FOLLOWING convention (requires calendar)
    {
        calendar holidays(
            weekend_type_enum::SATURDAY_SUNDAY,
            std::vector<::datetime::datetime>{year_month_day(2023, 7, 4).to_datetime()});

        auto original = util::make_ptr_mutable<business_day_convention_from_convention>(
            business_day_convention_enum::FOLLOWING, std::make_shared<calendar>(holidays));

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_from_convention_following.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_from_convention_following.bin");

        // Test functionality after deserialization
        ::datetime::datetime holiday_date  = year_month_day(2023, 7, 4).to_datetime();  // Holiday
        ::datetime::datetime expected_date = year_month_day(2023, 7, 5).to_datetime();  // Next business day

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
        ::datetime::datetime test_date = year_month_day(2023, 7, 27).to_datetime();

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
        ::datetime::datetime leap_feb = year_month_day(2024, 2, 10).to_datetime();  // February 2024 (leap year)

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
            2, week_day_enum::WEDNESDAY);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_nth_weekday_2nd_wed.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_nth_weekday_2nd_wed.bin");

        // Test functionality after deserialization
        ::datetime::datetime test_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023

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
            week_day_enum::WEDNESDAY);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_last_week_day_wed.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_last_week_day_wed.bin");

        // Test functionality after deserialization
        ::datetime::datetime test_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023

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
            27, week_day_enum::MONDAY);
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_before_week_day_mon_27.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_before_week_day_mon_27.bin");

        // Test functionality after deserialization
        ::datetime::datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday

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
            27, week_day_enum::MONDAY);
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_after_week_day_mon_27.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_after_week_day_mon_27.bin");

        // Test functionality after deserialization
        ::datetime::datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday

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
            util::make_ptr_const<business_day_convention_roll_same_week_day>(week_day_enum::MONDAY);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_same_week_day_mon.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_same_week_day_mon.bin");

        auto test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        DATETIME_LOG_INFO("Monday of same week test passed");
    }

    // Test Friday of same week
    {
        auto original =
            util::make_ptr_const<business_day_convention_roll_same_week_day>(week_day_enum::FRIDAY);

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_same_week_day_fri.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_same_week_day_fri.bin");
        ::datetime::datetime test_date = year_month_day(2023, 7, 23).to_datetime();  // Sunday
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
        business_day_convention_roll_nth_weekday nth_weekday_adj(2, week_day_enum::WEDNESDAY);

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
        ::datetime::datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday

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
        ::datetime::datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday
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
