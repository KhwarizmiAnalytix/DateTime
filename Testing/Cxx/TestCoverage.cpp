// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/*
 * Coverage gap tests: exercises paths not reached by other test suites.
 */

#include <functional>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "date.h"
#include "datetimeTest.h"
#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "tenor.h"

namespace dt = ::datetime;

// ─── datetime.h gaps ────────────────────────────────────────────────────────

static void grouped_case_CovDatetime_ToSysDaysAndImplicitConversion()
{
    dt::date          d(2024, 1, 15);
    auto                  sys      = d.to_sys_days();
    std::chrono::sys_days implicit = d;
    EXPECT_EQ(sys, implicit);
}

static void grouped_case_CovDatetime_PostIncrementDecrement()
{
    dt::date d(2014, 12, 27);  // 2014-12-27
    dt::date before_inc = d++;
    EXPECT_EQ(before_inc, dt::date(2014, 12, 27));
    EXPECT_EQ(d, dt::date(2014, 12, 28));

    dt::date before_dec = d--;
    EXPECT_EQ(before_dec, dt::date(2014, 12, 28));
    EXPECT_EQ(d, dt::date(2014, 12, 27));
}

static void grouped_case_CovDatetime_StreamOutput()
{
    dt::date       d(2024, 1, 15);
    std::ostringstream oss;
    oss << d;
    EXPECT_EQ(oss.str(), "2024-01-15");
}

static void grouped_case_CovDatetime_StdHashDatetime()
{
    dt::date d1(2024, 1, 15);
    dt::date d2(2024, 1, 15);
    dt::date d3(2024, 1, 16);

    std::hash<dt::date> h;
    EXPECT_EQ(h(d1), h(d2));
    EXPECT_NE(h(d1), h(d3));
}

static void grouped_case_CovDatetime_HashCombineAndHashPair()
{
    dt::date d1(2024, 1, 15);
    dt::date d2(2024, 6, 30);
    auto         p  = std::make_pair(d1, d2);
    auto         p2 = std::make_pair(d2, d1);

    std::hash<std::pair<dt::date, dt::date>> h;
    auto                                             h1 = h(p);
    auto                                             h2 = h(p2);
    (void)h1;
    (void)h2;

    std::unordered_map<std::pair<dt::date, dt::date>, int, dt::pair_hash> m;
    m[p]  = 1;
    m[p2] = 2;
    EXPECT_EQ(m[p], 1);
    EXPECT_EQ(m[p2], 2);
}

// ─── datetime_helper.h gaps ─────────────────────────────────────────────────

static void grouped_case_CovDatetimeHelper_NextBusinessDaysAllWeekdays()
{
    for (unsigned i = 1; i <= 7; ++i)
    {
        std::chrono::weekday wd{i % 7};
        auto                 arr = dt::calendar_single::next_business_days(wd);
        EXPECT_EQ(arr.size(), 5u);
    }
}

static void grouped_case_CovCalendar_IsWeekendNone()
{
    dt::calendar_single cal(dt::weekend_enum::NONE);
    dt::date     monday(2024, 1, 15);
    EXPECT_FALSE(cal.is_weekend(monday));
    dt::date saturday(2024, 1, 20);
    EXPECT_FALSE(cal.is_weekend(saturday));
}

static void grouped_case_CovCalendar_IsWeekendThursdayFridaySunday()
{
    dt::calendar_single cal(dt::weekend_enum::THURSDAY_FRIDAY_SUNDAY);
    dt::date     thursday(2024, 1, 11);
    dt::date     friday(2024, 1, 12);
    dt::date     sunday(2024, 1, 14);
    dt::date     monday(2024, 1, 15);

    EXPECT_TRUE(cal.is_weekend(thursday));
    EXPECT_TRUE(cal.is_weekend(friday));
    EXPECT_TRUE(cal.is_weekend(sunday));
    EXPECT_FALSE(cal.is_weekend(monday));
}

static void grouped_case_CovCalendar_InvalidWeekendTypeThrowsOnConstruction()
{
    // calendar::initialize() validates the enum, so an invalid weekend type
    // throws during construction rather than inside is_weekend.
    EXPECT_THROW(dt::calendar_single(static_cast<dt::weekend_enum>(999)), std::exception);
}

static void grouped_case_CovDatetimeHelper_DayOfMonth()
{
    dt::date d(2024, 1, 15);
    EXPECT_EQ(d.day(), 15);
    EXPECT_NE(d.day(), 14);
}

// ─── tenor.h gaps ────────────────────────────────────────────────────────────

