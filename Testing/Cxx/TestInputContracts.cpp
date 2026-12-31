// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Contracts that must hold in every build type and under every global locale:
// value snapshots, exception types, invalid dates, parsing, and reset grids.

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "common/datetime_macros.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/schedule.h"
#include "schedule_terms.h"
#include "tenor/market_tenor.h"
#include "tenor/tenor.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <exception>
#include <iterator>
#include <limits>
#include <locale>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
namespace dt    = datetime;
using roll_mode = dt::business_day_convention_roll_weekday::mode_enum;

dt::ptr_const<dt::calendar> weekends(const std::vector<dt::date>& holidays = {})
{
    return dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, holidays);
}

dt::ptr_const<dt::calendar> combined(
    dt::ptr_const<dt::calendar> first, dt::ptr_const<dt::calendar> second)
{
    return dt::util::make_ptr_const<dt::calendar_sequence>(
        std::vector<dt::ptr_const<dt::calendar>>{std::move(first), std::move(second)});
}

//-----------------------------------------------------------------------------
// Duration rolling and explicit IMM offsets
//-----------------------------------------------------------------------------
TEST(InputContracts, RollPropagatesMissingDatesAfterValidatingTheTenor)
{
    dt::calendar_registry::register_calendar("ROLLWK", weekends());
    for (const auto* rule : {"IMMCDS",
             "TBILL,ROLLWK",
             "NEAREST_PRECEDING,ROLLWK",
             "FRN,ROLLWK",
             "(3,FRI)",
             "EOM",
             "EOM,ROLLWK",
             "FRN,ROLLWK&NONE"})
    {
        SCOPED_TRACE(rule);
        const auto bdc = dt::business_day_convention::from_string(rule);
        EXPECT_TRUE(bdc->adjust(dt::date{}).invalid());
        for (const auto* step : {"0D", "1D", "-2B", "1W", "1M", "-1Y"})
        {
            EXPECT_TRUE(bdc->roll(dt::date{}, dt::market_tenor(step)).invalid());
        }
        EXPECT_THROW((void)bdc->roll(dt::date{}, dt::tenor{}), std::invalid_argument);
        EXPECT_THROW((void)bdc->roll(dt::date{}, dt::market_tenor("0IM")), std::invalid_argument);
    }
    dt::calendar_registry::unregister_calendar("ROLLWK");
}

TEST(InputContracts, RollCdsUsesTheCalendarDayAndPreservesTheClock)
{
    const auto cds = dt::business_day_convention::from_string("IMMCDS");
    for (int month : {3, 6, 9, 12})
    {
        for (int hour : {0, 12, 23})
        {
            const dt::date d(2027, month, 20, hour, hour == 23 ? 59 : 0, hour == 23 ? 59 : 0);
            EXPECT_EQ(cds->adjust(d), d);
            EXPECT_EQ(cds->roll(d, dt::market_tenor("0IM")), d);
            EXPECT_EQ(cds->roll(d - 1, dt::tenor("0D")), d);
            EXPECT_EQ(cds->adjust(d + 1), d + dt::tenor("3M"));
        }
    }
    EXPECT_EQ(cds->roll(dt::date(2027, 1, 15, 12, 0, 0), dt::market_tenor("1IM")),
        dt::date(2027, 3, 20, 12, 0, 0));
}

// Every build rejects a day count that could overflow: D and W tenors, an
// always-open shift and a business-day shift long enough to jump whole weeks.
TEST(InputContracts, RollRejectsOutOfRangeDayCounts)
{
    const dt::date low(-32767, 1, 1);
    const dt::date high(32767, 12, 31);
    const auto     none = dt::business_day_convention::from_string("NONE");
    EXPECT_THROW((void)none->roll(low, dt::tenor("-1D")), std::invalid_argument);
    EXPECT_THROW((void)none->roll(high, dt::tenor("1D")), std::invalid_argument);
    EXPECT_THROW((void)none->roll(high, dt::tenor("1W")), std::invalid_argument);
    const auto open = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::NONE);
    EXPECT_THROW((void)open->add_business_days(high, 1), std::invalid_argument);
    EXPECT_THROW((void)open->add_business_days(low, -1), std::invalid_argument);
    const dt::business_day_convention_from_convention following(
        dt::business_day_convention_enum::FOLLOWING, weekends({low, high}));
    EXPECT_THROW((void)following.roll(high - 30, dt::tenor("250B")), std::invalid_argument);
    EXPECT_THROW((void)following.roll(low + 30, dt::tenor("-250B")), std::invalid_argument);
    EXPECT_EQ(following.roll(high - 1, dt::tenor("1D")), high);
}

#ifndef NDEBUG
// Debug builds also check each adjusted result and each short business-day
// shift; release builds skip these checks for speed.
TEST(InputContracts, RollRejectsOutOfRangeAdjustmentsInDebugBuilds)
{
    const dt::date low(-32767, 1, 1);
    const dt::date high(32767, 12, 31);
    const auto     cds = dt::business_day_convention::from_string("IMMCDS");
    EXPECT_THROW((void)cds->roll(high, dt::market_tenor("0IM")), std::invalid_argument);
    EXPECT_THROW((void)cds->adjust(high), std::invalid_argument);
    const dt::business_day_convention_from_convention following(
        dt::business_day_convention_enum::FOLLOWING, weekends({low, high}));
    EXPECT_THROW((void)following.roll(high, dt::tenor("0B")), std::invalid_argument);
    EXPECT_THROW((void)following.roll(high - 1, dt::tenor("1B")), std::invalid_argument);
    EXPECT_THROW((void)following.roll(low + 1, dt::tenor("-1B")), std::invalid_argument);
}
#endif

