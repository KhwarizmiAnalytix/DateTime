/*
 * Factory tests for business_day_convention::from_string.
 *
 * Covers every dispatch branch of business_day_convention::from_string:
 *   - bare (d)            → roll_day
 *   - bare (d,true/false) → roll_day with ignore_leap_year
 *   - bare (n,WD)         → roll_nth_weekday
 *   - bare (WD)           → roll_weekday same
 *   - bare (LAST_WD)      → roll_weekday last
 *   - bare (PREVIOUS_WD)  → roll_weekday previous
 *   - bare (NEXT_WD)      → roll_weekday next
 *   - bare (WD>d)         → roll_weekday after
 *   - bare (WD<d)         → roll_weekday before
 *   - A & B & …           → sequence
 *   - FpML bare names     → from_convention
 *   - Internal bare names → from_convention
 *   - Error paths
 */

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_registry.h"
#include "date.h"
#include "datetimeTest.h"

#include <stdexcept>
#include <string>
#include <string_view>

namespace dt = ::datetime;

namespace
{

dt::date make_date(int y, int m, int d) { return dt::date(y, m, d); }

// Adjusting conventions (FOLLOWING, PRECEDING, ...) need a calendar name:
// registers a weekends-only calendar and returns "<convention>,BDCF_WEEKENDS".
std::string on_weekends(std::string_view convention)
{
    dt::calendar_registry::register_calendar(
        "BDCF_WEEKENDS", dt::util::make_ptr_const<dt::calendar_single>(dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY)));
    return std::string(convention) + ",BDCF_WEEKENDS";
}

// ─── (d) → roll_day ─────────────────────────────────────────────────────────

TEST(BDCFactory, RollDay_Basic)
{
    const auto bdc = dt::business_day_convention::from_string("(15)");
    ASSERT_NE(bdc, nullptr);
    // July 10 → July 15
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 10)).ymd()), 15);
}

TEST(BDCFactory, RollDay_ClampShortMonth)
{
    const auto bdc = dt::business_day_convention::from_string("(31)");
    ASSERT_NE(bdc, nullptr);
    // Feb → clamped to 28
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 2, 1)).ymd()), 28);
}

TEST(BDCFactory, RollDay_IgnoreLY_True)
{
    const auto bdc = dt::business_day_convention::from_string("(29,true)");
    ASSERT_NE(bdc, nullptr);
    // Feb 2024 (leap) with ignore_ly=true → clamped to 28
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2024, 2, 1)).ymd()), 28);
}

TEST(BDCFactory, RollDay_IgnoreLY_One)
{
    const auto bdc = dt::business_day_convention::from_string("(29,1)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2024, 2, 1)).ymd()), 28);
}

TEST(BDCFactory, RollDay_IgnoreLY_False)
{
    const auto bdc = dt::business_day_convention::from_string("(29,false)");
    ASSERT_NE(bdc, nullptr);
    // Feb 2024 (leap) with ignore_ly=false → 29 is valid
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2024, 2, 1)).ymd()), 29);
}

TEST(BDCFactory, RollDay_IgnoreLY_Zero)
{
    const auto bdc = dt::business_day_convention::from_string("(29,0)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2024, 2, 1)).ymd()), 29);
}

// ─── (n,WD) → roll_nth_weekday ──────────────────────────────────────────────

TEST(BDCFactory, NthWeekday_ThirdFriday)
{
    const auto bdc = dt::business_day_convention::from_string("(3,FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 21);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
}

TEST(BDCFactory, NthWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(3,FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 1)).ymd()), 21);
}

TEST(BDCFactory, NthWeekday_FirstMonday)
{
    const auto bdc = dt::business_day_convention::from_string("(1,MONDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 2, 15));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(dt::day_of(result.ymd()), 6);
}

// ─── (WD) → roll_weekday same ───────────────────────────────────────────────

TEST(BDCFactory, SameWeekday_Friday)
{
    const auto bdc = dt::business_day_convention::from_string("(FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    // July 19 (Wednesday) → Friday of same ISO week = July 21
    const auto result = bdc->adjust(make_date(2023, 7, 19));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 21);
}

TEST(BDCFactory, SameWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 19)).ymd()), 21);
}

