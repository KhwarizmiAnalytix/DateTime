// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/*
 * Tests for the date members consumed by business_day_convention,
 * day_count_fraction and calendar.
 */

#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>

#include "date.h"
#include "datetimeTest.h"
#include "tenor/tenor.h"

namespace dt = ::datetime;
using namespace std::chrono;

static_assert(std::is_constructible_v<dt::date, double>);
static_assert(!std::is_convertible_v<double, dt::date>);

TEST(Date, ExcelSerialCalendarDays)
{
    EXPECT_EQ(dt::date(1.0), dt::date(1900, 1, 1));
    EXPECT_EQ(dt::date(59.0), dt::date(1900, 2, 28));
    EXPECT_EQ(dt::date(61.0), dt::date(1900, 3, 1));
    EXPECT_EQ(dt::date(25569.0), dt::date(1970, 1, 1));
    EXPECT_EQ(dt::date(46381.0), dt::date(2026, 12, 25));
    EXPECT_EQ(dt::date(2958465.0), dt::date(9999, 12, 31));
}

TEST(Date, ExcelSerialFractionalDays)
{
    EXPECT_EQ(dt::date(59.25), dt::date(1900, 2, 28, 6, 0, 0));
    EXPECT_EQ(dt::date(46381.5), dt::date(2026, 12, 25, 12, 0, 0));
    EXPECT_EQ(dt::date(46381.75), dt::date(2026, 12, 25, 18, 0, 0));
    EXPECT_EQ(dt::date(46381.0 + 1.0 / 86400.0), dt::date(2026, 12, 25, 0, 0, 1));
    EXPECT_EQ(dt::date(46381.0 + 1.7 / 86400.0), dt::date(2026, 12, 25, 0, 0, 2));
    EXPECT_EQ(dt::date(std::nextafter(60.0, 0.0)), dt::date(1900, 2, 28, 23, 59, 59));
    EXPECT_EQ(dt::date(std::nextafter(2958466.0, 0.0)), dt::date(9999, 12, 31, 23, 59, 59));
}

TEST(Date, RejectsInvalidExcelSerials)
{
    const double infinity = std::numeric_limits<double>::infinity();
    for (double serial : {-infinity,
             -1.0,
             0.0,
             0.5,
             60.0,
             60.5,
             std::nextafter(61.0, 0.0),
             2958466.0,
             infinity,
             std::numeric_limits<double>::quiet_NaN()})
    {
        EXPECT_THROW((void)dt::date(serial), std::invalid_argument) << serial;
    }
}

static void grouped_case_Date_CalendarArithmetic()
{
    EXPECT_EQ(dt::date(2024, 2, 10).end_of_month(), dt::date(2024, 2, 29));
    EXPECT_EQ(
        dt::date(2024, 2, 10).end_of_month(/*ignore_leap_years=*/true), dt::date(2024, 2, 28));
    EXPECT_EQ(dt::date(2024, 1, 31).add_months(1), dt::date(2024, 2, 29));
    EXPECT_EQ(dt::date(2024, 2, 29).add_years(1), dt::date(2025, 2, 28));
    EXPECT_EQ(dt::date(2023, 7, 1).nth_weekday(3, Friday), dt::date(2023, 7, 21));
    EXPECT_EQ(dt::date::leap_days_between(dt::date(2020, 2, 28), dt::date(2024, 2, 29)), 2);
    EXPECT_EQ(dt::date::days_in_month(2100, 2), 28);
}

static void grouped_case_Date_CivilFields()
{
    const dt::date d(2024, 3, 9);
    EXPECT_EQ(d.year(), 2024);
    EXPECT_EQ(d.month(), 3);
    EXPECT_EQ(d.day(), 9);
    EXPECT_EQ(d.weekday(), Saturday);
}

static void grouped_case_Date_MonthQueries()
{
    EXPECT_EQ(dt::date(2024, 2, 1).days_in_month(), 29);
    EXPECT_EQ(dt::date(2024, 2, 1).days_in_month(true), 28);
    EXPECT_EQ(dt::date(2023, 4, 1).days_in_month(), 30);
    EXPECT_EQ(dt::date::days_in_month(2023, 0), 0);
    EXPECT_EQ(dt::date::days_in_month(2023, 13), 0);

    EXPECT_EQ(dt::date(2024, 6, 1).days_in_year(), 366);
    EXPECT_EQ(dt::date(2023, 6, 1).days_in_year(), 365);

    EXPECT_TRUE(dt::date(2024, 2, 29).is_end_of_month());
    EXPECT_FALSE(dt::date(2024, 2, 28).is_end_of_month());
    EXPECT_TRUE(dt::date(2024, 2, 28).is_end_of_month(/*ignore_leap_years=*/true));

    EXPECT_TRUE(dt::date(2024, 5, 1).same_month(dt::date(2024, 5, 31)));
    EXPECT_FALSE(dt::date(2024, 5, 1).same_month(dt::date(2025, 5, 1)));
    EXPECT_FALSE(dt::date(2024, 5, 31).same_month(dt::date(2024, 6, 1)));
}