TEST(InputContracts, RollRejectsImpossibleBusinessDayCountsBeforeIteration)
{
    const auto closed = weekends();
    for (const auto& cal : {closed,
             combined(closed, weekends()),
             combined(
                 closed, dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::NONE))})
    {
        for (int n :
            {std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), 10000000, -10000000})
        {
            EXPECT_THROW(
                (void)cal->add_business_days(dt::date(2026, 5, 29), n), std::invalid_argument);
        }
    }
}

TEST(InputContracts, RollSequencesApplyOnePeriodAndRequireAnUnambiguousShiftCalendar)
{
    using bdc = dt::business_day_convention;
    dt::calendar_registry::register_calendar("ROLLWK", weekends());
    dt::calendar_registry::register_calendar("ROLLOTHER", weekends({dt::date(2026, 6, 30)}));
    const dt::date start(2026, 5, 29);
    const auto     first  = bdc::from_string("FRN,ROLLWK&NONE");
    const auto     nested = dt::business_day_convention_sequence::compose(
        first, bdc::from_string("FOLLOWING,ROLLOTHER"));
    EXPECT_EQ(first->roll(start, dt::market_tenor("1M")), dt::date(2026, 6, 30));
    EXPECT_EQ(first->roll(dt::date(2026, 6, 30), dt::tenor("-1M")), start);
    EXPECT_EQ(nested->roll(start, dt::tenor("1M")), dt::date(2026, 7, 1));
    EXPECT_THROW((void)nested->roll(start, dt::tenor("1B")), std::invalid_argument);
    for (const auto* rule :
        {"FRN,ROLLWK&NONE", "EOM&PRECEDING,ROLLWK", "FOLLOWING,ROLLWK&EOM,ROLLWK"})
    {
        const auto seq = bdc::from_string(rule);
        EXPECT_EQ(seq->roll(start, dt::tenor("1B")), dt::date(2026, 6, 1));
        EXPECT_EQ(seq->roll(start, dt::tenor("1D")), start + 1);
        EXPECT_EQ(seq->roll(start + 1, dt::tenor("0B")), seq->adjust(start + 1));
    }
    EXPECT_THROW(
        (void)bdc::from_string("NONE&EOM")->roll(start, dt::tenor("1B")), std::invalid_argument);
    EXPECT_THROW((void)bdc::from_string("IMM&NONE")->roll(start, dt::market_tenor("1IM")),
        std::invalid_argument);
    dt::calendar_registry::unregister_calendar("ROLLWK");
    dt::calendar_registry::unregister_calendar("ROLLOTHER");
}

//-----------------------------------------------------------------------------
// Exception types
//-----------------------------------------------------------------------------
TEST(InputContracts, ValueChecksThrowInvalidArgumentWithTheFormattedMessageOnly)
{
    try
    {
        DATETIME_CHECK_VALUE(1 > 2, "bad value {}", 42);
        FAIL() << "expected a throw";
    }
    catch (const std::invalid_argument& error)
    {
        // With Logging, what() goes on with the source location and backtrace.
        EXPECT_TRUE(std::string_view(error.what()).starts_with("bad value 42"));
    }
    EXPECT_NO_THROW(DATETIME_CHECK_VALUE(2 > 1, "unused"));
    EXPECT_THROW(DATETIME_CHECK(1 > 2, "bad value {}", 42), std::runtime_error);
}

TEST(InputContracts, ConventionConstructorsThrowTheDocumentedType)
{
    const auto monday  = std::chrono::Monday;
    const auto invalid = dt::invalid_weekday;
    EXPECT_THROW(dt::business_day_convention_roll_day(0, false), std::invalid_argument);
    EXPECT_THROW(dt::business_day_convention_roll_day(32, false), std::invalid_argument);
    EXPECT_THROW(dt::business_day_convention_roll_nth_weekday(0, monday), std::invalid_argument);
    EXPECT_THROW(dt::business_day_convention_roll_nth_weekday(1, invalid), std::invalid_argument);
    EXPECT_THROW(
        dt::business_day_convention_roll_weekday(roll_mode::BEFORE, monday), std::invalid_argument);
    EXPECT_THROW(dt::business_day_convention_roll_weekday(roll_mode::SAME, 1, monday),
        std::invalid_argument);
    EXPECT_THROW(dt::business_day_convention_roll_weekday(roll_mode::AFTER, 32, monday),
        std::invalid_argument);
    EXPECT_THROW(dt::business_day_convention_sequence(
                     std::vector<dt::ptr_const<dt::business_day_convention>>{}),
        std::invalid_argument);
    EXPECT_THROW((void)dt::business_day_convention::from_string("(32)"), std::invalid_argument);

    // Documented as invalid_argument: a missing calendar, and a month without a fifth Monday.
    EXPECT_THROW(dt::business_day_convention_from_convention(
                     dt::business_day_convention_enum::FOLLOWING, nullptr),
        std::invalid_argument);
    EXPECT_THROW(
        (void)dt::business_day_convention_roll_nth_weekday(5, monday).adjust(dt::date(2023, 2, 1)),
        std::invalid_argument);
}

TEST(InputContracts, DayCountContextThrowsInvalidArgument)
{
    const dt::day_count_fraction icma(dt::day_count_fraction_enum::ACT_ACT_ICMA);
    const dt::date               start(2024, 1, 1);
    const dt::date               end(2024, 7, 1);
    EXPECT_THROW((void)icma.fraction(start, end), std::invalid_argument);
    EXPECT_THROW((void)icma.fraction(start, end, dt::day_count_context{}), std::invalid_argument);
}