TEST(BDCFactory, SameWeekday_AlreadyOnDay)
{
    const auto bdc = dt::business_day_convention::from_string("(WEDNESDAY)");
    ASSERT_NE(bdc, nullptr);
    const dt::date wed = make_date(2023, 7, 19);
    EXPECT_EQ(bdc->adjust(wed), wed);
}

// ─── (LAST_WD) → roll_weekday last ──────────────────────────────────────────

TEST(BDCFactory, LastWeekday_LastFriday)
{
    const auto bdc = dt::business_day_convention::from_string("(LAST_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    // Last Friday of July 2023 = July 28
    const auto result = bdc->adjust(make_date(2023, 7, 10));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 28);
}

TEST(BDCFactory, LastWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(LAST_FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 10)).ymd()), 28);
}

TEST(BDCFactory, LastWeekday_LastMonday)
{
    const auto bdc = dt::business_day_convention::from_string("(LAST_MONDAY)");
    ASSERT_NE(bdc, nullptr);
    // Last Monday of Feb 2023 = Feb 27
    const auto result = bdc->adjust(make_date(2023, 2, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(dt::day_of(result.ymd()), 27);
}

// ─── (PREVIOUS_WD) → roll_weekday previous ──────────────────────────────────

TEST(BDCFactory, PreviousWeekday_AlreadyOnDay)
{
    // July 21, 2023 is a Friday → previous Friday = July 21 itself
    const auto bdc = dt::business_day_convention::from_string("(PREVIOUS_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 21));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 21);
}

TEST(BDCFactory, PreviousWeekday_RollsBack)
{
    // July 24, 2023 is Monday → previous Friday = July 21
    const auto bdc = dt::business_day_convention::from_string("(PREVIOUS_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 24));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 21);
}

TEST(BDCFactory, PreviousWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(PREVIOUS_FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 24)).ymd()), 21);
}

// ─── (NEXT_WD) → roll_weekday next ──────────────────────────────────────────

TEST(BDCFactory, NextWeekday_AlreadyOnDay)
{
    // July 21, 2023 is a Friday → next Friday = July 21 itself
    const auto bdc = dt::business_day_convention::from_string("(NEXT_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 21));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 21);
}

TEST(BDCFactory, NextWeekday_RollsForward)
{
    // July 24, 2023 is Monday → next Friday = July 28
    const auto bdc = dt::business_day_convention::from_string("(NEXT_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 24));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 28);
}

TEST(BDCFactory, NextWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(NEXT_FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 24)).ymd()), 28);
}

// ─── (WD>d) → roll_weekday after ────────────────────────────────────────────

TEST(BDCFactory, AfterWeekday_MondayAfter15)
{
    const auto bdc = dt::business_day_convention::from_string("(MONDAY>15)");
    ASSERT_NE(bdc, nullptr);
    // July 15, 2023 is Saturday → first Monday on/after = July 17
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_GE(dt::day_of(result.ymd()), 15);
    EXPECT_EQ(dt::day_of(result.ymd()), 17);
}

TEST(BDCFactory, AfterWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(MON>15)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 1)).ymd()), 17);
}

