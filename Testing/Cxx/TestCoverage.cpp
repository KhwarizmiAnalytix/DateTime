/*
 * Coverage gap tests: exercises paths not reached by other test suites.
 */

#include <cmath>
#include <functional>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <vector>

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "datetime.h"
#include "datetimeTest.h"
#include "datetime_helper.h"
#include "tenor.h"

namespace dt = ::datetime;

// ─── datetime.h gaps ────────────────────────────────────────────────────────

TEST(CovDatetime, EmptyAlias)
{
    dt::datetime d;
    EXPECT_TRUE(d.empty());
    dt::datetime valid(42000);
    EXPECT_FALSE(valid.empty());
}

TEST(CovDatetime, ToSysDaysAndImplicitConversion)
{
    dt::datetime          d(2024, 1, 15);
    auto                  sys      = d.to_sys_days();
    std::chrono::sys_days implicit = d;
    EXPECT_EQ(sys, implicit);
}

TEST(CovDatetime, PostIncrementDecrement)
{
    dt::datetime d(42000);
    dt::datetime before_inc = d++;
    EXPECT_EQ(before_inc.serial(), 42000);
    EXPECT_EQ(d.serial(), 42001);

    dt::datetime before_dec = d--;
    EXPECT_EQ(before_dec.serial(), 42001);
    EXPECT_EQ(d.serial(), 42000);
}

TEST(CovDatetime, FromSerialFloatInvalidCases)
{
    // NaN → invalid
    dt::datetime d_nan(std::numeric_limits<float>::quiet_NaN());
    EXPECT_TRUE(d_nan.invalid());

    // zero float → invalid
    dt::datetime d_zero(0.0f);
    EXPECT_TRUE(d_zero.invalid());

    // negative fraction: floor(-0.5) = -1, floor(-1.0) = -1; both give same serial
    dt::datetime d_neg_frac(-0.5f);
    dt::datetime d_neg_whole(-1.0f);
    EXPECT_FALSE(d_neg_frac.invalid());
    EXPECT_EQ(d_neg_frac.serial(), d_neg_whole.serial());
}

TEST(CovDatetime, FromSerialIntZero)
{
    dt::datetime d(static_cast<int>(0));
    EXPECT_TRUE(d.invalid());
}

TEST(CovDatetime, StreamOutput)
{
    dt::datetime       d(2024, 1, 15);
    std::ostringstream oss;
    oss << d;
    EXPECT_EQ(oss.str(), "2024-01-15");
}

TEST(CovDatetime, StdHashDatetime)
{
    dt::datetime d1(2024, 1, 15);
    dt::datetime d2(2024, 1, 15);
    dt::datetime d3(2024, 1, 16);

    std::hash<dt::datetime> h;
    EXPECT_EQ(h(d1), h(d2));
    EXPECT_NE(h(d1), h(d3));
}

TEST(CovDatetime, HashCombineAndHashPair)
{
    dt::datetime d1(2024, 1, 15);
    dt::datetime d2(2024, 6, 30);
    auto         p  = std::make_pair(d1, d2);
    auto         p2 = std::make_pair(d2, d1);

    std::hash<std::pair<dt::datetime, dt::datetime>> h;
    auto                                             h1 = h(p);
    auto                                             h2 = h(p2);
    (void)h1;
    (void)h2;

    std::unordered_map<std::pair<dt::datetime, dt::datetime>, int, dt::datetime::pair_hash> m;
    m[p]  = 1;
    m[p2] = 2;
    EXPECT_EQ(m[p], 1);
    EXPECT_EQ(m[p2], 2);
}

// ─── datetime_helper.h gaps ─────────────────────────────────────────────────

TEST(CovDatetimeHelper, NextBusinessDaysAllWeekdays)
{
    for (unsigned i = 1; i <= 7; ++i)
    {
        std::chrono::weekday wd{i % 7};
        auto                 arr = dt::datetime_helper::next_business_days(wd);
        EXPECT_EQ(arr.size(), 5u);
    }
}