//-----------------------------------------------------------------------------
// Invalid dates: calendars must return, never loop
//-----------------------------------------------------------------------------
TEST(InputContracts, CalendarsPropagateInvalidDatesAndRejectInvalidCounts)
{
    const auto     single = weekends({dt::date(2024, 12, 25)});
    const dt::date none;
    const dt::date day(2024, 1, 2);
    for (const auto& cal : {single, combined(single, weekends()), combined(single, single)})
    {
        for (const int n : {0, 1, -1, 5, 6, -6, 10, -10, 252, -252})
        {
            EXPECT_TRUE(cal->add_business_days(none, n).invalid()) << n;
        }
        EXPECT_TRUE(cal->next_business_day(none).invalid());
        EXPECT_TRUE(cal->previous_business_day(none).invalid());
        EXPECT_THROW((void)cal->number_of_business_days(none, day), std::invalid_argument);
        EXPECT_THROW((void)cal->number_of_business_days(day, none), std::invalid_argument);
        EXPECT_THROW((void)cal->number_of_business_days(none, none), std::invalid_argument);
    }
    const dt::business_day_convention_offset shift(dt::tenor("10B"), single);
    EXPECT_TRUE(shift.adjust(none).invalid());
}

// ACT/ACT YEAR used to loop forever on an invalid start; the others returned a number.
TEST(InputContracts, DayCountsRejectInvalidDates)
{
    const auto     weekdays = weekends();
    const dt::date none;
    const dt::date day(2026, 1, 15);
    ASSERT_TRUE(none.invalid());
    for (int type = 0; type <= static_cast<int>(dt::day_count_fraction_enum::ACT_ACT_YEAR); ++type)
    {
        SCOPED_TRACE(type);
        const dt::day_count_fraction convention(
            static_cast<dt::day_count_fraction_enum>(type), weekdays);
        EXPECT_THROW((void)convention.fraction(none, day), std::invalid_argument);
        EXPECT_THROW((void)convention.fraction(day, none), std::invalid_argument);
        EXPECT_THROW((void)convention.fraction(none, none), std::invalid_argument);
        EXPECT_THROW((void)convention.fraction(none, day, {}), std::invalid_argument);
        EXPECT_THROW((void)convention.fraction(day, none, {}), std::invalid_argument);
        EXPECT_THROW((void)convention.fraction(none, none, {}), std::invalid_argument);

        dt::day_count_context context;
        context.maturity_date_ = none;
        EXPECT_THROW((void)convention.fraction(day, day + 30, context), std::invalid_argument);
        context.maturity_date_.reset();
        context.coupon_end_date_ = none;
        EXPECT_THROW((void)convention.fraction(day, day + 30, context), std::invalid_argument);
    }
}

//-----------------------------------------------------------------------------
// Holiday lookup
//-----------------------------------------------------------------------------
TEST(InputContracts, HolidayLookupMatchesASetForUnsortedDuplicatedHolidays)
{
    std::vector<dt::date> holidays;
    holidays.reserve(350);
    for (int i = 0; i < 300; ++i)
    {
        holidays.push_back(dt::date(2020, 1, 1) + (i * 7919) % 2000);
    }
    const std::vector<dt::date> duplicates(holidays.begin(), holidays.begin() + 50);
    holidays.insert(holidays.end(), duplicates.begin(), duplicates.end());
    const std::set<dt::date>  expected(holidays.begin(), holidays.end());
    const dt::calendar_single none(dt::weekend_enum::NONE, holidays);
    const dt::calendar_single cal(dt::weekend_enum::SATURDAY_SUNDAY, holidays);
    for (dt::date d(2019, 12, 1); d < dt::date(2025, 9, 1); ++d)
    {
        const bool holiday = expected.contains(d);
        const bool weekend =
            d.weekday() == std::chrono::Saturday || d.weekday() == std::chrono::Sunday;
        ASSERT_EQ(none.is_business_day(d), !holiday) << d;
        ASSERT_EQ(cal.is_business_day(d), !holiday && !weekend) << d;
    }
}

//-----------------------------------------------------------------------------
// Locale independence
//-----------------------------------------------------------------------------
class grouping final : public std::numpunct<char>
{
protected:
    char        do_thousands_sep() const override { return '.'; }
    std::string do_grouping() const override { return "\1"; }
};

// A locale whose month names and numbers are never recognised.
class unreadable_dates final : public std::time_get<char>
{
protected:
    iter_type do_get(iter_type begin,
        iter_type              end,
        std::ios_base&,
        std::ios_base::iostate& err,
        std::tm*,
        char,
        char) const override
    {
        (void)end;
        err |= std::ios_base::failbit;
        return begin;
    }
};

class global_locale_guard
{
public:
    explicit global_locale_guard(const std::locale& value) : previous_(std::locale::global(value))
    {
    }
    ~global_locale_guard() { std::locale::global(previous_); }
    global_locale_guard(const global_locale_guard&)            = delete;
    global_locale_guard& operator=(const global_locale_guard&) = delete;

private:
    std::locale previous_;
};

