// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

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
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "datetimeTest.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace dt = ::datetime;

namespace
{

dt::date make_date(int y, int m, int d)
{
    return dt::date(y, m, d);
}

// Adjusting conventions (FOLLOWING, PRECEDING, ...) need a calendar name:
// registers a weekends-only calendar and returns "<convention>,BDCF_WEEKENDS".
std::string on_weekends(std::string_view convention)
{
    dt::calendar_registry::register_calendar("BDCF_WEEKENDS",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY)));
    return std::string(convention) + ",BDCF_WEEKENDS";
}

// ─── (d) → roll_day ─────────────────────────────────────────────────────────

static void grouped_case_BDCFactory_RollDay_Basic()
{
    const auto bdc = dt::business_day_convention::from_string("(15)");
    ASSERT_NE(bdc, nullptr);
    // July 10 → July 15
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 10)).ymd()).day())),
        15);
}

static void grouped_case_BDCFactory_RollDay_ClampShortMonth()
{
    const auto bdc = dt::business_day_convention::from_string("(31)");
    ASSERT_NE(bdc, nullptr);
    // Feb → clamped to 28
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 2, 1)).ymd()).day())),
        28);
}

static void grouped_case_BDCFactory_RollDay_IgnoreLY_True()
{
    const auto bdc = dt::business_day_convention::from_string("(29,true)");
    ASSERT_NE(bdc, nullptr);
    // Feb 2024 (leap) with ignore_ly=true → clamped to 28
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2024, 2, 1)).ymd()).day())),
        28);
}

static void grouped_case_BDCFactory_RollDay_IgnoreLY_One()
{
    const auto bdc = dt::business_day_convention::from_string("(29,1)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2024, 2, 1)).ymd()).day())),
        28);
}

static void grouped_case_BDCFactory_RollDay_IgnoreLY_False()
{
    const auto bdc = dt::business_day_convention::from_string("(29,false)");
    ASSERT_NE(bdc, nullptr);
    // Feb 2024 (leap) with ignore_ly=false → 29 is valid
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2024, 2, 1)).ymd()).day())),
        29);
}

static void grouped_case_BDCFactory_RollDay_IgnoreLY_Zero()
{
    const auto bdc = dt::business_day_convention::from_string("(29,0)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2024, 2, 1)).ymd()).day())),
        29);
}

// ─── (n,WD) → roll_nth_weekday ──────────────────────────────────────────────

static void grouped_case_BDCFactory_NthWeekday_ThirdFriday()
{
    const auto bdc = dt::business_day_convention::from_string("(3,FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 21);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
}

static void grouped_case_BDCFactory_NthWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(3,FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 1)).ymd()).day())),
        21);
}

static void grouped_case_BDCFactory_NthWeekday_FirstMonday()
{
    const auto bdc = dt::business_day_convention::from_string("(1,MONDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 2, 15));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 6);
}

// ─── (WD) → roll_weekday same ───────────────────────────────────────────────

static void grouped_case_BDCFactory_SameWeekday_Friday()
{
    const auto bdc = dt::business_day_convention::from_string("(FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    // July 19 (Wednesday) → Friday of same ISO week = July 21
    const auto result = bdc->adjust(make_date(2023, 7, 19));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 21);
}

static void grouped_case_BDCFactory_SameWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 19)).ymd()).day())),
        21);
}

static void grouped_case_BDCFactory_SameWeekday_AlreadyOnDay()
{
    const auto bdc = dt::business_day_convention::from_string("(WEDNESDAY)");
    ASSERT_NE(bdc, nullptr);
    const dt::date wed = make_date(2023, 7, 19);
    EXPECT_EQ(bdc->adjust(wed), wed);
}

// ─── (LAST_WD) → roll_weekday last ──────────────────────────────────────────

static void grouped_case_BDCFactory_LastWeekday_LastFriday()
{
    const auto bdc = dt::business_day_convention::from_string("(LAST_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    // Last Friday of July 2023 = July 28
    const auto result = bdc->adjust(make_date(2023, 7, 10));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 28);
}

static void grouped_case_BDCFactory_LastWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(LAST_FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 10)).ymd()).day())),
        28);
}

static void grouped_case_BDCFactory_LastWeekday_LastMonday()
{
    const auto bdc = dt::business_day_convention::from_string("(LAST_MONDAY)");
    ASSERT_NE(bdc, nullptr);
    // Last Monday of Feb 2023 = Feb 27
    const auto result = bdc->adjust(make_date(2023, 2, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 27);
}

// ─── (PREVIOUS_WD) → roll_weekday previous ──────────────────────────────────

static void grouped_case_BDCFactory_PreviousWeekday_AlreadyOnDay()
{
    // July 21, 2023 is a Friday → previous Friday = July 21 itself
    const auto bdc = dt::business_day_convention::from_string("(PREVIOUS_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 21));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 21);
}

static void grouped_case_BDCFactory_PreviousWeekday_RollsBack()
{
    // July 24, 2023 is Monday → previous Friday = July 21
    const auto bdc = dt::business_day_convention::from_string("(PREVIOUS_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 24));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 21);
}

static void grouped_case_BDCFactory_PreviousWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(PREVIOUS_FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 24)).ymd()).day())),
        21);
}

// ─── (NEXT_WD) → roll_weekday next ──────────────────────────────────────────