static void grouped_case_Date_WithDayClamps()
{
    EXPECT_EQ(dt::date(2023, 2, 10).with_day(31), dt::date(2023, 2, 28));
    EXPECT_EQ(dt::date(2024, 2, 10).with_day(29, true), dt::date(2024, 2, 28));
    EXPECT_EQ(dt::date(2024, 7, 10).with_day(15), dt::date(2024, 7, 15));
    EXPECT_EQ(dt::date(2024, 7, 10).with_day(0), dt::date(2024, 7, 1));
    EXPECT_EQ(dt::date(2023, 3, 31).with_day(31), dt::date(2023, 3, 31));
    EXPECT_EQ(dt::date(2024, 2, 29).with_day(31, true), dt::date(2024, 2, 28));
    EXPECT_EQ(dt::date(1969, 12, 31, 9, 30, 0).with_day(2), dt::date(1969, 12, 2, 9, 30, 0));
    EXPECT_EQ(dt::date(2024, 7, 10).start_of_month(), dt::date(2024, 7, 1));
}

static void grouped_case_Date_WeekdaysInMonth()
{
    const dt::date jul(2023, 7, 15);
    EXPECT_EQ(jul.nth_weekday(1, Monday), dt::date(2023, 7, 3));
    EXPECT_EQ(jul.nth_weekday(5, Monday), dt::date(2023, 7, 31));
    EXPECT_TRUE(dt::date(2023, 2, 1).nth_weekday(5, Monday).invalid());
    EXPECT_TRUE(jul.nth_weekday(0, Monday).invalid());
    EXPECT_TRUE(jul.nth_weekday(6, Monday).invalid());
    EXPECT_EQ(jul.last_weekday(Friday), dt::date(2023, 7, 28));
}

static void grouped_case_Date_AddMonthsAndYears()
{
    EXPECT_EQ(dt::date(2023, 1, 31).add_months(1), dt::date(2023, 2, 28));
    EXPECT_EQ(dt::date(2023, 3, 31).add_months(-1), dt::date(2023, 2, 28));
    EXPECT_EQ(dt::date(2023, 11, 15).add_months(3), dt::date(2024, 2, 15));
    EXPECT_EQ(dt::date(2024, 2, 29).add_years(4), dt::date(2028, 2, 29));
    EXPECT_EQ(dt::date(2024, 2, 29).add_years(-1), dt::date(2023, 2, 28));

    // Tenor arithmetic is defined in terms of the members.
    EXPECT_EQ(dt::date(2023, 1, 31) + dt::tenor("1m"), dt::date(2023, 1, 31).add_months(1));
    EXPECT_EQ(dt::date(2024, 2, 29) + dt::tenor("1y"), dt::date(2024, 2, 29).add_years(1));
}

static void grouped_case_Date_InvalidPropagates()
{
    const dt::date bad;
    EXPECT_TRUE(bad.start_of_month().invalid());
    EXPECT_TRUE(bad.end_of_month().invalid());
    EXPECT_TRUE(bad.with_day(10).invalid());
    EXPECT_TRUE(bad.nth_weekday(1, Monday).invalid());
    EXPECT_TRUE(bad.last_weekday(Monday).invalid());
    EXPECT_TRUE(bad.add_months(1).invalid());
    EXPECT_TRUE(bad.add_years(1).invalid());
}

static void grouped_case_Date_LeapDaysBetweenMatchesBruteForce()
{
    // Reference: the per-year loop the day counts used before.
    auto reference = [](const dt::date& from, const dt::date& to)
    {
        int count = 0;
        for (int y = std::min(from, to).year(); y <= std::max(from, to).year(); ++y)
        {
            if (!dt::date::is_leap_year(y))
            {
                continue;
            }
            const dt::date feb29(y, 2, 29);
            if (feb29 > from && feb29 <= to)
            {
                ++count;
            }
            else if (feb29 > to && feb29 <= from)
            {
                --count;
            }
        }
        return count;
    };

    const dt::date anchors[] = {dt::date(1899, 12, 31),
        dt::date(1900, 2, 28),
        dt::date(1900, 3, 1),
        dt::date(1996, 2, 28),
        dt::date(1996, 2, 29),
        dt::date(1996, 3, 1),
        dt::date(2000, 2, 29),
        dt::date(2000, 3, 1),
        dt::date(2023, 12, 31),
        dt::date(2024, 2, 28),
        dt::date(2024, 2, 29),
        dt::date(2100, 3, 1),
        dt::date(2400, 2, 29)};

    for (const auto& a : anchors)
    {
        for (const auto& b : anchors)
        {
            EXPECT_EQ(dt::date::leap_days_between(a, b), reference(a, b))
                << a.to_string() << " -> " << b.to_string();
        }
    }
}