TEST(InputContracts, StringsDoNotDependOnTheGlobalLocale)
{
    const std::locale hostile(
        std::locale(std::locale::classic(), new grouping), new unreadable_dates);
    const global_locale_guard guard(hostile);
    {
        // The locale really is in effect for a default stream.
        std::ostringstream control;
        control << 2024;
        ASSERT_EQ(control.str(), "2.0.2.4");
    }
    const dt::date expected(2024, 3, 9);
    EXPECT_EQ(expected.to_string(), "2024-03-09");
    EXPECT_EQ(dt::format_date(expected, "%d %B %Y"), "09 March 2024");
    std::ostringstream streamed;
    streamed << expected;
    EXPECT_EQ(streamed.str(), "2024-03-09");
    EXPECT_EQ(dt::date::from_string("2024-03-09"), expected);
    EXPECT_EQ(dt::date::from_string("2024-03-09T10:11:12"), dt::date(2024, 3, 9, 10, 11, 12));
    EXPECT_EQ(dt::date::from_string("09Mar2024"), expected);
    EXPECT_EQ(dt::date::from_string("Mar2024"), dt::date(2024, 3, 1));
    EXPECT_EQ(dt::date::from_string("Mar24", expected), dt::date(2024, 3, 1));
    EXPECT_EQ(dt::tenor(1000, dt::tenor_unit_enum::DAY).to_string(), "1000d");
    EXPECT_EQ(dt::business_day_convention::from_string("(last_friday)")->adjust(expected),
        dt::date(2024, 3, 29));
}

//-----------------------------------------------------------------------------
// Same result in Debug and Release
//-----------------------------------------------------------------------------
TEST(InputContracts, TenorParsingIsTheSameInEveryBuildType)
{
    EXPECT_TRUE(dt::tenor("").empty());
    EXPECT_TRUE(dt::tenor("INVALID").empty());
    for (const auto* text : {"3x", "5", "m", "+", "3oopsM", "99999999999d", "2147483648d"})
    {
        EXPECT_THROW((void)dt::tenor::from_string(text), std::invalid_argument) << text;
    }
    using unit = dt::tenor_unit_enum;
    EXPECT_EQ(dt::tenor("0d"), dt::tenor(0, unit::DAY));
    EXPECT_EQ(dt::tenor("2000d"), dt::tenor(2000, unit::DAY));
    EXPECT_EQ(dt::tenor("2000m"), dt::tenor(2000, unit::MONTH));
    EXPECT_EQ(dt::tenor("150y"), dt::tenor(150, unit::YEAR));
    EXPECT_EQ(dt::tenor("2147483647d").n(), std::numeric_limits<int>::max());
    for (const int n : {-1500, -1, 0, 1, 1500})
    {
        for (const auto u : {unit::DAY, unit::BUSINESS_DAY, unit::WEEK, unit::MONTH, unit::YEAR})
        {
            const dt::tenor value(n, u);
            EXPECT_EQ(dt::tenor::from_string(value.to_string()), value);
        }
    }
}

TEST(InputContracts, DatePlusTenorIsTheSameInEveryBuildType)
{
    using unit = dt::tenor_unit_enum;
    const dt::date day(2990, 1, 31);
    EXPECT_EQ(day + dt::tenor("20y"), dt::date(3010, 1, 31));
    EXPECT_EQ(day + dt::tenor("1m"), dt::date(2990, 2, 28));
    EXPECT_EQ(day - dt::tenor("2w"), dt::date(2990, 1, 17));
    EXPECT_EQ(dt::date(1850, 1, 1) + dt::tenor("0d"), dt::date(1850, 1, 1));
    EXPECT_TRUE((dt::date{} + dt::tenor("3m")).invalid());
    EXPECT_TRUE((dt::date{} - dt::tenor("3d")).invalid());

    EXPECT_THROW((void)(day + dt::tenor{}), std::invalid_argument);
    EXPECT_THROW((void)(day + dt::tenor(1, unit::BUSINESS_DAY)), std::invalid_argument);
    constexpr int huge = std::numeric_limits<int>::max();
    for (const auto u : {unit::DAY, unit::WEEK, unit::MONTH, unit::YEAR})
    {
        EXPECT_THROW((void)(day + dt::tenor(huge, u)), std::invalid_argument);
        EXPECT_THROW((void)(day + dt::tenor(-huge, u)), std::invalid_argument);
    }
    const dt::date last(32767, 12, 31);
    const dt::date first(-32767, 1, 1);
    EXPECT_EQ(dt::date(32767, 12, 30) + dt::tenor("1d"), last);
    EXPECT_THROW((void)(last + dt::tenor("1d")), std::invalid_argument);
    EXPECT_THROW((void)(last + dt::tenor("1m")), std::invalid_argument);
    EXPECT_THROW((void)(first - dt::tenor("1d")), std::invalid_argument);
    EXPECT_THROW((void)(first - dt::tenor("1m")), std::invalid_argument);
}

TEST(InputContracts, TenorArithmeticReportsOverflowInsteadOfWrapping)
{
    using unit         = dt::tenor_unit_enum;
    constexpr int huge = std::numeric_limits<int>::max();
    EXPECT_THROW((void)dt::tenor(huge, unit::YEAR).months(), std::invalid_argument);
    EXPECT_THROW((void)dt::tenor(huge, unit::WEEK).days(true), std::invalid_argument);
    EXPECT_THROW((void)dt::tenor(huge, unit::YEAR).days(false), std::invalid_argument);
    EXPECT_THROW((void)dt::tenor(huge, unit::MONTH).days(false), std::invalid_argument);
    EXPECT_THROW((void)dt::tenor(huge, unit::BUSINESS_DAY).days(false), std::invalid_argument);
    EXPECT_EQ(dt::tenor(2, unit::YEAR).months(), 24);
    EXPECT_EQ(dt::tenor(3, unit::WEEK).days(true), 21);

    // -INT_MIN is not an int, so subtracting such a tenor is rejected, not undefined.
    constexpr int lowest = std::numeric_limits<int>::min();
    EXPECT_THROW(
        (void)(dt::date(2024, 1, 1) - dt::tenor(lowest, unit::DAY)), std::invalid_argument);

    // compare() saturates instead of overflowing.
    EXPECT_EQ(dt::tenor(huge, unit::DAY).compare(dt::tenor(-huge, unit::DAY)), huge);
    EXPECT_EQ(dt::tenor(-huge, unit::DAY).compare(dt::tenor(huge, unit::DAY)), lowest);
    EXPECT_EQ(dt::tenor(5, unit::DAY).compare(dt::tenor(3, unit::DAY)), 2);
}