TEST(CovDatetimeHelper, IsWeekendNone)
{
    dt::datetime monday(2024, 1, 15);
    EXPECT_FALSE(dt::datetime_helper::is_weekend(monday, dt::weekend_type_enum::NONE));
    dt::datetime saturday(2024, 1, 20);
    EXPECT_FALSE(dt::datetime_helper::is_weekend(saturday, dt::weekend_type_enum::NONE));
}

TEST(CovDatetimeHelper, IsWeekendThursdayFridaySunday)
{
    dt::datetime thursday(2024, 1, 11);
    dt::datetime friday(2024, 1, 12);
    dt::datetime sunday(2024, 1, 14);
    dt::datetime monday(2024, 1, 15);

    EXPECT_TRUE(
        dt::datetime_helper::is_weekend(thursday, dt::weekend_type_enum::THURSDAY_FRIDAY_SUNDAY));
    EXPECT_TRUE(
        dt::datetime_helper::is_weekend(friday, dt::weekend_type_enum::THURSDAY_FRIDAY_SUNDAY));
    EXPECT_TRUE(
        dt::datetime_helper::is_weekend(sunday, dt::weekend_type_enum::THURSDAY_FRIDAY_SUNDAY));
    EXPECT_FALSE(
        dt::datetime_helper::is_weekend(monday, dt::weekend_type_enum::THURSDAY_FRIDAY_SUNDAY));
}

TEST(CovDatetimeHelper, IsWeekendDefaultThrows)
{
    dt::datetime d(2024, 1, 15);
    EXPECT_THROW(dt::datetime_helper::is_weekend(d, static_cast<dt::weekend_type_enum>(999)),
        std::exception);
}

TEST(CovDatetimeHelper, IsSameDay)
{
    dt::datetime d(2024, 1, 15);
    EXPECT_TRUE(dt::datetime_helper::is_same_day(d.serial(), 15));
    EXPECT_FALSE(dt::datetime_helper::is_same_day(d.serial(), 14));
    EXPECT_FALSE(dt::datetime_helper::is_same_day(d.serial(), 16));
}

// ─── tenor.h gaps ────────────────────────────────────────────────────────────

TEST(CovTenor, EqualityOperator)
{
    dt::tenor t1("3M"), t2("3M"), t3("4M"), t4("3D");
    EXPECT_TRUE(t1 == t2);
    EXPECT_FALSE(t1 == t3);
    EXPECT_FALSE(t1 == t4);
}

TEST(CovTenor, StdHashTenor)
{
    dt::tenor            t1("3M"), t2("3M"), t3("6M");
    std::hash<dt::tenor> h;
    EXPECT_EQ(h(t1), h(t2));
    (void)h(t3);
}

TEST(CovTenor, StdHashPairDatetimeTenor)
{
    dt::datetime                                  d(2024, 1, 15);
    dt::tenor                                     t("3M");
    auto                                          p = std::make_pair(d, t);
    std::hash<std::pair<dt::datetime, dt::tenor>> h;
    auto                                          hv = h(p);
    (void)hv;
}

// ─── business_day_convention gaps ────────────────────────────────────────────

TEST(CovBDC, RollDay_Basic)
{
    dt::business_day_convention_roll_day roll15(15, false);
    dt::datetime                         base_july(2023, 7, 10);
    dt::datetime                         result = roll15.adjust(base_july);
    EXPECT_EQ(dt::day_of(result.ymd()), 15);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
    EXPECT_EQ(dt::year_of(result.ymd()), 2023);
}

TEST(CovBDC, RollDay_EndOfShortMonth)
{
    dt::business_day_convention_roll_day roll31(31, false);
    dt::datetime                         feb(2023, 2, 10);
    dt::datetime                         result = roll31.adjust(feb);
    EXPECT_EQ(dt::month_of(result.ymd()), 2);
    EXPECT_EQ(dt::day_of(result.ymd()), 28);
}

TEST(CovBDC, RollDay_IgnoreLeapYear)
{
    dt::business_day_convention_roll_day roll29(29, true);
    dt::datetime                         feb_leap(2024, 2, 10);
    dt::datetime                         result = roll29.adjust(feb_leap);
    EXPECT_EQ(dt::month_of(result.ymd()), 2);
    EXPECT_EQ(dt::day_of(result.ymd()), 28);
}

