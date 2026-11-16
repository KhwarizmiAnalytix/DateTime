/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#include "common/pointer.h"
#include "common/wrapping_hints.h"
#include "date/business_day_convention.h"
#include "date/business_day_convention/business_day_convention_from_convention.h"
#include "date/business_day_convention/business_day_convention_roll_after_week_day.h"
#include "date/business_day_convention/business_day_convention_roll_before_week_day.h"
#include "date/business_day_convention/business_day_convention_roll_day.h"
#include "date/business_day_convention/business_day_convention_roll_last_week_day.h"
#include "date/business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "date/business_day_convention/business_day_convention_roll_same_week_day.h"
#include "date/business_day_convention/business_day_convention_sequence.h"
#include "date/calendar.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/datetime_helper.h"
#include "date/tenor.h"
#include "date/year_month_day.h"
#include "serialization_round_trip.h"
#include "quarismaTest.h"

using namespace quarisma;

// Tests for the new calendar constructors
QUARISMATEST_VOID(CalendarConstructorTest, OptionalDatesParameter)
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
    std::vector<datetime> holidays{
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

QUARISMATEST_VOID(CalendarConstructorTest, MergesCalendars)
{
    // Create two calendars with different holidays
    std::vector<datetime> holidays1{
        year_month_day(2025, 4, 23).to_datetime()  // Wednesday
    };
    std::vector<datetime> holidays2{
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
QUARISMATEST_VOID(DateAdjustmentSequenceTest, AppliesAllAdjustments)
{
    business_day_convention_roll_day         roll_adj(15, false);
    business_day_convention_roll_nth_weekday nth_weekday_adj(2, quarisma::week_day_enum::WEDNESDAY);

    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj),
         std::make_shared<business_day_convention_roll_nth_weekday>(nth_weekday_adj)});

    datetime base_date = year_month_day(2023, 7, 27).to_datetime();
    datetime expected_date =
        year_month_day(2023, 7, 12)
            .to_datetime();  // Second adjustment moves the date to 2nd Wednesday
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentSequenceTest, ThrowsExceptionForEmptySequence)
{
#if __cplusplus >= 202002L
    ASSERT_ANY_THROW(business_day_convention_sequence({}));
#endif
}

// Tests for business_day_convention_from_convention
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, FollowsBusinessDayConvention)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 4).to_datetime()});
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::FOLLOWING, std::make_shared<calendar>(holidays));

    datetime base_date = year_month_day(2023, 7, 4).to_datetime();  // A holiday
    datetime expected_date =
        year_month_day(2023, 7, 5).to_datetime();  // Next business day after holiday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, ModifiedFollowingAdjustsWithinSameMonth)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 31).to_datetime()});
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::MODIFIED_FOLLOWING,
        std::make_shared<calendar>(holidays));

    datetime base_date = year_month_day(2023, 7, 30).to_datetime();  // Day before a holiday
    datetime expected_date =
        year_month_day(2023, 7, 28)
            .to_datetime();  // Adjust to previous business day to stay in the same month
    auto result = adj.adjust(base_date);
    EXPECT_EQ(result, expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, UnadjustedReturnsSameDate)
{
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::UNADJUSTED, nullptr);
    datetime base_date = year_month_day(2023, 7, 4).to_datetime();
    auto     result    = adj.adjust(base_date);
    EXPECT_EQ(result, base_date);
}