TEST(InputContracts, SignedTenorNumbersAreRejectedWithInvalidArgument)
{
    for (const auto* text : {"+-3M", "+-3m", "-+3M", "++3M", "--3M", "+", "-"})
    {
        EXPECT_THROW((void)dt::tenor::from_string(text), std::invalid_argument) << text;
    }
    EXPECT_EQ(dt::tenor("-3M"), dt::tenor(-3, dt::tenor_unit_enum::MONTH));
    EXPECT_EQ(dt::tenor("+3M"), dt::tenor(3, dt::tenor_unit_enum::MONTH));
}

//-----------------------------------------------------------------------------
// A year, month or day that a constructor cannot hold gives the invalid date in
// every build type, not another day. Arithmetic is not range checked.
//-----------------------------------------------------------------------------
TEST(InputContracts, DateConstructionNeverWrapsIntoAnotherDay)
{
    constexpr int lowest  = std::numeric_limits<int>::min();
    constexpr int highest = std::numeric_limits<int>::max();
    EXPECT_TRUE(dt::date(67562, 1, 1).invalid());
    EXPECT_TRUE(dt::date(32768, 1, 1).invalid());
    EXPECT_TRUE(dt::date(-32768, 12, 31).invalid());
    EXPECT_TRUE(dt::date(32767, 12, 32).invalid());
    EXPECT_TRUE(dt::date(-32767, 1, 0).invalid());
    for (const int extreme : {lowest, highest})
    {
        EXPECT_TRUE(dt::date(extreme, 1, 1).invalid()) << extreme;
        EXPECT_TRUE(dt::date(2026, extreme, 1).invalid()) << extreme;
        EXPECT_TRUE(dt::date(2026, 1, extreme).invalid()) << extreme;
        EXPECT_TRUE(dt::date(extreme, extreme, extreme, extreme, extreme, extreme).invalid());
    }
    EXPECT_TRUE(dt::date(32767, 12, 31, 24, 0, 0).invalid());
    EXPECT_EQ(dt::date(32767, 12, 32, 0, 0, 0), dt::date{});
    EXPECT_EQ(dt::date(32767, 12, 31).to_string(), "32767-12-31");
    EXPECT_FALSE(dt::date(-32767, 1, 1).invalid());
}

TEST(InputContracts, CalendarsRejectInvalidDates)
{
    EXPECT_THROW((void)weekends({dt::date{}}), std::invalid_argument);
    EXPECT_THROW((void)weekends({dt::date(2026, 1, 1), dt::date{}}), std::invalid_argument);
    const auto single = weekends();
    const auto none   = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::NONE);
    EXPECT_THROW((void)single->is_weekend(dt::date{}), std::invalid_argument);
    EXPECT_THROW((void)none->is_weekend(dt::date{}), std::invalid_argument);
    EXPECT_THROW((void)combined(single, none)->is_weekend(dt::date{}), std::invalid_argument);
    const dt::calendar_union either(std::vector<dt::ptr_const<dt::calendar>>{single, none});
    EXPECT_THROW((void)either.is_weekend(dt::date{}), std::invalid_argument);
}

TEST(InputContracts, OnlyBusinessDayFractionsKeepACalendar)
{
    dt::calendar_registry::register_calendar("DCF_DROP", weekends());
    const auto cal = dt::calendar_registry::from_string("DCF_DROP");
    for (int value = 0; value <= static_cast<int>(dt::day_count_fraction_enum::ACT_ACT_YEAR);
        ++value)
    {
        const auto type = static_cast<dt::day_count_fraction_enum>(value);
        if (type == dt::day_count_fraction_enum::BUS_252)
        {
            continue;
        }
        const dt::day_count_fraction with(type, cal);
        const dt::day_count_fraction without(type);
        EXPECT_EQ(with, without) << value;
        EXPECT_EQ(with.hash(), without.hash()) << value;
        EXPECT_EQ(dt::day_count_fraction::from_string(with.to_string()), without) << value;
    }
    dt::calendar_registry::unregister_calendar("DCF_DROP");
}

TEST(InputContracts, ASecondNameDoesNotRenameAnEarlierRegistration)
{
    using registry = dt::calendar_registry;
    const auto cal = weekends();
    registry::register_calendar("ALIAS_FIRST", cal);
    registry::register_calendar("ALIAS_SECOND", cal);
    EXPECT_EQ(registry::from_string("ALIAS_FIRST")->to_string(), "ALIAS_FIRST");

    // Once the first name is gone, the text must still read back.
    registry::unregister_calendar("ALIAS_FIRST");
    registry::register_calendar("ALIAS_SECOND", cal);
    EXPECT_EQ(cal->to_string(), "ALIAS_SECOND");
    registry::unregister_calendar("ALIAS_SECOND");

    for (const auto* padded : {" PAD", "PAD ", "\tPAD", " ", "\t"})
    {
        EXPECT_THROW(registry::register_calendar(padded, weekends()), std::invalid_argument)
            << '\'' << padded << '\'';
    }
}