static void grouped_case_BDCFactory_NextWeekday_AlreadyOnDay()
{
    // July 21, 2023 is a Friday → next Friday = July 21 itself
    const auto bdc = dt::business_day_convention::from_string("(NEXT_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 21));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 21);
}

static void grouped_case_BDCFactory_NextWeekday_RollsForward()
{
    // July 24, 2023 is Monday → next Friday = July 28
    const auto bdc = dt::business_day_convention::from_string("(NEXT_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 24));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 28);
}

static void grouped_case_BDCFactory_NextWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(NEXT_FRI)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 24)).ymd()).day())),
        28);
}

// ─── (WD>d) → roll_weekday after ────────────────────────────────────────────

static void grouped_case_BDCFactory_AfterWeekday_MondayAfter15()
{
    const auto bdc = dt::business_day_convention::from_string("(MONDAY>=15)");
    ASSERT_NE(bdc, nullptr);
    // July 15, 2023 is Saturday → first Monday on/after = July 17
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_GE(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 15);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 17);
}

static void grouped_case_BDCFactory_AfterWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(MON>=15)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 1)).ymd()).day())),
        17);
}

static void grouped_case_BDCFactory_AfterWeekday_ExactlyOnAnchor()
{
    // July 17, 2023 is a Monday; anchor = 17 → should return July 17 itself
    const auto bdc = dt::business_day_convention::from_string("(MONDAY>=17)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 17);
}

// ─── (WD<d) → roll_weekday before ───────────────────────────────────────────

static void grouped_case_BDCFactory_BeforeWeekday_FridayBefore15()
{
    const auto bdc = dt::business_day_convention::from_string("(FRIDAY<=15)");
    ASSERT_NE(bdc, nullptr);
    // July 15, 2023 is Saturday → last Friday on/before = July 14
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_LE(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 15);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 14);
}

static void grouped_case_BDCFactory_BeforeWeekday_ShortForm()
{
    const auto bdc = dt::business_day_convention::from_string("(FRI<=15)");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 1)).ymd()).day())),
        14);
}

static void grouped_case_BDCFactory_BeforeWeekday_ExactlyOnAnchor()
{
    // July 14, 2023 is a Friday; anchor = 14 → should return July 14 itself
    const auto bdc = dt::business_day_convention::from_string("(FRIDAY<=14)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 14);
}

// ─── Strict (WD>d) / (WD<d) ─────────────────────────────────────────────────

static void grouped_case_BDCFactory_StrictWeekday_AfterAndBefore()
{
    // July 17, 2023 is a Monday; July 14 is a Friday.
    const auto after_on = dt::business_day_convention::from_string("(MONDAY>17)");
    ASSERT_NE(after_on, nullptr);
    EXPECT_EQ(after_on->adjust(make_date(2023, 7, 1)), make_date(2023, 7, 24));
    const auto before_on = dt::business_day_convention::from_string("(FRIDAY<14)");
    ASSERT_NE(before_on, nullptr);
    EXPECT_EQ(before_on->adjust(make_date(2023, 7, 1)), make_date(2023, 7, 7));
}

// ─── Case insensitivity ─────────────────────────────────────────────────────

static void grouped_case_BDCFactory_CaseInsensitive_RollDay()
{
    EXPECT_NE(dt::business_day_convention::from_string("(15)"), nullptr);
}

static void grouped_case_BDCFactory_CaseInsensitive_SameWeekday()
{
    const auto     a   = dt::business_day_convention::from_string("(FRIDAY)");
    const auto     b   = dt::business_day_convention::from_string("(friday)");
    const auto     c   = dt::business_day_convention::from_string("(Friday)");
    const dt::date wed = make_date(2023, 7, 19);
    EXPECT_EQ(a->adjust(wed), b->adjust(wed));
    EXPECT_EQ(a->adjust(wed), c->adjust(wed));
}

static void grouped_case_BDCFactory_CaseInsensitive_LastWeekday()
{
    const auto     a    = dt::business_day_convention::from_string("(LAST_FRIDAY)");
    const auto     b    = dt::business_day_convention::from_string("(last_friday)");
    const dt::date base = make_date(2023, 7, 10);
    EXPECT_EQ(a->adjust(base), b->adjust(base));
}

static void grouped_case_BDCFactory_CaseInsensitive_AfterBefore()
{
    const auto     a    = dt::business_day_convention::from_string("(MONDAY>=15)");
    const auto     b    = dt::business_day_convention::from_string("(monday>15)");
    const dt::date base = make_date(2023, 7, 1);
    EXPECT_EQ(a->adjust(base), b->adjust(base));
}

// ─── Whitespace tolerance ───────────────────────────────────────────────────

static void grouped_case_BDCFactory_Whitespace_RollDay()
{
    const auto bdc = dt::business_day_convention::from_string("  ( 15 )  ");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 10)).ymd()).day())),
        15);
}

static void grouped_case_BDCFactory_Whitespace_NthWeekday()
{
    const auto bdc = dt::business_day_convention::from_string("( 3 , FRIDAY )");
    ASSERT_NE(bdc, nullptr);
    EXPECT_EQ(
        static_cast<int>(static_cast<unsigned>((bdc->adjust(make_date(2023, 7, 1)).ymd()).day())),
        21);
}

// ─── A & B → sequence ───────────────────────────────────────────────────────