TEST(BDCFactory, AfterWeekday_ExactlyOnAnchor)
{
    // July 17, 2023 is a Monday; anchor = 17 → should return July 17 itself
    const auto bdc = dt::business_day_convention::from_string("(MONDAY>17)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(dt::day_of(result.ymd()), 17);
}

// ─── (WD<d) → roll_weekday before ───────────────────────────────────────────

TEST(BDCFactory, BeforeWeekday_FridayBefore15)
{
    const auto bdc = dt::business_day_convention::from_string("(FRIDAY<15)");
    ASSERT_NE(bdc, nullptr);
    // July 15, 2023 is Saturday → last Friday on/before = July 14
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_LE(dt::day_of(result.ymd()), 15);
    EXPECT_EQ(dt::day_of(result.ymd()), 14);
}

TEST(BDCFactory, BeforeWeekday_ShortForm)
{
    const auto bdc = dt::business_day_convention::from_string("(FRI<15)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 1)).ymd()), 14);
}

TEST(BDCFactory, BeforeWeekday_ExactlyOnAnchor)
{
    // July 14, 2023 is a Friday; anchor = 14 → should return July 14 itself
    const auto bdc = dt::business_day_convention::from_string("(FRIDAY<14)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 14);
}

// ─── Case insensitivity ─────────────────────────────────────────────────────

TEST(BDCFactory, CaseInsensitive_RollDay)
{
    EXPECT_NE(dt::business_day_convention::from_string("(15)"), nullptr);
}

TEST(BDCFactory, CaseInsensitive_SameWeekday)
{
    const auto a = dt::business_day_convention::from_string("(FRIDAY)");
    const auto b = dt::business_day_convention::from_string("(friday)");
    const auto c = dt::business_day_convention::from_string("(Friday)");
    const dt::date wed = make_date(2023, 7, 19);
    EXPECT_EQ(a->adjust(wed), b->adjust(wed));
    EXPECT_EQ(a->adjust(wed), c->adjust(wed));
}

TEST(BDCFactory, CaseInsensitive_LastWeekday)
{
    const auto     a    = dt::business_day_convention::from_string("(LAST_FRIDAY)");
    const auto     b    = dt::business_day_convention::from_string("(last_friday)");
    const dt::date base = make_date(2023, 7, 10);
    EXPECT_EQ(a->adjust(base), b->adjust(base));
}

TEST(BDCFactory, CaseInsensitive_AfterBefore)
{
    const auto a = dt::business_day_convention::from_string("(MONDAY>15)");
    const auto b = dt::business_day_convention::from_string("(monday>15)");
    const dt::date base = make_date(2023, 7, 1);
    EXPECT_EQ(a->adjust(base), b->adjust(base));
}

// ─── Whitespace tolerance ───────────────────────────────────────────────────

TEST(BDCFactory, Whitespace_RollDay)
{
    const auto bdc = dt::business_day_convention::from_string("  ( 15 )  ");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 10)).ymd()), 15);
}

TEST(BDCFactory, Whitespace_NthWeekday)
{
    const auto bdc = dt::business_day_convention::from_string("( 3 , FRIDAY )");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(dt::day_of(bdc->adjust(make_date(2023, 7, 1)).ymd()), 21);
}

// ─── A & B → sequence ───────────────────────────────────────────────────────

TEST(BDCFactory, Sequence_TwoElements)
{
    // (15) → roll to 15th, then (LAST_FRIDAY) → last Friday of that month
    // July 15, 2023 is a Saturday; last Friday of July 2023 = July 28
    const auto bdc = dt::business_day_convention::from_string("(15) & (LAST_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 10));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::day_of(result.ymd()), 28);
}

TEST(BDCFactory, Sequence_ThreeElements)
{
    // (1) → 1st, (3,WEDNESDAY) → 3rd Wed, (LAST_FRIDAY) → last Friday
    const auto bdc =
        dt::business_day_convention::from_string("(1) & (3,WEDNESDAY) & (LAST_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 10));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
}

TEST(BDCFactory, Sequence_AllWeekdayForms)
{
    // (MONDAY>10) then same-week Friday
    const auto bdc = dt::business_day_convention::from_string("(MONDAY>10) & (FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
}

// ─── FpML bare names ────────────────────────────────────────────────────────

TEST(BDCFactory, FpML_None)
{
    const auto bdc = dt::business_day_convention::from_string("NONE");
    ASSERT_NE(bdc, nullptr);
    // UNADJUSTED passes through unchanged
    const dt::date d = make_date(2023, 7, 15);
    EXPECT_EQ(bdc->adjust(d), d);
}

TEST(BDCFactory, FpML_NotApplicable)
{
    const auto bdc = dt::business_day_convention::from_string("NOTAPPLICABLE");
    ASSERT_NE(bdc, nullptr);
    const dt::date d = make_date(2023, 7, 15);
    EXPECT_EQ(bdc->adjust(d), d);
}

TEST(BDCFactory, FpML_Following)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("FOLLOWING")), nullptr);
}