//-----------------------------------------------------------------------------
// Parser fuzzing: deterministic, so a failure reproduces. A parser may accept or
// reject an input, but a rejection must always be std::invalid_argument.
//-----------------------------------------------------------------------------
namespace
{
// Keep the original corpus by default. A shuffled GoogleTest run also
// exercises a different corpus, reproducible with its reported seed.
std::mt19937 parser_generator(std::mt19937::result_type seed)
{
    const auto run_seed =
        static_cast<std::mt19937::result_type>(::testing::UnitTest::GetInstance()->random_seed());
    return std::mt19937(seed ^ run_seed);
}

std::string random_text(std::mt19937& rng, std::string_view alphabet, std::size_t max_length)
{
    std::uniform_int_distribution<std::size_t> length(0, max_length);
    std::uniform_int_distribution<std::size_t> pick(0, alphabet.size() - 1);
    std::string                                text(length(rng), ' ');
    for (auto& c : text)
    {
        c = alphabet[pick(rng)];
    }
    return text;
}
}  // namespace

TEST(InputContracts, DateParserOnlyEverThrowsInvalidArgument)
{
    auto       rng = parser_generator(20261215);
    const auto ref = dt::date(2026, 1, 1);
    // Digits, separators, month names' letters and the characters the formats use.
    constexpr std::string_view alphabet = "0123456789-: TZ.+JanFebMrpyulgSOctNovD/";
    for (int i = 0; i < 20000; ++i)
    {
        const auto text = random_text(rng, alphabet, 40);
        try
        {
            (void)dt::date::from_string(text, ref);
        }
        catch (const std::invalid_argument&)
        {
            continue;
        }
        catch (const std::exception& error)
        {
            ADD_FAILURE() << "date::from_string(\"" << text << "\") threw " << error.what();
        }
    }

    // Mutate valid inputs: every one-character change either parses or is rejected cleanly.
    for (const std::string seed :
        {"2024-02-29", "2024-02-29T10:30:15Z", "01Jan2024", "Jan2024", "Jan24"})
    {
        for (std::size_t pos = 0; pos < seed.size(); ++pos)
        {
            for (const char c : std::string_view("0189-:TZ aZ/"))
            {
                auto text = seed;
                text[pos] = c;
                try
                {
                    (void)dt::date::from_string(text, ref);
                }
                catch (const std::invalid_argument&)
                {
                    continue;
                }
                catch (const std::exception& error)
                {
                    ADD_FAILURE() << "date::from_string(\"" << text << "\") threw " << error.what();
                }
            }
        }
    }
}

TEST(InputContracts, DateStringRoundTripsAcrossTheSupportedRange)
{
    auto                               rng = parser_generator(7);
    std::uniform_int_distribution<int> year(1, 9999);
    std::uniform_int_distribution<int> month(1, 12);
    std::uniform_int_distribution<int> day(1, 28);
    for (int i = 0; i < 5000; ++i)
    {
        const dt::date value(year(rng), month(rng), day(rng));
        EXPECT_EQ(dt::date::from_string(value.to_string()), value) << value.to_string();
    }
}

TEST(InputContracts, TenorParserOnlyEverThrowsInvalidArgument)
{
    auto                       rng      = parser_generator(20261216);
    constexpr std::string_view alphabet = "0123456789+-dDwWmMyYbBxX ";
    for (int i = 0; i < 20000; ++i)
    {
        const auto text = random_text(rng, alphabet, 14);
        try
        {
            const auto value = dt::tenor::from_string(text);
            if (!value.empty())
            {
                // Anything accepted must survive a print and re-parse.
                EXPECT_EQ(dt::tenor::from_string(value.to_string()), value) << text;
            }
        }
        catch (const std::invalid_argument&)
        {
            continue;
        }
        catch (const std::exception& error)
        {
            ADD_FAILURE() << "tenor::from_string(\"" << text << "\") threw " << error.what();
        }
    }
}

TEST(InputContracts, AnchoredWeekdayMayFallInThePreviousMonthInEveryBuildType)
{
    const dt::date base(2024, 2, 15);
    EXPECT_EQ(dt::business_day_convention::from_string("(MONDAY<=3)")->adjust(base),
        dt::date(2024, 1, 29));
    EXPECT_EQ(dt::business_day_convention::from_string("(MONDAY<=5)")->adjust(base),
        dt::date(2024, 2, 5));
}

//-----------------------------------------------------------------------------
// Daily reset grid
//-----------------------------------------------------------------------------
dt::testing::schedule_terms daily_resets(
    const dt::date& start, const dt::date& end, int step, const dt::ptr_const<dt::calendar>& cal)
{
    dt::reset_convention resets;
    resets.reset_frequency_ = dt::tenor(step, dt::tenor_unit_enum::DAY);
    resets.reset_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::PRECEDING, cal);
    dt::testing::schedule_terms result;
    result.effective_date_   = start;
    result.termination_date_ = end;
    result.resets_           = resets;
    return result;
}

// The rule written directly from is_business_day: stop, adding end, once at
// most `step` business days remain in [current, end).
std::vector<dt::date> reference_observations(
    const dt::date& start, const dt::date& end, int step, const dt::calendar& cal)
{
    dt::date current = start;
    while (!cal.is_business_day(current))
    {
        --current;
    }
    std::vector<dt::date> result;
    while (current < end)
    {
        result.push_back(current);
        dt::date next  = current;
        int      taken = 0;
        while (next < end && taken < step)
        {
            ++next;
            taken += static_cast<int>(cal.is_business_day(next));
        }
        current = std::min(next, end);
    }
    result.push_back(end);
    return result;
}