static void grouped_case_BDCFactory_Sequence_TwoElements()
{
    // (15) → roll to 15th, then (LAST_FRIDAY) → last Friday of that month
    // July 15, 2023 is a Saturday; last Friday of July 2023 = July 28
    const auto bdc = dt::business_day_convention::from_string("(15) & (LAST_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 10));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 28);
}

static void grouped_case_BDCFactory_Sequence_ThreeElements()
{
    // (1) → 1st, (3,WEDNESDAY) → 3rd Wed, (LAST_FRIDAY) → last Friday
    const auto bdc =
        dt::business_day_convention::from_string("(1) & (3,WEDNESDAY) & (LAST_FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 10));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
}

static void grouped_case_BDCFactory_Sequence_AllWeekdayForms()
{
    // (MONDAY>=10) then same-week Friday
    const auto bdc = dt::business_day_convention::from_string("(MONDAY>=10) & (FRIDAY)");
    ASSERT_NE(bdc, nullptr);
    const auto result = bdc->adjust(make_date(2023, 7, 1));
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
}

// ─── FpML bare names ────────────────────────────────────────────────────────

static void grouped_case_BDCFactory_FpML_None()
{
    const auto bdc = dt::business_day_convention::from_string("NONE");
    ASSERT_NE(bdc, nullptr);
    // UNADJUSTED passes through unchanged
    const dt::date d = make_date(2023, 7, 15);
    EXPECT_EQ(bdc->adjust(d), d);
    EXPECT_TRUE(bdc->is_unadjusted());
    EXPECT_FALSE(dt::business_day_convention::from_string("EOM")->is_unadjusted());

    // FpML day and weekday rolls: "15" is (15); "MON" is the same or next Monday.
    const dt::date saturday = make_date(2024, 3, 9);
    EXPECT_EQ(
        dt::business_day_convention::from_string("15")->adjust(saturday), make_date(2024, 3, 15));
    EXPECT_EQ(dt::business_day_convention::from_string("15")->to_string(), "15");
    EXPECT_EQ(
        dt::business_day_convention::from_string("MON")->adjust(saturday), make_date(2024, 3, 11));
    EXPECT_EQ(dt::business_day_convention::from_string("MON")->adjust(make_date(2024, 3, 11)),
        make_date(2024, 3, 11));
    EXPECT_THROW((void)dt::business_day_convention::from_string("31"), std::invalid_argument);
    EXPECT_THROW((void)dt::business_day_convention::from_string("0"), std::invalid_argument);
    EXPECT_THROW(
        (void)dt::business_day_convention::from_string("15,BDCF_WEEKENDS"), std::invalid_argument);
}

static void grouped_case_BDCFactory_FpML_NotApplicable()
{
    const auto bdc = dt::business_day_convention::from_string("NOTAPPLICABLE");
    ASSERT_NE(bdc, nullptr);
    const dt::date d = make_date(2023, 7, 15);
    EXPECT_EQ(bdc->adjust(d), d);
}

static void grouped_case_BDCFactory_FpML_Following()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("FOLLOWING")), nullptr);
}

static void grouped_case_BDCFactory_FpML_Preceding()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("PRECEDING")), nullptr);
}

static void grouped_case_BDCFactory_FpML_ModFollowing()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODFOLLOWING")), nullptr);
}

static void grouped_case_BDCFactory_FpML_ModPreceding()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODPRECEDING")), nullptr);
}

static void grouped_case_BDCFactory_FpML_FRN()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("FRN")), nullptr);
}

static void grouped_case_BDCFactory_FpML_EOM()
{
    ASSERT_NE(dt::business_day_convention::from_string("EOM"), nullptr);
}

static void grouped_case_BDCFactory_FpML_CaseInsensitive()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("following")), nullptr);
    ASSERT_NE(dt::business_day_convention::from_string("none"), nullptr);
    ASSERT_NE(dt::business_day_convention::from_string("eom"), nullptr);
}

// ─── Internal bare names ────────────────────────────────────────────────────

static void grouped_case_BDCFactory_Internal_Unadjusted()
{
    const auto bdc = dt::business_day_convention::from_string("UNADJUSTED");
    ASSERT_NE(bdc, nullptr);
    const dt::date d = make_date(2023, 7, 15);
    EXPECT_EQ(bdc->adjust(d), d);
}

static void grouped_case_BDCFactory_Internal_ModifiedFollowing()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODIFIED_FOLLOWING")), nullptr);
}