TEST(BDCFactory, FpML_Preceding)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("PRECEDING")), nullptr);
}

TEST(BDCFactory, FpML_ModFollowing)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODFOLLOWING")), nullptr);
}

TEST(BDCFactory, FpML_ModPreceding)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODPRECEDING")), nullptr);
}

TEST(BDCFactory, FpML_FRN)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("FRN")), nullptr);
}

TEST(BDCFactory, FpML_EOM)
{
    ASSERT_NE(dt::business_day_convention::from_string("EOM"), nullptr);
}

TEST(BDCFactory, FpML_CaseInsensitive)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("following")), nullptr);
    ASSERT_NE(dt::business_day_convention::from_string("none"), nullptr);
    ASSERT_NE(dt::business_day_convention::from_string("eom"), nullptr);
}

// ─── Internal bare names ────────────────────────────────────────────────────

TEST(BDCFactory, Internal_Unadjusted)
{
    const auto bdc = dt::business_day_convention::from_string("UNADJUSTED");
    ASSERT_NE(bdc, nullptr);
    const dt::date d = make_date(2023, 7, 15);
    EXPECT_EQ(bdc->adjust(d), d);
}

TEST(BDCFactory, Internal_ModifiedFollowing)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODIFIED_FOLLOWING")), nullptr);
}

TEST(BDCFactory, Internal_ModifiedPreceding)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODIFIED_PRECEDING")), nullptr);
}

TEST(BDCFactory, Internal_LastDay)
{
    ASSERT_NE(dt::business_day_convention::from_string("LAST_DAY"), nullptr);
}

TEST(BDCFactory, Internal_NearestFollowing)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING")), nullptr);
}

TEST(BDCFactory, Internal_NearestPreceding)
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("NEAREST_PRECEDING")), nullptr);
}

// ─── NEAREST_FOLLOWING / NEAREST_PRECEDING adjust ───────────────────────────
//
// Uses a weekends-only calendar (Sat/Sun are non-business days).
// Week: Mon 2023-07-10 … Sun 2023-07-16.

TEST(BDCFactory, NearestFollowing_BusinessDay_Unchanged)
{
    // Monday is a business day → returned as-is.
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 10)), make_date(2023, 7, 10));
}

TEST(BDCFactory, NearestFollowing_Saturday_PrecedingCloser)
{
    // Saturday 2023-07-15: Mon 2023-07-17 is 2 days forward, Fri 2023-07-14 is 1 day back.
    // Preceding is strictly closer → preceding (Friday).
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 15)), make_date(2023, 7, 14));
}

TEST(BDCFactory, NearestFollowing_Sunday_FollowingCloser)
{
    // Sunday 2023-07-16: Mon 2023-07-17 is 1 day forward, Fri 2023-07-14 is 2 days back.
    // Following is strictly closer → following (Monday).
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 16)), make_date(2023, 7, 17));
}

TEST(BDCFactory, NearestFollowing_WednesdayHolidayGoesPreceding)
{
    // Calendar: weekends + Wednesday 2023-07-12 as a holiday.
    // Equidistant: Tue 2023-07-11 (1 day back) and Thu 2023-07-13 (1 day forward).
    // Strata Nearest selects preceding on Wednesday, including a distance tie.
    dt::calendar_registry::register_calendar(
        "BDCF_TIE_FWD",
        dt::util::make_ptr_const<dt::calendar_single>(dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY,
                     {dt::date(2023, 7, 12)})));
    const auto bdc = dt::business_day_convention::from_string("NEAREST_FOLLOWING,BDCF_TIE_FWD");
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 12)), make_date(2023, 7, 11));
}