TEST(CovBDC, RollNthWeekday_ThirdFriday)
{
    dt::business_day_convention_roll_nth_weekday nth3fri(3, std::chrono::Friday);
    dt::datetime                                 base(2023, 7, 1);
    dt::datetime                                 result = nth3fri.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
    EXPECT_EQ(dt::year_of(result.ymd()), 2023);
    EXPECT_EQ(dt::day_of(result.ymd()), 21);
}

TEST(CovBDC, RollNthWeekday_FirstMonday)
{
    dt::business_day_convention_roll_nth_weekday nth1mon(1, std::chrono::Monday);
    dt::datetime                                 base(2023, 2, 15);
    dt::datetime                                 result = nth1mon.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(dt::month_of(result.ymd()), 2);
    EXPECT_EQ(dt::day_of(result.ymd()), 6);
}

TEST(CovBDC, RollLastWeekday_LastFridayJuly2023)
{
    dt::business_day_convention_roll_weekday last_fri(dt::business_day_convention_roll_weekday::mode::last, std::chrono::Friday);
    dt::datetime                                   base(2023, 7, 10);
    dt::datetime                                   result = last_fri.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
    EXPECT_EQ(dt::day_of(result.ymd()), 28);
}

TEST(CovBDC, RollLastWeekday_LastMondayFeb2023)
{
    dt::business_day_convention_roll_weekday last_mon(dt::business_day_convention_roll_weekday::mode::last, std::chrono::Monday);
    dt::datetime                                   base(2023, 2, 10);
    dt::datetime                                   result = last_mon.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(dt::month_of(result.ymd()), 2);
    EXPECT_EQ(dt::day_of(result.ymd()), 27);
}

TEST(CovBDC, RollSameWeekday_WednesdayToMonday)
{
    dt::business_day_convention_roll_weekday same_mon(dt::business_day_convention_roll_weekday::mode::same, std::chrono::Monday);
    dt::datetime                                   wed(2023, 7, 19);
    dt::datetime                                   result = same_mon.adjust(wed);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_EQ(dt::day_of(result.ymd()), 17);
}

TEST(CovBDC, RollSameWeekday_SameDay)
{
    dt::business_day_convention_roll_weekday same_wed(dt::business_day_convention_roll_weekday::mode::same, std::chrono::Wednesday);
    dt::datetime                                   wed(2023, 7, 19);
    dt::datetime                                   result = same_wed.adjust(wed);
    EXPECT_EQ(result, wed);
}

TEST(CovBDC, RollAfterWeekday_MondayOnOrAfter15th)
{
    dt::business_day_convention_roll_weekday after(dt::business_day_convention_roll_weekday::mode::after, 15, std::chrono::Monday);
    dt::datetime                                    base(2023, 7, 1);
    dt::datetime                                    result = after.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Monday);
    EXPECT_GE(dt::day_of(result.ymd()), 15);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
}

TEST(CovBDC, RollBeforeWeekday_FridayOnOrBefore15th)
{
    dt::business_day_convention_roll_weekday before(dt::business_day_convention_roll_weekday::mode::before, 15, std::chrono::Friday);
    dt::datetime                                     base(2023, 7, 1);
    dt::datetime                                     result = before.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Friday);
    EXPECT_LE(dt::day_of(result.ymd()), 15);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
}

TEST(CovBDC, Sequence_RollDayThenNthWeekday)
{
    std::vector<dt::ptr_const<dt::business_day_convention>> adjs;
    adjs.push_back(dt::util::make_ptr_const<dt::business_day_convention_roll_day>(1, false));
    adjs.push_back(dt::util::make_ptr_const<dt::business_day_convention_roll_nth_weekday>(
        2, std::chrono::Wednesday));

    dt::business_day_convention_sequence seq(std::move(adjs));
    dt::datetime                         base(2023, 7, 15);
    dt::datetime                         result = seq.adjust(base);
    EXPECT_EQ(result.weekday(), std::chrono::Wednesday);
    EXPECT_EQ(dt::month_of(result.ymd()), 7);
    EXPECT_EQ(dt::day_of(result.ymd()), 12);
}