TEST(BDCFactory, ModifiedFollowingBiMonthly)
{
    using rule = dt::business_day_convention_enum;
    using bdc  = dt::business_day_convention_from_convention;
    const auto weekends =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    const bdc half_month(rule::MODIFIED_FOLLOWING_BI_MONTHLY, weekends);
    const bdc modified(rule::MODIFIED_FOLLOWING, weekends);

    EXPECT_EQ(half_month.adjust(make_date(2026, 11, 14)), make_date(2026, 11, 13));
    EXPECT_EQ(half_month.adjust(make_date(2026, 11, 15)), make_date(2026, 11, 13));
    EXPECT_EQ(modified.adjust(make_date(2026, 11, 14)), make_date(2026, 11, 16));
    // Month/year ends still use the ordinary ModifiedFollowing fallback.
    EXPECT_EQ(half_month.adjust(make_date(2026, 10, 31)), make_date(2026, 10, 30));
    EXPECT_EQ(half_month.adjust(make_date(2022, 12, 31)), make_date(2022, 12, 30));
    // Following may land on the 15th or stay in the second half of the month.
    EXPECT_EQ(half_month.adjust(make_date(2026, 6, 13)), make_date(2026, 6, 15));
    EXPECT_EQ(half_month.adjust(make_date(2026, 11, 21)), make_date(2026, 11, 23));
    // Business days on either side of the boundary stay unchanged.
    EXPECT_EQ(half_month.adjust(make_date(2026, 9, 15)), make_date(2026, 9, 15));
    EXPECT_EQ(half_month.adjust(make_date(2026, 11, 16)), make_date(2026, 11, 16));

    std::vector<dt::date> holidays;
    for (int day = 1; day <= 15; ++day)
    {
        holidays.emplace_back(2026, 11, day);
    }
    const auto closed_first_half =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY, holidays);
    const bdc holiday_rule(rule::MODIFIED_FOLLOWING_BI_MONTHLY, closed_first_half);
    // Preceding is applied once to the original date, even across month end.
    EXPECT_EQ(holiday_rule.adjust(make_date(2026, 11, 14)), make_date(2026, 10, 30));
    // A weekday holiday crossing the 15th also falls back.
    EXPECT_EQ(holiday_rule.adjust(make_date(2026, 11, 13)), make_date(2026, 10, 30));

    for (const auto* name : {"MODIFIED_FOLLOWING_BI_MONTHLY",
             "ModifiedFollowingBiMonthly",
             "modifiedfollowingbimonthly"})
    {
        const auto parsed = dt::business_day_convention::from_string(on_weekends(name));
        EXPECT_EQ(parsed->adjust(make_date(2026, 11, 14)), make_date(2026, 11, 13));
        EXPECT_THROW((void)dt::business_day_convention::from_string(name), std::invalid_argument);
    }
    EXPECT_TRUE(bdc::requires_calendar(rule::MODIFIED_FOLLOWING_BI_MONTHLY));
    EXPECT_THROW(bdc(rule::MODIFIED_FOLLOWING_BI_MONTHLY, nullptr), std::invalid_argument);
}

static void grouped_case_BDCFactory_Internal_ModifiedPreceding()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("MODIFIED_PRECEDING")), nullptr);
}

static void grouped_case_BDCFactory_Internal_NearestFollowing()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING")), nullptr);
}

static void grouped_case_BDCFactory_Internal_NearestPreceding()
{
    ASSERT_NE(dt::business_day_convention::from_string(on_weekends("NEAREST_PRECEDING")), nullptr);
}

// ─── NEAREST_FOLLOWING / NEAREST_PRECEDING adjust ───────────────────────────
//
// Uses a weekends-only calendar (Sat/Sun are non-business days).
// Week: Mon 2023-07-10 … Sun 2023-07-16.

static void grouped_case_BDCFactory_NearestFollowing_BusinessDay_Unchanged()
{
    // Monday is a business day → returned as-is.
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 10)), make_date(2023, 7, 10));
}

static void grouped_case_BDCFactory_NearestFollowing_Saturday_PrecedingCloser()
{
    // Saturday 2023-07-15: Mon 2023-07-17 is 2 days forward, Fri 2023-07-14 is 1 day back.
    // Preceding is strictly closer → preceding (Friday).
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 15)), make_date(2023, 7, 14));
}

static void grouped_case_BDCFactory_NearestFollowing_Sunday_FollowingCloser()
{
    // Sunday 2023-07-16: Mon 2023-07-17 is 1 day forward, Fri 2023-07-14 is 2 days back.
    // Following is strictly closer → following (Monday).
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_FOLLOWING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 16)), make_date(2023, 7, 17));
}

static void grouped_case_BDCFactory_NearestFollowing_WednesdayHolidayGoesPreceding()
{
    // Calendar: weekends + Wednesday 2023-07-12 as a holiday.
    // Equidistant: Tue 2023-07-11 (1 day back) and Thu 2023-07-13 (1 day forward).
    // Strata Nearest selects preceding on Wednesday, including a distance tie.
    dt::calendar_registry::register_calendar("BDCF_TIE_FWD",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {dt::date(2023, 7, 12)})));
    const auto bdc = dt::business_day_convention::from_string("NEAREST_FOLLOWING,BDCF_TIE_FWD");
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 12)), make_date(2023, 7, 11));
}

static void grouped_case_BDCFactory_NearestPreceding_TieBreakGoesPreceding()
{
    // Same equidistant scenario as above; NEAREST_PRECEDING → preceding (Tuesday).
    dt::calendar_registry::register_calendar("BDCF_TIE_BWD",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {dt::date(2023, 7, 12)})));
    const auto bdc = dt::business_day_convention::from_string("NEAREST_PRECEDING,BDCF_TIE_BWD");
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 12)), make_date(2023, 7, 11));
}

static void grouped_case_BDCFactory_NearestFollowing_MondayUsesFollowingEvenWhenFarther()
{
    dt::calendar_registry::register_calendar("BDCF_NEAREST_MONDAY",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY,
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

static void grouped_case_BDCFactory_NearestPreceding_Saturday_PrecedingCloser()
{
    // Saturday 2023-07-15: preceding (Fri) is closer in both variants.
    const auto bdc = dt::business_day_convention::from_string(on_weekends("NEAREST_PRECEDING"));
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 15)), make_date(2023, 7, 14));
}