TEST(BDCFactory, NearestPreceding_TieBreakGoesPreceding)
{
    // Same equidistant scenario as above; NEAREST_PRECEDING → preceding (Tuesday).
    dt::calendar_registry::register_calendar(
        "BDCF_TIE_BWD",
        dt::util::make_ptr_const<dt::calendar_single>(dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY,
                     {dt::date(2023, 7, 12)})));
    const auto bdc = dt::business_day_convention::from_string("NEAREST_PRECEDING,BDCF_TIE_BWD");
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 12)), make_date(2023, 7, 11));
}

TEST(BDCFactory, NearestFollowing_MondayUsesFollowingEvenWhenFarther)
{
    dt::calendar_registry::register_calendar("BDCF_NEAREST_MONDAY",
        dt::util::make_ptr_const<dt::calendar_single>(dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY,
            {dt::date(2023, 7, 10),
                dt::date(2023, 7, 11),
                dt::date(2023, 7, 12),
                dt::date(2023, 7, 13),
                dt::date(2023, 7, 14)})));
    const auto bdc =
        dt::business_day_convention::from_string("NEAREST_FOLLOWING,BDCF_NEAREST_MONDAY");
    // Friday 7th is three days away; Strata's Monday rule selects Monday 17th.
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 10)), make_date(2023, 7, 17));
}

TEST(BDCFactory, NearestPreceding_Saturday_PrecedingCloser)
{
    // Saturday 2023-07-15: preceding (Fri) is closer in both variants.
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_PRECEDING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 15)), make_date(2023, 7, 14));
}

// ─── Error paths ────────────────────────────────────────────────────────────

// Helper: call factory and discard nodiscard result, used in EXPECT_THROW.
auto make_bdc = [](std::string_view s) { (void)dt::business_day_convention::from_string(s); };

TEST(BDCFactory, Error_UnmatchedParen)
{
    EXPECT_THROW(make_bdc("(FRIDAY"), std::invalid_argument);
}

TEST(BDCFactory, Error_AdjustingConventionWithoutCalendar)
{
    // Rejected at parse time in every build type, not on the first adjust().
    EXPECT_ANY_THROW(make_bdc("FOLLOWING"));
    EXPECT_ANY_THROW(make_bdc("MODFOLLOWING"));
    EXPECT_ANY_THROW(make_bdc("(1) & PRECEDING"));
}

// ─── CONVENTION,CALENDAR ────────────────────────────────────────────────────

namespace
{
void register_test_calendars()
{
    // Sat 2023-07-15; Mon 2023-07-17 is a holiday on BDCF_A only and
    // Tue 2023-07-18 on BDCF_B only.
    dt::calendar_registry::register_calendar(
        "BDCF_A", dt::util::make_ptr_const<dt::calendar_single>(dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2023, 7, 17)})));
    dt::calendar_registry::register_calendar(
        "BDCF_B", dt::util::make_ptr_const<dt::calendar_single>(dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2023, 7, 18)})));
}
}  // namespace

TEST(BDCFactory, CalendarName_Single)
{
    register_test_calendars();
    const dt::date sat = make_date(2023, 7, 15);
    EXPECT_EQ(dt::business_day_convention::from_string("FOLLOWING,BDCF_A")->adjust(sat),
        make_date(2023, 7, 18));
    EXPECT_EQ(dt::business_day_convention::from_string("following , BDCF_B")->adjust(sat),
        make_date(2023, 7, 17));
    EXPECT_EQ(dt::business_day_convention::from_string("PRECEDING,BDCF_A")->adjust(sat),
        make_date(2023, 7, 14));
}