static void grouped_case_CovTenor_EqualityOperator()
{
    dt::tenor t1("3M"), t2("3M"), t3("4M"), t4("3D");
    EXPECT_TRUE(t1 == t2);
    EXPECT_FALSE(t1 == t3);
    EXPECT_FALSE(t1 == t4);
}

static void grouped_case_CovTenor_StdHashTenor()
{
    dt::tenor            t1("3M"), t2("3M"), t3("6M");
    std::hash<dt::tenor> h;
    EXPECT_EQ(h(t1), h(t2));
    (void)h(t3);
}

static void grouped_case_CovTenor_StdHashPairDatetimeTenor()
{
    dt::date                                  d(2024, 1, 15);
    dt::tenor                                     t("3M");
    auto                                          p = std::make_pair(d, t);
    std::hash<std::pair<dt::date, dt::tenor>> h;
    auto                                          hv = h(p);
    (void)hv;
}

// ─── business_day_convention gaps ────────────────────────────────────────────

static void grouped_case_CovBDC_RollDay_Basic()
{
    dt::business_day_convention_roll_day roll15(15, false);
    dt::date                         base_july(2023, 7, 10);
    dt::date                         result = roll15.adjust(base_july);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 15);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
    EXPECT_EQ(static_cast<int>((result.ymd()).year()), 2023);
}

static void grouped_case_CovBDC_RollDay_EndOfShortMonth()
{
    dt::business_day_convention_roll_day roll31(31, false);
    dt::date                         feb(2023, 2, 10);
    dt::date                         result = roll31.adjust(feb);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 28);
}

static void grouped_case_CovBDC_RollDay_IgnoreLeapYear()
{
    dt::business_day_convention_roll_day roll29(29, true);
    dt::date                         feb_leap(2024, 2, 10);
    dt::date                         result = roll29.adjust(feb_leap);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 28);
}

static void grouped_case_CovBDC_RollNthWeekday_ThirdFriday()
{
    dt::business_day_convention_roll_nth_weekday nth3fri(3, std::chrono::Friday);
    dt::date                                 base(2023, 7, 1);
    dt::date                                 result = nth3fri.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
    EXPECT_EQ(static_cast<int>((result.ymd()).year()), 2023);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 21);
}

static void grouped_case_CovBDC_RollNthWeekday_FirstMonday()
{
    dt::business_day_convention_roll_nth_weekday nth1mon(1, std::chrono::Monday);
    dt::date                                 base(2023, 2, 15);
    dt::date                                 result = nth1mon.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 6);
}

static void grouped_case_CovBDC_RollLastWeekday_LastFridayJuly2023()
{
    dt::business_day_convention_roll_weekday last_fri(dt::business_day_convention_roll_weekday::mode::LAST, std::chrono::Friday);
    dt::date                                   base(2023, 7, 10);
    dt::date                                   result = last_fri.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 28);
}

static void grouped_case_CovBDC_RollLastWeekday_LastMondayFeb2023()
{
    dt::business_day_convention_roll_weekday last_mon(dt::business_day_convention_roll_weekday::mode::LAST, std::chrono::Monday);
    dt::date                                   base(2023, 2, 10);
    dt::date                                   result = last_mon.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 2);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 27);
}

static void grouped_case_CovBDC_RollSameWeekday_WednesdayToMonday()
{
    dt::business_day_convention_roll_weekday same_mon(dt::business_day_convention_roll_weekday::mode::SAME, std::chrono::Monday);
    dt::date                                   wed(2023, 7, 19);
    dt::date                                   result = same_mon.adjust(wed);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 17);
}

static void grouped_case_CovBDC_RollSameWeekday_SameDay()
{
    dt::business_day_convention_roll_weekday same_wed(dt::business_day_convention_roll_weekday::mode::SAME, std::chrono::Wednesday);
    dt::date                                   wed(2023, 7, 19);
    dt::date                                   result = same_wed.adjust(wed);
    EXPECT_EQ(result, wed);
}

static void grouped_case_CovBDC_RollAfterWeekday_MondayOnOrAfter15th()
{
    dt::business_day_convention_roll_weekday after(dt::business_day_convention_roll_weekday::mode::AFTER, 15, std::chrono::Monday);
    dt::date                                    base(2023, 7, 1);
    dt::date                                    result = after.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_GE(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 15);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
}

static void grouped_case_CovBDC_RollBeforeWeekday_FridayOnOrBefore15th()
{
    dt::business_day_convention_roll_weekday before(dt::business_day_convention_roll_weekday::mode::BEFORE, 15, std::chrono::Friday);
    dt::date                                     base(2023, 7, 1);
    dt::date                                     result = before.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_LE(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 15);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
}