// Tests for business_day_convention_roll_day
QUARISMATEST_VOID(DateAdjustmentRollDayTest, AdjustsToSpecifiedDayOfMonth)
{
    business_day_convention_roll_day roll_adj(15, false);
    datetime                         base_date = year_month_day(2023, 7, 27).to_datetime();
    datetime                         expected_date =
        year_month_day(2023, 7, 15).to_datetime();  // Adjust to 15th day of the month
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollDayTest, HandlesEndOfMonthProperly)
{
    business_day_convention_roll_day roll_adj(31, false);
    datetime                         base_date =
        year_month_day(2023, 2, 10).to_datetime();  // February 2023, which is not a leap year
    datetime expected_date =
        year_month_day(2023, 2, 28).to_datetime();  // Adjust to last day of February
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_nth_weekday
QUARISMATEST_VOID(DateAdjustmentRollNthWeekdayTest, AdjustsToNthWeekday)
{
    business_day_convention_roll_nth_weekday nth_weekday_adj(2, quarisma::week_day_enum::WEDNESDAY);
    datetime base_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023
    datetime expected_date =
        year_month_day(2023, 7, 12).to_datetime();  // 2nd Wednesday in July 2023
    EXPECT_EQ(nth_weekday_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollNthWeekdayTest, ThrowsExceptionForInvalidNthWeekday)
{
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(8, quarisma::week_day_enum::WEDNESDAY));
}

// Tests for business_day_convention_roll_last_week_day
QUARISMATEST_VOID(DateAdjustmentRollLastWeekDayTest, AdjustsToLastWeekdayOfMonth)
{
    business_day_convention_roll_last_week_day last_weekday_adj(quarisma::week_day_enum::WEDNESDAY);
    datetime base_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023
    datetime expected_date =
        year_month_day(2023, 7, 26).to_datetime();  // Last Wednesday in July 2023
    EXPECT_EQ(last_weekday_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_before_week_day
QUARISMATEST_VOID(DateAdjustmentRollBeforeWeekDayTest, AdjustsToOnOrBeforeWeekday)
{
    business_day_convention_roll_before_week_day before_adj(
        27, quarisma::week_day_enum::MONDAY);  // Adjust to Monday on or before 27th
    datetime base_date     = year_month_day(2023, 7, 27).to_datetime();  // A Thursday
    datetime expected_date = year_month_day(2023, 7, 24).to_datetime();  // Monday before the 27th
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_after_week_day
QUARISMATEST_VOID(DateAdjustmentRollAfterWeekDayTest, AdjustsToOnOrAfterWeekday)
{
    business_day_convention_roll_after_week_day after_adj(
        27, quarisma::week_day_enum::MONDAY);  // Adjust to Monday on or after 27th
    datetime base_date     = year_month_day(2023, 7, 27).to_datetime();  // A Thursday
    datetime expected_date = year_month_day(2023, 7, 31).to_datetime();  // Monday after the 27th
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_same_week_day
QUARISMATEST_VOID(DateAdjustmentRollSameWeekDayTest, AdjustsToSameWeekWeekday)
{
    business_day_convention_roll_same_week_day same_week_adj(
        quarisma::week_day_enum::MONDAY);  // Adjust to the same week Monday
    datetime base_date     = year_month_day(2023, 7, 27).to_datetime();  // A Thursday
    datetime expected_date = year_month_day(2023, 7, 24).to_datetime();  // Monday of the same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

// Additional comprehensive tests for edge cases and full coverage

// Tests for business_day_convention_from_convention edge cases
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, PrecedingAdjustsCorrectly)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 3).to_datetime()});  // Monday holiday
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::PRECEDING, std::make_shared<calendar>(holidays));

    datetime base_date     = year_month_day(2023, 7, 3).to_datetime();   // Monday holiday
    datetime expected_date = year_month_day(2023, 6, 30).to_datetime();  // Previous Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, ModifiedPrecedingStaysInSameMonth)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 3).to_datetime()});  // First Monday of month
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::MODIFIED_PRECEDING,
        std::make_shared<calendar>(holidays));

    datetime base_date = year_month_day(2023, 7, 3).to_datetime();  // First Monday (holiday)
    datetime expected_date =
        year_month_day(2023, 7, 4).to_datetime();  // Next Tuesday (stay in month)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, LastDayAdjustment)
{
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::LAST_DAY, nullptr);

    datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    datetime expected_date = year_month_day(2023, 7, 31).to_datetime();  // Last day of July
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, FirstDayAdjustment)
{
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::FIRST_DAY, nullptr);

    datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    datetime expected_date = year_month_day(2023, 7, 1).to_datetime();   // First day of July
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_day edge cases
QUARISMATEST_VOID(DateAdjustmentRollDayTest, HandlesLeapYearFebruary)
{
    business_day_convention_roll_day roll_adj(29, false);            // Don't ignore leap years
    datetime base_date = year_month_day(2024, 2, 10).to_datetime();  // February 2024 (leap year)
    datetime expected_date = year_month_day(2024, 2, 29).to_datetime();  // Feb 29th in leap year
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollDayTest, IgnoresLeapYearWhenRequested)
{
    business_day_convention_roll_day roll_adj(29, true);             // Ignore leap years
    datetime base_date = year_month_day(2024, 2, 10).to_datetime();  // February 2024 (leap year)
    datetime expected_date =
        year_month_day(2024, 2, 28).to_datetime();  // Feb 28th even in leap year
    EXPECT_EQ(roll_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollDayTest, ThrowsExceptionForInvalidDay)
{
    ASSERT_ANY_THROW(business_day_convention_roll_day(0, false));   // Day 0 is invalid
    ASSERT_ANY_THROW(business_day_convention_roll_day(32, false));  // Day 32 is invalid
}

// Tests for business_day_convention_roll_nth_weekday edge cases
QUARISMATEST_VOID(DateAdjustmentRollNthWeekdayTest, HandlesFirstWeekdayOfMonth)
{
    business_day_convention_roll_nth_weekday first_monday(1, quarisma::week_day_enum::MONDAY);
    datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    datetime expected_date = year_month_day(2023, 7, 3).to_datetime();  // First Monday in July 2023
    EXPECT_EQ(first_monday.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollNthWeekdayTest, HandlesFourthWeekdayOfMonth)
{
    business_day_convention_roll_nth_weekday fourth_friday(4, quarisma::week_day_enum::FRIDAY);
    datetime base_date = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    datetime expected_date =
        year_month_day(2023, 7, 28).to_datetime();  // Fourth Friday in July 2023
    EXPECT_EQ(fourth_friday.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollNthWeekdayTest, ThrowsForNonExistentFifthWeekday)
{
    business_day_convention_roll_nth_weekday fifth_tuesday(5, quarisma::week_day_enum::TUESDAY);
    datetime                                 base_date =
        year_month_day(2023, 2, 15).to_datetime();      // February 2023 (only 4 Tuesdays)
    ASSERT_ANY_THROW(fifth_tuesday.adjust(base_date));  // Should throw - no 5th Tuesday in Feb 2023
}

// Tests for business_day_convention_roll_last_week_day edge cases
QUARISMATEST_VOID(DateAdjustmentRollLastWeekDayTest, HandlesShortMonth)
{
    business_day_convention_roll_last_week_day last_friday(quarisma::week_day_enum::FRIDAY);
    datetime base_date     = year_month_day(2023, 2, 15).to_datetime();  // February 2023
    datetime expected_date = year_month_day(2023, 2, 24).to_datetime();  // Last Friday in Feb 2023
    EXPECT_EQ(last_friday.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollLastWeekDayTest, HandlesLeapYearFebruary)
{
    business_day_convention_roll_last_week_day last_wednesday(quarisma::week_day_enum::WEDNESDAY);
    datetime base_date = year_month_day(2024, 2, 15).to_datetime();  // February 2024 (leap year)
    datetime expected_date =
        year_month_day(2024, 2, 28).to_datetime();  // Last Wednesday in Feb 2024
    EXPECT_EQ(last_wednesday.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_before_week_day edge cases
QUARISMATEST_VOID(DateAdjustmentRollBeforeWeekDayTest, HandlesExactMatch)
{
    business_day_convention_roll_before_week_day before_adj(
        24, quarisma::week_day_enum::MONDAY);                              // Monday on or before 24th
    datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    datetime expected_date = year_month_day(2023, 7, 24).to_datetime();  // 24th is a Monday
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollBeforeWeekDayTest, HandlesEndOfMonth)
{
    business_day_convention_roll_before_week_day before_adj(
        31, quarisma::week_day_enum::TUESDAY);  // Tuesday on or before 31st
    datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    datetime expected_date = year_month_day(2023, 7, 25).to_datetime();  // Tuesday before July 31st
    EXPECT_EQ(before_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_after_week_day edge cases
QUARISMATEST_VOID(DateAdjustmentRollAfterWeekDayTest, HandlesExactMatch)
{
    business_day_convention_roll_after_week_day after_adj(
        31, quarisma::week_day_enum::MONDAY);                              // Monday on or after 31st
    datetime base_date     = year_month_day(2023, 7, 15).to_datetime();  // July 2023
    datetime expected_date = year_month_day(2023, 7, 31).to_datetime();  // 31st is a Monday
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollAfterWeekDayTest, SpillsToNextMonth)
{
    business_day_convention_roll_after_week_day after_adj(
        30, quarisma::week_day_enum::TUESDAY);                             // Tuesday on or after 30th
    datetime base_date     = year_month_day(2023, 6, 15).to_datetime();  // June 2023
    datetime expected_date = year_month_day(2023, 7, 4).to_datetime();   // First Tuesday in July
    EXPECT_EQ(after_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_roll_same_week_day edge cases
QUARISMATEST_VOID(DateAdjustmentRollSameWeekDayTest, HandlesWeekendToWeekday)
{
    business_day_convention_roll_same_week_day same_week_adj(quarisma::week_day_enum::FRIDAY);
    datetime base_date     = year_month_day(2023, 7, 23).to_datetime();  // Sunday
    datetime expected_date = year_month_day(2023, 7, 21).to_datetime();  // Friday of same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentRollSameWeekDayTest, HandlesForwardAdjustment)
{
    business_day_convention_roll_same_week_day same_week_adj(quarisma::week_day_enum::SATURDAY);
    datetime base_date     = year_month_day(2023, 7, 24).to_datetime();  // Monday
    datetime expected_date = year_month_day(2023, 7, 29).to_datetime();  // Saturday of same week
    EXPECT_EQ(same_week_adj.adjust(base_date), expected_date);
}

// Tests for business_day_convention_sequence edge cases
QUARISMATEST_VOID(DateAdjustmentSequenceTest, HandlesSingleAdjustment)
{
    business_day_convention_roll_day roll_adj(15, false);
    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj)});

    datetime base_date     = year_month_day(2023, 7, 27).to_datetime();
    datetime expected_date = year_month_day(2023, 7, 15).to_datetime();
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentSequenceTest, HandlesComplexSequence)
{
    // Create a complex sequence: roll to 15th, then to 2nd Wednesday, then to same week Friday
    business_day_convention_roll_day           roll_adj(15, false);
    business_day_convention_roll_nth_weekday   nth_adj(2, quarisma::week_day_enum::WEDNESDAY);
    business_day_convention_roll_same_week_day same_week_adj(quarisma::week_day_enum::FRIDAY);

    business_day_convention_sequence adj_seq(
        {std::make_shared<business_day_convention_roll_day>(roll_adj),
         std::make_shared<business_day_convention_roll_nth_weekday>(nth_adj),
         std::make_shared<business_day_convention_roll_same_week_day>(same_week_adj)});

    datetime base_date = year_month_day(2023, 7, 27).to_datetime();
    // Expected: 2023-07-15 -> 2023-07-12 (2nd Wed) -> 2023-07-14 (Fri of same week)
    datetime expected_date = year_month_day(2023, 7, 14).to_datetime();
    EXPECT_EQ(adj_seq.adjust(base_date), expected_date);
}

// Tests for validation and error handling
QUARISMATEST_VOID(DateAdjustmentValidationTest, WeekdayValidation)
{
    week_day_enum invalid_day = quarisma::week_day_enum::INVALID;
    ASSERT_ANY_THROW(business_day_convention_roll_same_week_day object(invalid_day));
    ASSERT_ANY_THROW(business_day_convention_roll_last_week_day object(invalid_day));
}

QUARISMATEST_VOID(DateAdjustmentValidationTest, MonthDayValidation)
{
    ASSERT_ANY_THROW(
        business_day_convention_roll_before_week_day(0, quarisma::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(
        business_day_convention_roll_before_week_day(32, quarisma::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(business_day_convention_roll_after_week_day(0, quarisma::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(
        business_day_convention_roll_after_week_day(32, quarisma::week_day_enum::MONDAY));
}

QUARISMATEST_VOID(DateAdjustmentValidationTest, NthWeekdayValidation)
{
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(0, quarisma::week_day_enum::MONDAY));
    ASSERT_ANY_THROW(business_day_convention_roll_nth_weekday(8, quarisma::week_day_enum::MONDAY));
}

// Tests for business_day_convention_from_convention with calendar requirements
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventions)
{
    // These should throw during construction because they require a calendar but none is provided
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::FOLLOWING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::MODIFIED_FOLLOWING, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::PRECEDING, nullptr));
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, AllowsNullCalendarForUnadjusted)
{
    // UNADJUSTED should work without a calendar
    business_day_convention_from_convention unadj(
        quarisma::business_day_convention_enum::UNADJUSTED, nullptr);
    datetime base_date = year_month_day(2023, 7, 15).to_datetime();
    EXPECT_EQ(unadj.adjust(base_date), base_date);  // Should return unchanged
}

// Tests for additional business day convention enum values
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, LastBusinessDayAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 31).to_datetime()});  // Last day is holiday
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::LAST_BUSINESS_DAY,
        std::make_shared<calendar>(holidays));

    datetime base_date = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    datetime expected_date =
        year_month_day(2023, 7, 28).to_datetime();  // Last business day (Friday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, FirstBusinessDayAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{
            year_month_day(2023, 7, 3).to_datetime()});  // First Monday is holiday
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::FIRST_BUSINESS_DAY,
        std::make_shared<calendar>(holidays));

    datetime base_date = year_month_day(2023, 7, 15).to_datetime();  // Mid-month
    datetime expected_date =
        year_month_day(2023, 7, 4).to_datetime();  // First business day (Tuesday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, KoreanConventionAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 31).to_datetime()});  // Monday holiday
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::KOREAN, std::make_shared<calendar>(holidays));

    // Test with a Saturday (should use MODIFIED_PRECEDING for non-business Saturdays)
    datetime base_date     = year_month_day(2023, 7, 29).to_datetime();  // Saturday
    datetime expected_date = year_month_day(2023, 8, 1).to_datetime();   // Previous Friday
    EXPECT_EQ(adj.adjust(base_date), expected_date);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, IsraeliConventionAdjustment)
{
    calendar holidays(
        weekend_type_enum::SATURDAY_SUNDAY,
        std::vector<datetime>{year_month_day(2023, 7, 4).to_datetime()});  // Tuesday holiday
    business_day_convention_from_convention adj(
        quarisma::business_day_convention_enum::ISRAELI, std::make_shared<calendar>(holidays));

    // Test with a business day (should add 1 day)
    datetime base_date     = year_month_day(2023, 7, 5).to_datetime();  // Wednesday (business day)
    datetime expected_date = year_month_day(2023, 7, 5).to_datetime();  // Next day (Thursday)
    EXPECT_EQ(adj.adjust(base_date), expected_date);

    // Test with a holiday (should use PRECEDING)
    datetime holiday_date       = year_month_day(2023, 7, 4).to_datetime();  // Tuesday holiday
    datetime expected_preceding = year_month_day(2023, 7, 3).to_datetime();  // Previous Monday
    EXPECT_EQ(adj.adjust(holiday_date), expected_preceding);
}

// Tests for calendar requirement validation for additional conventions
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventionsExtended)
{
    // These should throw during construction because they require a calendar but none is provided
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::LAST_BUSINESS_DAY, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::FIRST_BUSINESS_DAY, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::KOREAN, nullptr));
    ASSERT_ANY_THROW(business_day_convention_from_convention(
        quarisma::business_day_convention_enum::ISRAELI, nullptr));
}