// ─── Error paths ────────────────────────────────────────────────────────────

// Helper: call factory and discard nodiscard result, used in EXPECT_THROW.
auto make_bdc = [](std::string_view s) { (void)dt::business_day_convention::from_string(s); };

static void grouped_case_BDCFactory_Error_UnmatchedParen()
{
    EXPECT_THROW(make_bdc("(FRIDAY"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_EmptySequencePart()
{
    // Rejected before any part is parsed, so the calendars need not be registered.
    for (const char* str : {"",
             "  ",
             "&",
             "-2D,BDCF_A&",
             "&PRECEDING,BDCF_A",
             "-2D,BDCF_A&&PRECEDING,BDCF_A",
             "-2D,BDCF_A& &PRECEDING,BDCF_A"})
    {
        try
        {
            make_bdc(str);
            ADD_FAILURE() << "accepted '" << str << "'";
        }
        catch (const std::invalid_argument& e)
        {
            EXPECT_NE(std::string(e.what()).find("empty convention"), std::string::npos)
                << "'" << str << "': " << e.what();
        }
    }
}

static void grouped_case_BDCFactory_Error_AdjustingConventionWithoutCalendar()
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
    dt::calendar_registry::register_calendar("BDCF_A",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2023, 7, 17)})));
    dt::calendar_registry::register_calendar("BDCF_B",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2023, 7, 18)})));
}
}  // namespace

static void grouped_case_BDCFactory_CalendarName_Single()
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

static void grouped_case_BDCFactory_CalendarName_Combined()
{
    register_test_calendars();
    const dt::date sat = make_date(2023, 7, 15);
    EXPECT_EQ(dt::business_day_convention::from_string("MODFOLLOWING,BDCF_A+BDCF_B")->adjust(sat),
        make_date(2023, 7, 19));
    // Union: a business day on either calendar.
    EXPECT_EQ(dt::business_day_convention::from_string("FOLLOWING,BDCF_A~BDCF_B")->adjust(sat),
        make_date(2023, 7, 17));
    EXPECT_EQ(dt::business_day_convention::from_string("1B,BDCF_A ~ BDCF_B")->adjust(sat),
        make_date(2023, 7, 17));
}

static void grouped_case_BDCFactory_CalendarName_InSequence()
{
    register_test_calendars();
    // Roll to the 15th (a Saturday in July 2023), then FOLLOWING on BDCF_A.
    const auto bdc = dt::business_day_convention::from_string("(15) & FOLLOWING,BDCF_A");
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 3)), make_date(2023, 7, 18));
}

static void grouped_case_BDCFactory_CalendarName_ShiftThenRollInSequence()
{
    // BDCF_EUTA: Sat/Sun and Wed 2023-07-12. BDCF_GBLO: Sat/Sun and Fri 2023-07-07.
    dt::calendar_registry::register_calendar("BDCF_EUTA",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2023, 7, 12)})));
    dt::calendar_registry::register_calendar("BDCF_GBLO",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2023, 7, 7)})));

    // Two business days back on BDCF_EUTA, then PRECEDING on BDCF_GBLO.
    const auto bdc = dt::business_day_convention::from_string("-2D,BDCF_EUTA&PRECEDING,BDCF_GBLO");
    ASSERT_NE(std::dynamic_pointer_cast<const dt::business_day_convention_sequence>(bdc), nullptr);
    // Thu 13 → Mon 10 (skips the BDCF_EUTA holiday); a BDCF_GBLO business day.
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 13)), make_date(2023, 7, 10));
    // Tue 11 → Fri 7, a BDCF_GBLO holiday → Thu 6.
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 11)), make_date(2023, 7, 6));
    // Mon 10 → Thu 6.
    EXPECT_EQ(bdc->adjust(make_date(2023, 7, 10)), make_date(2023, 7, 6));

    // The parts apply left to right: rolling first leaves Tue 11, then Fri 7.
    const auto reversed =
        dt::business_day_convention::from_string("PRECEDING,BDCF_GBLO&-2D,BDCF_EUTA");
    EXPECT_EQ(reversed->adjust(make_date(2023, 7, 11)), make_date(2023, 7, 7));

    // Spaces around '&' are ignored; each part may combine calendars.
    const auto spaced =
        dt::business_day_convention::from_string("  -2D,BDCF_EUTA  &  PRECEDING,BDCF_GBLO ");
    const auto combined =
        dt::business_day_convention::from_string("-2B,BDCF_EUTA&PRECEDING,BDCF_GBLO+BDCF_EUTA");
    for (dt::date d = make_date(2023, 6, 1); d < make_date(2023, 9, 1); ++d)
    {
        EXPECT_EQ(spaced->adjust(d), bdc->adjust(d)) << d.to_string();
        EXPECT_EQ(combined->adjust(d), bdc->adjust(d)) << d.to_string();
    }
}