static void grouped_case_Date_ValueTypeAndHash()
{
    std::unordered_map<std::pair<dt::date, dt::date>, int, dt::pair_hash> m;
    m[{dt::date(2024, 1, 1), dt::date(2024, 2, 1)}] = 1;
    EXPECT_EQ((m[{dt::date(2024, 1, 1), dt::date(2024, 2, 1)}]), 1);
    EXPECT_EQ(dt::format_date(dt::date(2024, 3, 9), "%d %b %Y"), "09 Mar 2024");
}

TEST(Date, ForwardMonthBoundaries)
{
    EXPECT_EQ(dt::date::start_fwd("BOCT27"), dt::date(2027, 10, 1));
    EXPECT_EQ(dt::date::start_fwd("EOCT27"), dt::date(2027, 10, 31));
    EXPECT_EQ(dt::date::from_string("BOCT27"), dt::date(2027, 10, 1));
    EXPECT_EQ(dt::date::from_string("EOCT27"), dt::date(2027, 10, 31));
    EXPECT_EQ(dt::date::from_string("efeb28"), dt::date(2028, 2, 29));
    EXPECT_THROW((void)dt::date::start_fwd("BOCT"), std::invalid_argument);
    EXPECT_EQ(dt::date::start_fwd("eFeB00"), dt::date(2000, 2, 29));
    EXPECT_EQ(dt::date::from_string("BDEC99", dt::date(1980, 1, 1)), dt::date(2099, 12, 1));
    for (const auto* label : {"EXXX27", "XOCT27", "BOCT+2", "EOCT2X", "BOCT", "EOCT"})
    {
        EXPECT_THROW((void)dt::date::from_string(label), std::invalid_argument) << label;
    }
}

static void grouped_case_Date_FromStringRejectsTrailingGarbage()
{
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21garbage"));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-2x"));
    EXPECT_ANY_THROW((void)dt::date::from_string("1Jan2026x"));
    EXPECT_ANY_THROW((void)dt::date::from_string("Jan202x"));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21T10:30+88:99"));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21 "));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21T"));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21T10:00:00junk"));

    EXPECT_EQ(dt::date::from_string("2026-11-21"), dt::date(2026, 11, 21));
    EXPECT_EQ(dt::date::from_string("2026-11-21T10:30"), dt::date(2026, 11, 21, 10, 30, 0));
    EXPECT_EQ(dt::date::from_string("2026-11-21T10:30:15"), dt::date(2026, 11, 21, 10, 30, 15));
    EXPECT_EQ(
        dt::date::from_string("2026-11-21T10:30:15.250Z"), dt::date(2026, 11, 21, 10, 30, 15));
    EXPECT_EQ(
        dt::date::from_string("2026-11-21 10:30:15+01:00"), dt::date(2026, 11, 21, 10, 30, 15));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21T24:00:00"));
    EXPECT_ANY_THROW((void)dt::date::from_string("2026-11-21T12:60:00"));
}