// Tests for conventions that don't require calendars
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, AllowsNullCalendarForSimpleConventions)
{
    // These conventions should work without a calendar
    business_day_convention_from_convention first_day(
        quarisma::business_day_convention_enum::FIRST_DAY, nullptr);
    business_day_convention_from_convention last_day(
        quarisma::business_day_convention_enum::LAST_DAY, nullptr);

    datetime base_date = year_month_day(2023, 7, 15).to_datetime();

    // Test FIRST_DAY
    datetime expected_first = year_month_day(2023, 7, 1).to_datetime();
    EXPECT_EQ(first_day.adjust(base_date), expected_first);

    // Test LAST_DAY
    datetime expected_last = year_month_day(2023, 7, 31).to_datetime();
    EXPECT_EQ(last_day.adjust(base_date), expected_last);
}

// Edge case tests for business day conventions
QUARISMATEST_VOID(DateAdjustmentFromConventionTest, HandlesMonthBoundariesCorrectly)
{
    calendar holidays(weekend_type_enum::SATURDAY_SUNDAY, std::vector<datetime>{});

    // Test MODIFIED_FOLLOWING at end of month
    business_day_convention_from_convention mod_following(
        quarisma::business_day_convention_enum::MODIFIED_FOLLOWING,
        std::make_shared<calendar>(holidays));

    // July 31, 2023 is a Monday - should stay the same
    datetime end_of_month = year_month_day(2023, 7, 31).to_datetime();
    EXPECT_EQ(mod_following.adjust(end_of_month), end_of_month);

    // July 30, 2023 is a Sunday - should go to July 31 (stay in same month)
    datetime sunday_end      = year_month_day(2023, 7, 30).to_datetime();
    datetime expected_monday = year_month_day(2023, 7, 31).to_datetime();
    EXPECT_EQ(mod_following.adjust(sunday_end), expected_monday);
}