TEST(BDCFactory, EndOfMonthWithOptionalCalendar)
{
    using bdc = dt::business_day_convention;
    dt::calendar_registry::register_calendar("BDCF_EOM",
        dt::util::make_ptr_const<dt::calendar_single>(
            dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY, {make_date(2026, 8, 31)})));

    const auto calendar_end = bdc::from_string("EOM");
    const auto business_end = bdc::from_string("EOM,BDCF_EOM");
    EXPECT_EQ(business_end->to_string(), "EOM,BDCF_EOM");
    // Monday is a holiday, immediately after a weekend.
    const auto august = make_date(2026, 8, 3);
    EXPECT_EQ(calendar_end->adjust(august), make_date(2026, 8, 31));
    EXPECT_EQ(business_end->adjust(august), make_date(2026, 8, 28));
    EXPECT_EQ(business_end->adjust(make_date(2024, 2, 1)), make_date(2024, 2, 29));
    EXPECT_EQ(business_end->adjust(make_date(2026, 2, 1)), make_date(2026, 2, 27));

    register_test_calendars();
    EXPECT_EQ(bdc::from_string("eom , BDCF_A+BDCF_EOM")->adjust(august), make_date(2026, 8, 28));
    EXPECT_EQ(bdc::from_string("EOM,BDCF_A~BDCF_EOM")->adjust(august), make_date(2026, 8, 31));
    EXPECT_EQ(bdc::from_string("EOM,BDCF_EOM&1D,BDCF_EOM")->adjust(august), make_date(2026, 9, 1));
    EXPECT_THROW(make_bdc("EOM,"), std::invalid_argument);
    EXPECT_THROW(make_bdc("EOM,NOT_REGISTERED"), std::invalid_argument);
    // The enum names are C++ only, even when supplied with a valid calendar.
    EXPECT_THROW(make_bdc("LAST_DAY"), std::invalid_argument);
    EXPECT_THROW(make_bdc("LAST_BUSINESS_DAY,BDCF_EOM"), std::invalid_argument);
}