TEST(BDCFactory, CalendarName_Combined)
{
    register_test_calendars();
    const dt::date sat = make_date(2023, 7, 15);
    EXPECT_EQ(dt::business_day_convention::from_string("MODFOLLOWING,BDCF_A,BDCF_B")->adjust(sat),
        make_date(2023, 7, 19));
}

TEST(BDCFactory, CalendarName_InSequence)
{
    register_test_calendars();
    // Roll to the 15th (a Saturday in July 2023), then FOLLOWING on BDCF_A.
    const auto bdc = dt::business_day_convention::from_string("(15) & FOLLOWING,BDCF_A");
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 3)), make_date(2023, 7, 18));
}

TEST(BDCFactory, CalendarName_Errors)
{
    register_test_calendars();
    // Missing, unregistered or empty calendar.
    EXPECT_THROW(make_bdc("FOLLOWING"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,NOT_REGISTERED"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,BDCF_A,"), std::invalid_argument);
    // Names are case-sensitive.
    EXPECT_THROW(make_bdc("FOLLOWING,bdcf_a"), std::invalid_argument);
    // Conventions that take no calendar.
    EXPECT_THROW(make_bdc("NONE,BDCF_A"), std::invalid_argument);
    EXPECT_THROW(make_bdc("EOM,BDCF_A"), std::invalid_argument);
    EXPECT_THROW(make_bdc("IMM,BDCF_A"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(15),BDCF_A"), std::invalid_argument);
}

TEST(BDCFactory, ImmCdsIsSupported)
{
    // IMM_CDS was implemented in a049804; from_string("IMM_CDS") must succeed.
    // CDS IMM dates are the 20th of March, June, September, December.
    auto bdc = dt::business_day_convention::from_string("IMM_CDS");
    // 2024-01-15 → next CDS IMM on or after = 2024-03-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 1, 15)), dt::date(2024, 3, 20));
    // 2024-03-20 → on the date itself = 2024-03-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 3, 20)), dt::date(2024, 3, 20));
    // 2024-03-21 → next = 2024-06-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 3, 21)), dt::date(2024, 6, 20));
    // 2024-12-25 → wraps into next year = 2025-03-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 12, 25)), dt::date(2025, 3, 20));
}

TEST(BDCFactory, Error_UnknownBareType)
{
    EXPECT_THROW(make_bdc("DEFINITELY_UNKNOWN_XYZ"), std::invalid_argument);
}

TEST(BDCFactory, Error_UnknownWeekday)
{
    EXPECT_THROW(make_bdc("(BADDAY)"), std::invalid_argument);
}

TEST(BDCFactory, Error_SingleLetterWeekdayPrefix)
{
    EXPECT_THROW(make_bdc("(LFRIDAY)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(NFRIDAY)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(PFRIDAY)"), std::invalid_argument);
}

TEST(BDCFactory, Error_EmptyParens)
{
    EXPECT_THROW(make_bdc("()"), std::invalid_argument);
}

TEST(BDCFactory, Error_TooManyArgs)
{
    EXPECT_THROW(make_bdc("(1,FRIDAY,extra)"), std::invalid_argument);
}

TEST(BDCFactory, Error_NthWeekday_BadWeekday)
{
    EXPECT_THROW(make_bdc("(3,BADDAY)"), std::invalid_argument);
}

TEST(BDCFactory, Error_TwoArg_NonIntFirst)
{
    // (FRIDAY,15) — weekday first without > or <
    EXPECT_THROW(make_bdc("(FRIDAY,15)"), std::invalid_argument);
}

TEST(BDCFactory, Error_SameWeekday_BAPrefix)
{
    // B/A no longer a valid prefix — treated as unknown weekday
    EXPECT_THROW(make_bdc("(BMONDAY)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(AFRIDAY)"), std::invalid_argument);
}

TEST(BDCFactory, Error_UnknownParameterisedType)
{
    EXPECT_THROW(make_bdc("ROLL_DAY(15)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("WEEKDAY(FRIDAY)"), std::invalid_argument);
}


}  // namespace