TEST(InputContracts, DailyResetsMatchTheCountBasedRule)
{
    const std::vector<dt::date> uk{{2024, 1, 1}, {2024, 3, 29}, {2024, 4, 1}, {2024, 5, 6}};
    const std::vector<dt::date> us{{2024, 1, 1}, {2024, 1, 15}, {2024, 2, 19}, {2024, 5, 27}};
    const dt::date              end_base(2024, 3, 25);
    for (const auto& cal : {weekends(), weekends(uk), combined(weekends(uk), weekends(us))})
    {
        for (const int step : {1, 2, 3, 5, 7, 20, 64, 400, std::numeric_limits<int>::max()})
        {
            for (int i = 0; i < 14; ++i)
            {
                const dt::date start = dt::date(2023, 12, 27) + i;
                const dt::date end   = end_base + i;
                const auto     grid  = reference_observations(start, end, step, *cal);
                const auto value = dt::testing::make_schedule(daily_resets(start, end, step, cal));
                ASSERT_EQ(value.periods().size(), 1);
                const auto& actual = value.periods().front().reset_periods_;
                ASSERT_EQ(actual.size() + 1, grid.size())
                    << "start " << start << " end " << end << " step " << step;
                for (std::size_t k = 0; k < actual.size(); ++k)
                {
                    EXPECT_EQ(actual[k].reset_date_, grid[k]);
                    EXPECT_EQ(actual[k].start_date_, std::max(grid[k], start));
                    EXPECT_EQ(actual[k].end_date_, grid[k + 1]);
                }
            }
        }
    }
}

// Forwards to a Saturday/Sunday calendar and records the work requested.
class counting_calendar final : public dt::calendar
{
public:
    dt::date add_business_days(const dt::date& from, int n) const override
    {
        shifted_ += n < 0 ? -static_cast<long long>(n) : n;
        return inner_.add_business_days(from, n);
    }
    bool     is_business_day(const dt::date& d) const override { return inner_.is_business_day(d); }
    dt::date next_business_day(const dt::date& d) const override
    {
        return inner_.next_business_day(d);
    }
    dt::date previous_business_day(const dt::date& d) const override
    {
        return inner_.previous_business_day(d);
    }
    int number_of_business_days(const dt::date& a, const dt::date& b) const override
    {
        ++counts_;
        return inner_.number_of_business_days(a, b);
    }
    bool is_weekend(const dt::date& d) const override { return inner_.is_weekend(d); }
    bool has_weekends() const noexcept override { return true; }
    bool has_holidays() const noexcept override { return false; }

    mutable long long counts_  = 0;
    mutable long long shifted_ = 0;

private:
    dt::calendar_single inner_{dt::weekend_enum::SATURDAY_SUNDAY};
};

// A calendar written in Python or Java can fail in any method.
class failing_calendar final : public dt::calendar
{
public:
    dt::date add_business_days(const dt::date&, int) const override { fail(); }
    bool     is_business_day(const dt::date&) const override { fail(); }
    dt::date next_business_day(const dt::date&) const override { fail(); }
    dt::date previous_business_day(const dt::date&) const override { fail(); }
    int      number_of_business_days(const dt::date&, const dt::date&) const override { fail(); }
    bool     is_weekend(const dt::date&) const override { fail(); }
    bool     has_weekends() const override { fail(); }
    bool     has_holidays() const override { fail(); }

private:
    [[noreturn]] static void fail() { throw std::out_of_range("failing calendar"); }
};

TEST(InputContracts, CombinedCalendarsPassOnErrors)
{
    const dt::ptr_const<dt::calendar> failing = dt::util::make_ptr_const<failing_calendar>();
    const dt::calendar_sequence       sequence({failing});
    const dt::calendar_union          either({failing});
    EXPECT_THROW((void)sequence.has_weekends(), std::out_of_range);
    EXPECT_THROW((void)sequence.has_holidays(), std::out_of_range);
    EXPECT_THROW((void)either.has_weekends(), std::out_of_range);
    EXPECT_THROW((void)either.has_holidays(), std::out_of_range);
}

TEST(InputContracts, DailyResetsDoWorkLinearInTheNumberOfResets)
{
    const auto  cal  = dt::util::make_ptr_const<counting_calendar>();
    const auto& use  = dynamic_cast<const counting_calendar&>(*cal);
    const auto value = dt::testing::make_schedule(daily_resets({2024, 1, 2}, {2054, 1, 2}, 1, cal));
    const auto resets = static_cast<long long>(value.periods().front().reset_periods_.size());
    EXPECT_GT(resets, 7000);
    EXPECT_EQ(use.counts_, 0);
    EXPECT_LE(use.shifted_, resets + 1);

    // A step beyond the leg must not be walked day by day.
    use.shifted_ = 0;
    (void)dt::testing::make_schedule(
        daily_resets({2024, 1, 2}, {2025, 1, 2}, std::numeric_limits<int>::max(), cal));
    EXPECT_EQ(use.counts_, 0);
    EXPECT_EQ(use.shifted_, 0);
}
}  // namespace