static void grouped_case_CovBDC_Sequence_RollDayThenNthWeekday()
{
    std::vector<dt::ptr_const<dt::business_day_convention>> adjs;
    adjs.push_back(dt::util::make_ptr_const<dt::business_day_convention_roll_day>(1, false));
    adjs.push_back(dt::util::make_ptr_const<dt::business_day_convention_roll_nth_weekday>(
        2, std::chrono::Wednesday));

    dt::business_day_convention_sequence seq(std::move(adjs));
    dt::date                         base(2023, 7, 15);
    dt::date                         result = seq.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Wednesday);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).month())), 7);
    EXPECT_EQ(static_cast<int>(static_cast<unsigned>((result.ymd()).day())), 12);
}

// Related cases share scenario-level test results; each helper keeps fatal failures local.
TEST(Coverage, DateAndHelperOperations)
{
    {
        SCOPED_TRACE("ToSysDaysAndImplicitConversion");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetime_ToSysDaysAndImplicitConversion());
    }
    {
        SCOPED_TRACE("PostIncrementDecrement");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetime_PostIncrementDecrement());
    }
    {
        SCOPED_TRACE("StreamOutput");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetime_StreamOutput());
    }
    {
        SCOPED_TRACE("DayOfMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetimeHelper_DayOfMonth());
    }
    {
        SCOPED_TRACE("NextBusinessDaysAllWeekdays");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetimeHelper_NextBusinessDaysAllWeekdays());
    }
}

TEST(Coverage, Hashing)
{
    {
        SCOPED_TRACE("StdHashDatetime");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetime_StdHashDatetime());
    }
    {
        SCOPED_TRACE("HashCombineAndHashPair");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovDatetime_HashCombineAndHashPair());
    }
    {
        SCOPED_TRACE("StdHashTenor");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovTenor_StdHashTenor());
    }
    {
        SCOPED_TRACE("StdHashPairDatetimeTenor");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovTenor_StdHashPairDatetimeTenor());
    }
}

TEST(Coverage, CalendarRules)
{
    {
        SCOPED_TRACE("IsWeekendNone");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovCalendar_IsWeekendNone());
    }
    {
        SCOPED_TRACE("IsWeekendThursdayFridaySunday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovCalendar_IsWeekendThursdayFridaySunday());
    }
    {
        SCOPED_TRACE("InvalidWeekendTypeThrowsOnConstruction");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovCalendar_InvalidWeekendTypeThrowsOnConstruction());
    }
}

TEST(Coverage, TenorEquality)
{
    {
        SCOPED_TRACE("EqualityOperator");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovTenor_EqualityOperator());
    }
}

TEST(Coverage, BusinessDayRolls)
{
    {
        SCOPED_TRACE("RollDay_Basic");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollDay_Basic());
    }
    {
        SCOPED_TRACE("RollDay_EndOfShortMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollDay_EndOfShortMonth());
    }
    {
        SCOPED_TRACE("RollDay_IgnoreLeapYear");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollDay_IgnoreLeapYear());
    }
    {
        SCOPED_TRACE("RollNthWeekday_ThirdFriday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollNthWeekday_ThirdFriday());
    }
    {
        SCOPED_TRACE("RollNthWeekday_FirstMonday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollNthWeekday_FirstMonday());
    }
    {
        SCOPED_TRACE("RollLastWeekday_LastFridayJuly2023");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollLastWeekday_LastFridayJuly2023());
    }
    {
        SCOPED_TRACE("RollLastWeekday_LastMondayFeb2023");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollLastWeekday_LastMondayFeb2023());
    }
    {
        SCOPED_TRACE("RollSameWeekday_WednesdayToMonday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollSameWeekday_WednesdayToMonday());
    }
    {
        SCOPED_TRACE("RollSameWeekday_SameDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollSameWeekday_SameDay());
    }
    {
        SCOPED_TRACE("RollAfterWeekday_MondayOnOrAfter15th");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollAfterWeekday_MondayOnOrAfter15th());
    }
    {
        SCOPED_TRACE("RollBeforeWeekday_FridayOnOrBefore15th");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_RollBeforeWeekday_FridayOnOrBefore15th());
    }
    {
        SCOPED_TRACE("Sequence_RollDayThenNthWeekday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_CovBDC_Sequence_RollDayThenNthWeekday());
    }
}