QUARISMATEST_VOID(DateAdjustmentFromConventionTest, HandlesLeapYearFebruary)
{
    calendar holidays(weekend_type_enum::SATURDAY_SUNDAY, std::vector<datetime>{});
    business_day_convention_from_convention last_bday(
        quarisma::business_day_convention_enum::LAST_BUSINESS_DAY,
        std::make_shared<calendar>(holidays));

    // Test leap year February (2024)
    datetime leap_feb           = year_month_day(2024, 2, 15).to_datetime();
    datetime expected_last_bday = year_month_day(2024, 2, 29).to_datetime();  // Feb 29 is Thursday
    EXPECT_EQ(last_bday.adjust(leap_feb), expected_last_bday);

    // Test non-leap year February (2023)
    datetime non_leap_feb      = year_month_day(2023, 2, 15).to_datetime();
    datetime expected_non_leap = year_month_day(2023, 2, 28).to_datetime();  // Feb 28 is Tuesday
    EXPECT_EQ(last_bday.adjust(non_leap_feb), expected_non_leap);
}

// ============================================================================
// SERIALIZATION TESTS FOR BUSINESS DAY CONVENTION CLASSES
// ============================================================================

// Test serialization of business_day_convention_from_convention
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, FromConvention)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_from_convention serialization...");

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
        datetime test_date = year_month_day(2023, 7, 15).to_datetime();
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        QUARISMA_LOG_INFO("UNADJUSTED convention serialization test passed");
    }

    // Test FOLLOWING convention (requires calendar)
    {
        calendar holidays(
            weekend_type_enum::SATURDAY_SUNDAY,
            std::vector<datetime>{year_month_day(2023, 7, 4).to_datetime()});

        auto original = util::make_ptr_mutable<business_day_convention_from_convention>(
            business_day_convention_enum::FOLLOWING, std::make_shared<calendar>(holidays));

        // Test JSON serialization
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_from_convention_following.json");

        // Test binary serialization
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_from_convention_following.bin");

        // Test functionality after deserialization
        datetime holiday_date  = year_month_day(2023, 7, 4).to_datetime();  // Holiday
        datetime expected_date = year_month_day(2023, 7, 5).to_datetime();  // Next business day

        EXPECT_EQ(original->adjust(holiday_date), json_deserialized->adjust(holiday_date));
        EXPECT_EQ(original->adjust(holiday_date), binary_deserialized->adjust(holiday_date));
        EXPECT_EQ(expected_date, json_deserialized->adjust(holiday_date));

        QUARISMA_LOG_INFO("FOLLOWING convention serialization test passed");
    }
}