static void grouped_case_BDCFactory_CalendarName_Errors()
{
    register_test_calendars();
    // Missing, unregistered or empty calendar.
    EXPECT_THROW(make_bdc("FOLLOWING"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,NOT_REGISTERED"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,BDCF_A,"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,BDCF_A+"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,+BDCF_A"), std::invalid_argument);
    // Calendars are combined with '+'; a second comma is rejected.
    EXPECT_THROW(make_bdc("FOLLOWING,BDCF_A,BDCF_B"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,BDCF_A~"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FOLLOWING,BDCF_A~NOT_REGISTERED"), std::invalid_argument);
    // Names are case-sensitive.
    EXPECT_THROW(make_bdc("FOLLOWING,bdcf_a"), std::invalid_argument);
    // Conventions that take no calendar.
    EXPECT_THROW(make_bdc("NONE,BDCF_A"), std::invalid_argument);
    EXPECT_THROW(make_bdc("FIRST_DAY,BDCF_A"), std::invalid_argument);
    EXPECT_THROW(make_bdc("IMM,BDCF_A"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(15),BDCF_A"), std::invalid_argument);
}

TEST(BDCFactory, ImmCdsIsSupported)
{
    // IMMCDS was implemented in a049804; from_string("IMMCDS") must succeed.
    // CDS IMM dates are the 20th of March, June, September, December.
    auto bdc = dt::business_day_convention::from_string("IMMCDS");
    // 2024-01-15 → next CDS IMM on or after = 2024-03-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 1, 15)), dt::date(2024, 3, 20));
    // 2024-03-20 → on the date itself = 2024-03-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 3, 20)), dt::date(2024, 3, 20));
    // 2024-03-21 → next = 2024-06-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 3, 21)), dt::date(2024, 6, 20));
    // 2024-12-25 → wraps into next year = 2025-03-20
    EXPECT_EQ(bdc->adjust(dt::date(2024, 12, 25)), dt::date(2025, 3, 20));
}

static void grouped_case_BDCFactory_Error_UnknownBareType()
{
    EXPECT_THROW(make_bdc("DEFINITELY_UNKNOWN_XYZ"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_UnknownWeekday()
{
    EXPECT_THROW(make_bdc("(BADDAY)"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_SingleLetterWeekdayPrefix()
{
    EXPECT_THROW(make_bdc("(LFRIDAY)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(NFRIDAY)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(PFRIDAY)"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_EmptyParens()
{
    EXPECT_THROW(make_bdc("()"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_TooManyArgs()
{
    EXPECT_THROW(make_bdc("(1,FRIDAY,extra)"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_NthWeekday_BadWeekday()
{
    EXPECT_THROW(make_bdc("(3,BADDAY)"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_TwoArg_NonIntFirst()
{
    // (FRIDAY,15) — weekday first without > or <
    EXPECT_THROW(make_bdc("(FRIDAY,15)"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_SameWeekday_BAPrefix()
{
    // B/A no longer a valid prefix — treated as unknown weekday
    EXPECT_THROW(make_bdc("(BMONDAY)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("(AFRIDAY)"), std::invalid_argument);
}

static void grouped_case_BDCFactory_Error_UnknownParameterisedType()
{
    EXPECT_THROW(make_bdc("ROLL_DAY(15)"), std::invalid_argument);
    EXPECT_THROW(make_bdc("WEEKDAY(FRIDAY)"), std::invalid_argument);
}

}  // namespace

// Related cases share scenario-level test results; each helper keeps fatal failures local.
TEST(BDCFactory, RollByDay)
{
    {
        SCOPED_TRACE("RollDay_Basic");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_RollDay_Basic());
    }
    {
        SCOPED_TRACE("RollDay_ClampShortMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_RollDay_ClampShortMonth());
    }
    {
        SCOPED_TRACE("RollDay_IgnoreLY_True");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_RollDay_IgnoreLY_True());
    }
    {
        SCOPED_TRACE("RollDay_IgnoreLY_One");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_RollDay_IgnoreLY_One());
    }
    {
        SCOPED_TRACE("RollDay_IgnoreLY_False");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_RollDay_IgnoreLY_False());
    }
    {
        SCOPED_TRACE("RollDay_IgnoreLY_Zero");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_RollDay_IgnoreLY_Zero());
    }
}

TEST(BDCFactory, NthWeekdayRolls)
{
    {
        SCOPED_TRACE("NthWeekday_ThirdFriday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NthWeekday_ThirdFriday());
    }
    {
        SCOPED_TRACE("NthWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NthWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("NthWeekday_FirstMonday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NthWeekday_FirstMonday());
    }
}

TEST(BDCFactory, WeekdayRolls)
{
    {
        SCOPED_TRACE("SameWeekday_Friday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_SameWeekday_Friday());
    }
    {
        SCOPED_TRACE("SameWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_SameWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("SameWeekday_AlreadyOnDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_SameWeekday_AlreadyOnDay());
    }
    {
        SCOPED_TRACE("LastWeekday_LastFriday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_LastWeekday_LastFriday());
    }
    {
        SCOPED_TRACE("LastWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_LastWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("LastWeekday_LastMonday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_LastWeekday_LastMonday());
    }
    {
        SCOPED_TRACE("PreviousWeekday_AlreadyOnDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_PreviousWeekday_AlreadyOnDay());
    }
    {
        SCOPED_TRACE("PreviousWeekday_RollsBack");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_PreviousWeekday_RollsBack());
    }
    {
        SCOPED_TRACE("PreviousWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_PreviousWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("NextWeekday_AlreadyOnDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NextWeekday_AlreadyOnDay());
    }
    {
        SCOPED_TRACE("NextWeekday_RollsForward");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NextWeekday_RollsForward());
    }
    {
        SCOPED_TRACE("NextWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NextWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("AfterWeekday_MondayAfter15");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_AfterWeekday_MondayAfter15());
    }
    {
        SCOPED_TRACE("AfterWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_AfterWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("AfterWeekday_ExactlyOnAnchor");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_AfterWeekday_ExactlyOnAnchor());
    }
    {
        SCOPED_TRACE("BeforeWeekday_FridayBefore15");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_BeforeWeekday_FridayBefore15());
    }
    {
        SCOPED_TRACE("BeforeWeekday_ShortForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_BeforeWeekday_ShortForm());
    }
    {
        SCOPED_TRACE("BeforeWeekday_ExactlyOnAnchor");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_BeforeWeekday_ExactlyOnAnchor());
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_StrictWeekday_AfterAndBefore());
    }
}

TEST(BDCFactory, FactoryStringNormalization)
{
    {
        SCOPED_TRACE("CaseInsensitive_RollDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CaseInsensitive_RollDay());
    }
    {
        SCOPED_TRACE("CaseInsensitive_SameWeekday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CaseInsensitive_SameWeekday());
    }
    {
        SCOPED_TRACE("CaseInsensitive_LastWeekday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CaseInsensitive_LastWeekday());
    }
    {
        SCOPED_TRACE("CaseInsensitive_AfterBefore");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CaseInsensitive_AfterBefore());
    }
    {
        SCOPED_TRACE("Whitespace_RollDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Whitespace_RollDay());
    }
    {
        SCOPED_TRACE("Whitespace_NthWeekday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Whitespace_NthWeekday());
    }
}

TEST(BDCFactory, ConventionSequences)
{
    {
        SCOPED_TRACE("Sequence_TwoElements");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Sequence_TwoElements());
    }
    {
        SCOPED_TRACE("Sequence_ThreeElements");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Sequence_ThreeElements());
    }
    {
        SCOPED_TRACE("Sequence_AllWeekdayForms");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Sequence_AllWeekdayForms());
    }
}

TEST(BDCFactory, NamedConventions)
{
    {
        SCOPED_TRACE("FpML_None");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_None());
    }
    {
        SCOPED_TRACE("FpML_NotApplicable");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_NotApplicable());
    }
    {
        SCOPED_TRACE("FpML_Following");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_Following());
    }
    {
        SCOPED_TRACE("FpML_Preceding");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_Preceding());
    }
    {
        SCOPED_TRACE("FpML_ModFollowing");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_ModFollowing());
    }
    {
        SCOPED_TRACE("FpML_ModPreceding");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_ModPreceding());
    }
    {
        SCOPED_TRACE("FpML_FRN");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_FRN());
    }
    {
        SCOPED_TRACE("FpML_EOM");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_EOM());
    }
    {
        SCOPED_TRACE("FpML_CaseInsensitive");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_FpML_CaseInsensitive());
    }
    {
        SCOPED_TRACE("Internal_Unadjusted");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Internal_Unadjusted());
    }
    {
        SCOPED_TRACE("Internal_ModifiedFollowing");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Internal_ModifiedFollowing());
    }
    {
        SCOPED_TRACE("Internal_ModifiedPreceding");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Internal_ModifiedPreceding());
    }
    {
        SCOPED_TRACE("Internal_NearestFollowing");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Internal_NearestFollowing());
    }
    {
        SCOPED_TRACE("Internal_NearestPreceding");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Internal_NearestPreceding());
    }
}

TEST(BDCFactory, NearestBusinessDayRules)
{
    {
        SCOPED_TRACE("NearestFollowing_BusinessDay_Unchanged");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NearestFollowing_BusinessDay_Unchanged());
    }
    {
        SCOPED_TRACE("NearestFollowing_Saturday_PrecedingCloser");
        EXPECT_NO_FATAL_FAILURE(
            grouped_case_BDCFactory_NearestFollowing_Saturday_PrecedingCloser());
    }
    {
        SCOPED_TRACE("NearestFollowing_Sunday_FollowingCloser");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NearestFollowing_Sunday_FollowingCloser());
    }
    {
        SCOPED_TRACE("NearestFollowing_WednesdayHolidayGoesPreceding");
        EXPECT_NO_FATAL_FAILURE(
            grouped_case_BDCFactory_NearestFollowing_WednesdayHolidayGoesPreceding());
    }
    {
        SCOPED_TRACE("NearestPreceding_TieBreakGoesPreceding");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_NearestPreceding_TieBreakGoesPreceding());
    }
    {
        SCOPED_TRACE("NearestFollowing_MondayUsesFollowingEvenWhenFarther");
        EXPECT_NO_FATAL_FAILURE(
            grouped_case_BDCFactory_NearestFollowing_MondayUsesFollowingEvenWhenFarther());
    }
    {
        SCOPED_TRACE("NearestPreceding_Saturday_PrecedingCloser");
        EXPECT_NO_FATAL_FAILURE(
            grouped_case_BDCFactory_NearestPreceding_Saturday_PrecedingCloser());
    }
}

TEST(BDCFactory, CalendarResolution)
{
    {
        SCOPED_TRACE("CalendarName_Single");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CalendarName_Single());
    }
    {
        SCOPED_TRACE("CalendarName_Combined");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CalendarName_Combined());
    }
    {
        SCOPED_TRACE("CalendarName_InSequence");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CalendarName_InSequence());
    }
    {
        SCOPED_TRACE("CalendarName_ShiftThenRollInSequence");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CalendarName_ShiftThenRollInSequence());
    }
    {
        SCOPED_TRACE("CalendarName_Errors");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_CalendarName_Errors());
    }
}

TEST(BDCFactory, InvalidFactoryInputs)
{
    {
        SCOPED_TRACE("Error_UnmatchedParen");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_UnmatchedParen());
    }
    {
        SCOPED_TRACE("Error_EmptySequencePart");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_EmptySequencePart());
    }
    {
        SCOPED_TRACE("Error_AdjustingConventionWithoutCalendar");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_AdjustingConventionWithoutCalendar());
    }
    {
        SCOPED_TRACE("Error_UnknownBareType");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_UnknownBareType());
    }
    {
        SCOPED_TRACE("Error_UnknownWeekday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_UnknownWeekday());
    }
    {
        SCOPED_TRACE("Error_SingleLetterWeekdayPrefix");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_SingleLetterWeekdayPrefix());
    }
    {
        SCOPED_TRACE("Error_EmptyParens");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_EmptyParens());
    }
    {
        SCOPED_TRACE("Error_TooManyArgs");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_TooManyArgs());
    }
    {
        SCOPED_TRACE("Error_NthWeekday_BadWeekday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_NthWeekday_BadWeekday());
    }
    {
        SCOPED_TRACE("Error_TwoArg_NonIntFirst");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_TwoArg_NonIntFirst());
    }
    {
        SCOPED_TRACE("Error_SameWeekday_BAPrefix");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_SameWeekday_BAPrefix());
    }
    {
        SCOPED_TRACE("Error_UnknownParameterisedType");
        EXPECT_NO_FATAL_FAILURE(grouped_case_BDCFactory_Error_UnknownParameterisedType());
    }
}

// from_string() keeps its text, so a convention can be written out and read back.
TEST(BDCFactory, ToStringIsTheTextFromStringWasGiven)
{
    const auto weekdays = dt::util::make_ptr_const<dt::calendar_single>(
        dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY));
    dt::calendar_registry::register_calendar("BDC_TEXT_TEST", weekdays);
    const std::string text   = "MODFOLLOWING,BDC_TEXT_TEST";
    const auto        parsed = dt::business_day_convention::from_string(text);
    EXPECT_EQ(parsed->to_string(), text);
    const auto again = dt::business_day_convention::from_string(parsed->to_string());
    EXPECT_EQ(again->adjust(dt::date(2026, 8, 1)), parsed->adjust(dt::date(2026, 8, 1)));
    EXPECT_EQ(dt::business_day_convention::from_string("(15) & (LAST_FRIDAY)")->to_string(),
        "(15) & (LAST_FRIDAY)");
    dt::calendar_registry::unregister_calendar("BDC_TEXT_TEST");

    // A convention made by a constructor has no text.
    EXPECT_TRUE(
        dt::business_day_convention_from_convention(dt::business_day_convention_enum::UNADJUSTED)
            .to_string()
            .empty());
}