//-----------------------------------------------------------------------------
// Confirmed defects from the DateTime review
//-----------------------------------------------------------------------------
TEST(InputContracts, BusinessDayQueryRejectsAnInvalidDate)
{
    const dt::calendar_single none_cal;
    EXPECT_THROW((void)none_cal.is_business_day(dt::date{}), std::invalid_argument);
    const auto single = weekends({dt::date(2024, 12, 25)});
    EXPECT_THROW((void)single->is_business_day(dt::date{}), std::invalid_argument);
    EXPECT_THROW(
        (void)combined(single, weekends())->is_business_day(dt::date{}), std::invalid_argument);
}

TEST(InputContracts, RollRejectsAnUnparsedTenorButKeepsAnExplicitZero)
{
    const auto     imm = dt::business_day_convention::from_string("IMM");
    const dt::date d(2026, 12, 25);
    EXPECT_THROW((void)imm->roll(d, dt::tenor("")), std::invalid_argument);
    EXPECT_THROW((void)imm->roll(d, dt::tenor("INVALID")), std::invalid_argument);
    EXPECT_NO_THROW((void)imm->roll(d, dt::tenor("0D")));
    EXPECT_THROW((void)dt::tenor("+-3M"), std::exception);
    EXPECT_THROW((void)dt::tenor("+"), std::exception);
    EXPECT_EQ(dt::tenor("+3M").n(), 3);
    EXPECT_EQ(dt::tenor("-3M").n(), -3);
}

namespace
{
// A calendar whose destructor calls back into the registry, as a script-defined one may.
class reentrant_calendar final : public dt::calendar
{
public:
    explicit reentrant_calendar(std::shared_ptr<std::exception_ptr> failure)
        : failure_(std::move(failure))
    {
    }

    ~reentrant_calendar() override
    {
        try
        {
            (void)dt::calendar_registry::is_registered("REENTRANT");
        }
        catch (...)
        {
            *failure_ = std::current_exception();
        }
    }

    dt::date add_business_days(const dt::date& from, int) const override { return from; }
    bool     is_business_day(const dt::date&) const override { return true; }
    dt::date next_business_day(const dt::date& d) const override { return d; }
    dt::date previous_business_day(const dt::date& d) const override { return d; }
    int      number_of_business_days(const dt::date&, const dt::date&) const override { return 0; }
    bool     is_weekend(const dt::date&) const override { return false; }
    bool     has_weekends() const noexcept override { return false; }
    bool     has_holidays() const noexcept override { return false; }

private:
    std::shared_ptr<std::exception_ptr> failure_;
};
}  // namespace

TEST(InputContracts, ReplacingARegisteredCalendarDestroysTheOldOneOutsideTheLock)
{
    const auto failure = std::make_shared<std::exception_ptr>();
    dt::calendar_registry::register_calendar(
        "REENTRANT", dt::util::make_ptr_const<reentrant_calendar>(failure));
    EXPECT_NO_THROW(dt::calendar_registry::register_calendar("REENTRANT", weekends()));
    EXPECT_FALSE(*failure);
    EXPECT_TRUE(dt::calendar_registry::is_registered("REENTRANT"));
    dt::calendar_registry::unregister_calendar("REENTRANT");
    EXPECT_FALSE(dt::calendar_registry::is_registered("REENTRANT"));
}

TEST(InputContracts, ConventionStringsAreValidatedWhole)
{
    for (const char* bad : {"(15)junk",
             "(15,)",
             "(,15)",
             "()",
             "(15",
             "FOLLOWING()",
             "(6,MON)",
             "(7,MON)",
             "(0,MON)",
             "(15))"})
    {
        EXPECT_THROW((void)dt::business_day_convention::from_string(bad), std::invalid_argument)
            << bad;
    }
    EXPECT_NO_THROW((void)dt::business_day_convention::from_string("(15)"));
    EXPECT_NO_THROW((void)dt::business_day_convention::from_string(" ( 15 , true ) "));
    EXPECT_NO_THROW((void)dt::business_day_convention::from_string("(5,MON)"));
}

TEST(InputContracts, ConventionStringsNameTheWholeConventionSet)
{
    dt::calendar_registry::register_calendar("BDCF_USNY_TEST", weekends());
    const dt::date friday(2026, 7, 31);  // last business day of July 2026
    const auto     sfe = dt::business_day_convention::from_string("SFE");
    EXPECT_EQ(sfe->adjust(dt::date(2026, 7, 20)), dt::date(2026, 7, 10));
    const auto tbill = dt::business_day_convention::from_string("tbill,BDCF_USNY_TEST");
    EXPECT_EQ(tbill->adjust(dt::date(2026, 7, 16)), dt::date(2026, 7, 13));
    EXPECT_THROW((void)dt::business_day_convention::from_string("TBILL"), std::invalid_argument);

    // FRN keeps a last-business-day start on the last business day of each later month;
    // MODFOLLOWING does not.
    const auto frn = dt::business_day_convention::from_string("FRN,BDCF_USNY_TEST");
    const auto mod = dt::business_day_convention::from_string("MODFOLLOWING,BDCF_USNY_TEST");
    EXPECT_EQ(frn->roll(friday, dt::tenor("1M")), dt::date(2026, 8, 31));
    EXPECT_EQ(mod->roll(friday, dt::tenor("1M")), dt::date(2026, 8, 31));
    const dt::date jun_end(2026, 6, 30);
    EXPECT_EQ(frn->roll(jun_end, dt::tenor("1M")), dt::date(2026, 7, 31));
    EXPECT_EQ(mod->roll(jun_end, dt::tenor("1M")), dt::date(2026, 7, 30));
    dt::calendar_registry::unregister_calendar("BDCF_USNY_TEST");
}