// Test serialization of business_day_convention_roll_day
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, RollDay)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_roll_day serialization...");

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
        datetime test_date = year_month_day(2023, 7, 27).to_datetime();

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        QUARISMA_LOG_INFO("Roll to 15th day serialization test passed");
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
        datetime leap_feb = year_month_day(2024, 2, 10).to_datetime();  // February 2024 (leap year)

        EXPECT_EQ(original->adjust(leap_feb), json_deserialized->adjust(leap_feb));
        EXPECT_EQ(original->adjust(leap_feb), binary_deserialized->adjust(leap_feb));

        QUARISMA_LOG_INFO("Leap year handling serialization test passed");
    }
}

// Test serialization of business_day_convention_roll_nth_weekday
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, RollNthWeekday)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_roll_nth_weekday serialization...");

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
        datetime test_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        QUARISMA_LOG_INFO("2nd Wednesday serialization test passed");
    }
}

// Test serialization of business_day_convention_roll_last_week_day
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, RollLastWeekDay)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_roll_last_week_day serialization...");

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
        datetime test_date = year_month_day(2023, 7, 1).to_datetime();  // July 2023

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        QUARISMA_LOG_INFO("Last Wednesday serialization test passed");
    }
}

// Test functionality of business_day_convention_roll_before_week_day
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, RollBeforeWeekDay)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_roll_before_week_day functionality...");

    // Test Monday on or before 27th
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_before_week_day>(
            27, week_day_enum::MONDAY);
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_before_week_day_mon_27.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_before_week_day_mon_27.bin");

        // Test functionality after deserialization
        datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));

        QUARISMA_LOG_INFO("Monday on or before 27th test passed");
    }
}