static void grouped_case_Date_TimeOfDay()
{
    const dt::date stamp(2024, 1, 31, 10, 30, 15);
    EXPECT_EQ(stamp.hour(), 10);
    EXPECT_EQ(stamp.minute(), 30);
    EXPECT_EQ(stamp.second(), 15);
    EXPECT_EQ(stamp.to_string(), "2024-01-31T10:30:15");
    EXPECT_EQ(dt::date(2024, 3, 9).to_string(), "2024-03-09");
    EXPECT_EQ(dt::date::from_string(stamp.to_string()), stamp);
    EXPECT_EQ(dt::format_date(stamp, "%Y-%m-%d %H:%mi:%S"), "2024-01-31 10:30:15");
    EXPECT_EQ(dt::format_date(stamp, "%H:%M:%S"), "10:30:15");

    EXPECT_EQ(stamp.add_months(1), dt::date(2024, 2, 29, 10, 30, 15));
    EXPECT_EQ(stamp.end_of_month(), stamp);
    EXPECT_EQ(stamp + dt::date::days{1}, dt::date(2024, 2, 1, 10, 30, 15));
    EXPECT_EQ(stamp + dt::tenor("1d"), dt::date(2024, 2, 1, 10, 30, 15));

    EXPECT_EQ(dt::date(2024, 1, 2, 1, 0, 0) - dt::date(2024, 1, 1, 23, 0, 0), dt::date::days{1});
    EXPECT_LT(dt::date(2024, 1, 1, 10, 0, 0), dt::date(2024, 1, 1, 11, 0, 0));
    EXPECT_LT(dt::date(2024, 1, 1, 23, 0, 0), dt::date(2024, 1, 2));
    EXPECT_EQ(dt::date(2024, 1, 1, 23, 59, 60), dt::date(2024, 1, 2));
    EXPECT_EQ(dt::date(2024, 1, 1, -1, 0, 0), dt::date(2023, 12, 31, 23, 0, 0));

    std::hash<dt::date> hasher;
    EXPECT_EQ(hasher(stamp), hasher(dt::date(2024, 1, 31, 10, 30, 15)));
    EXPECT_NE(hasher(stamp), hasher(dt::date(2024, 1, 31)));
}

// Related cases share scenario-level test results; each helper keeps fatal failures local.
TEST(Date, CalendarFieldsAndMonthQueries)
{
    {
        SCOPED_TRACE("CivilFields");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_CivilFields());
    }
    {
        SCOPED_TRACE("MonthQueries");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_MonthQueries());
    }
    {
        SCOPED_TRACE("WithDayClamps");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_WithDayClamps());
    }
    {
        SCOPED_TRACE("WeekdaysInMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_WeekdaysInMonth());
    }
    {
        SCOPED_TRACE("CalendarArithmetic");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_CalendarArithmetic());
    }
}

TEST(Date, MonthAndYearArithmetic)
{
    {
        SCOPED_TRACE("AddMonthsAndYears");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_AddMonthsAndYears());
    }
}

TEST(Date, InvalidValuePropagation)
{
    {
        SCOPED_TRACE("InvalidPropagates");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_InvalidPropagates());
    }
}

TEST(Date, LeapDayCountReferenceCheck)
{
    {
        SCOPED_TRACE("LeapDaysBetweenMatchesBruteForce");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_LeapDaysBetweenMatchesBruteForce());
    }
}

TEST(Date, ValueAndFormatting)
{
    {
        SCOPED_TRACE("ValueTypeAndHash");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_ValueTypeAndHash());
    }
}

TEST(Date, FixedWidthIsoGrammarAndRoundTrips)
{
    for (const auto& d :
        {dt::date(1, 1, 2), dt::date(2000, 2, 29, 1, 2, 3), dt::date(9999, 12, 31, 23, 59, 59)})
    {
        EXPECT_TRUE(dt::date::is_date(d.to_string()));
        EXPECT_EQ(dt::date::from_string(d.to_string()), d);
    }
    for (int year : {-15, 10000})
    {
        const dt::date d(year, 1, 2);
        EXPECT_EQ(d.to_string(), dt::format_date(d, "%Y-%m-%d"));
    }
    EXPECT_TRUE(dt::date::is_date("2024-02-29T23:59:59.009"));
    for (const auto* text : {"1900-02-29",
             "2024-13-01",
             "2024-00-00",
             "202a-03-30",
             "2024-02-29T12:34:56.",
             "2024-02-29T12:34:56.00a",
             "2024-02-29T12:34:60",
             "2024-02-29T12:34.123",
             "2024-02-29T12:34+24:00",
             "2024-02-29T12:34-2360",
             "2024-02-29T12:34-01",
             "2024-02-29T12:34:56.1Zx"})
    {
        EXPECT_FALSE(dt::date::is_date(text)) << text;
        EXPECT_THROW((void)dt::date::from_string(text), std::invalid_argument) << text;
    }
    for (const auto* text : {"2024-02-29 01:02",
             "2024-02-29T01:02:00.123456Z",
             "2024-02-29T01:02-2359",
             "2024-02-29T01:02:00+23:59"})
    {
        EXPECT_FALSE(dt::date::is_date(text));
        EXPECT_EQ(dt::date::from_string(text), dt::date(2024, 2, 29, 1, 2, 0));
    }
}

TEST(Date, StringParsing)
{
    {
        SCOPED_TRACE("FromStringRejectsTrailingGarbage");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_FromStringRejectsTrailingGarbage());
    }
    {
        SCOPED_TRACE("TimeOfDay");
        EXPECT_NO_FATAL_FAILURE(grouped_case_Date_TimeOfDay());
    }
}