// Test functionality of business_day_convention_roll_after_week_day
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, RollAfterWeekDay)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_roll_after_week_day functionality...");

    // Test Monday on or after 27th
    {
        auto original = util::make_ptr_mutable<business_day_convention_roll_after_week_day>(
            27, week_day_enum::MONDAY);
        auto json_deserialized = tester_helper::json_round_trip(
            original, "business_day_convention_roll_after_week_day_mon_27.json");
        auto binary_deserialized = tester_helper::binary_round_trip(
            original, "business_day_convention_roll_after_week_day_mon_27.bin");

        // Test functionality after deserialization
        datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        QUARISMA_LOG_INFO("Monday on or after 27th test passed");
    }
}

// Test functionality of business_day_convention_roll_same_week_day
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, RollSameWeekDay)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_roll_same_week_day functionality...");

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
        QUARISMA_LOG_INFO("Monday of same week test passed");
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
        datetime test_date = year_month_day(2023, 7, 23).to_datetime();  // Sunday
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        QUARISMA_LOG_INFO("Friday of same week test passed");
    }
}

// Test functionality of business_day_convention_sequence
QUARISMATEST_VOID(BusinessDayConventionSerializationTest, Sequence)
{
    QUARISMA_LOG_INFO("Testing business_day_convention_sequence functionality...");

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
        datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday

        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        QUARISMA_LOG_INFO("Simple sequence test passed");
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
        datetime test_date = year_month_day(2023, 7, 27).to_datetime();  // Thursday
        EXPECT_EQ(original->adjust(test_date), json_deserialized->adjust(test_date));
        EXPECT_EQ(original->adjust(test_date), binary_deserialized->adjust(test_date));
        QUARISMA_LOG_INFO("Sequence with UNADJUSTED test passed");
    }
}

QUARISMATEST(Util, DayAdjustment)
{
    // Calendar constructor tests
    QUARISMATEST_CALL(CalendarConstructorTest, OptionalDatesParameter)
    QUARISMATEST_CALL(CalendarConstructorTest, MergesCalendars)

    // Basic functionality tests
    QUARISMATEST_CALL(DateAdjustmentSequenceTest, AppliesAllAdjustments)
    QUARISMATEST_CALL(DateAdjustmentSequenceTest, ThrowsExceptionForEmptySequence)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, FollowsBusinessDayConvention)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, ModifiedFollowingAdjustsWithinSameMonth)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, UnadjustedReturnsSameDate)
    QUARISMATEST_CALL(DateAdjustmentRollDayTest, AdjustsToSpecifiedDayOfMonth)
    QUARISMATEST_CALL(DateAdjustmentRollDayTest, HandlesEndOfMonthProperly)
    QUARISMATEST_CALL(DateAdjustmentRollNthWeekdayTest, AdjustsToNthWeekday)
    QUARISMATEST_CALL(DateAdjustmentRollNthWeekdayTest, ThrowsExceptionForInvalidNthWeekday)
    QUARISMATEST_CALL(DateAdjustmentRollLastWeekDayTest, AdjustsToLastWeekdayOfMonth)
    QUARISMATEST_CALL(DateAdjustmentRollBeforeWeekDayTest, AdjustsToOnOrBeforeWeekday)
    QUARISMATEST_CALL(DateAdjustmentRollAfterWeekDayTest, AdjustsToOnOrAfterWeekday)
    QUARISMATEST_CALL(DateAdjustmentRollSameWeekDayTest, AdjustsToSameWeekWeekday)

    // Comprehensive edge case tests
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, PrecedingAdjustsCorrectly)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, ModifiedPrecedingStaysInSameMonth)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, LastDayAdjustment)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, FirstDayAdjustment)
    QUARISMATEST_CALL(DateAdjustmentRollDayTest, HandlesLeapYearFebruary)
    QUARISMATEST_CALL(DateAdjustmentRollDayTest, IgnoresLeapYearWhenRequested)
    QUARISMATEST_CALL(DateAdjustmentRollDayTest, ThrowsExceptionForInvalidDay)
    QUARISMATEST_CALL(DateAdjustmentRollNthWeekdayTest, HandlesFirstWeekdayOfMonth)
    QUARISMATEST_CALL(DateAdjustmentRollNthWeekdayTest, HandlesFourthWeekdayOfMonth)
    QUARISMATEST_CALL(DateAdjustmentRollNthWeekdayTest, ThrowsForNonExistentFifthWeekday)
    QUARISMATEST_CALL(DateAdjustmentRollLastWeekDayTest, HandlesShortMonth)
    QUARISMATEST_CALL(DateAdjustmentRollLastWeekDayTest, HandlesLeapYearFebruary)
    QUARISMATEST_CALL(DateAdjustmentRollBeforeWeekDayTest, HandlesExactMatch)
    QUARISMATEST_CALL(DateAdjustmentRollBeforeWeekDayTest, HandlesEndOfMonth)
    QUARISMATEST_CALL(DateAdjustmentRollAfterWeekDayTest, HandlesExactMatch)
    QUARISMATEST_CALL(DateAdjustmentRollAfterWeekDayTest, SpillsToNextMonth)
    QUARISMATEST_CALL(DateAdjustmentRollSameWeekDayTest, HandlesWeekendToWeekday)
    QUARISMATEST_CALL(DateAdjustmentRollSameWeekDayTest, HandlesForwardAdjustment)

    // Sequence and complex functionality tests
    QUARISMATEST_CALL(DateAdjustmentSequenceTest, HandlesSingleAdjustment)
    QUARISMATEST_CALL(DateAdjustmentSequenceTest, HandlesComplexSequence)

    // Validation and error handling tests
    QUARISMATEST_CALL(DateAdjustmentValidationTest, WeekdayValidation)
    QUARISMATEST_CALL(DateAdjustmentValidationTest, MonthDayValidation)
    QUARISMATEST_CALL(DateAdjustmentValidationTest, NthWeekdayValidation)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, RequiresCalendarForBusinessDayConventions)
    QUARISMATEST_CALL(DateAdjustmentFromConventionTest, AllowsNullCalendarForUnadjusted)

    // Business day convention serialization tests
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, FromConvention)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, RollDay)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, RollNthWeekday)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, RollLastWeekDay)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, RollBeforeWeekDay)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, RollAfterWeekDay)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, RollSameWeekDay)
    QUARISMATEST_CALL(BusinessDayConventionSerializationTest, Sequence)

    END_TEST();
}
