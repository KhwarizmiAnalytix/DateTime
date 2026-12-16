// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_from_convention.h"
#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "day_count_fraction/day_count_fraction_enum.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <vector>

namespace datetime::strata
{
enum class calendar_id : int
{
#define STRATA_CALENDAR(name, weekend, ...) name,
#include "../Reference/strata/fixtures/calendars.inc"
#undef STRATA_CALENDAR
};
}  // namespace datetime::strata

namespace
{
using datetime::business_day_convention_enum;
using datetime::day_count_fraction_enum;
using datetime::strata::calendar_id;

datetime::date unpack_date(int packed)
{
    return datetime::date(packed / 10000, packed / 100 % 100, packed % 100);
}

datetime::ptr_const<datetime::calendar> make_calendar(
    datetime::weekend_enum weekend, std::initializer_list<int> holidays)
{
    std::vector<datetime::date> dates;
    for (int holiday : holidays)
    {
        dates.push_back(unpack_date(holiday));
    }
    return datetime::util::make_ptr_const<datetime::calendar_single>(weekend, dates);
}

datetime::ptr_const<datetime::calendar> reference_calendar(calendar_id id)
{
    // No process-global calendar registration: each fixture has explicit inputs.
    static const datetime::ptr_const<datetime::calendar> calendars[] = {
#define STRATA_CALENDAR(name, weekend, ...)                                                        \
    make_calendar(datetime::weekend_enum::weekend, {__VA_ARGS__}),
#include "../Reference/strata/fixtures/calendars.inc"
#undef STRATA_CALENDAR
    };
    return calendars[static_cast<unsigned>(id)];
}

struct day_count_case
{
    day_count_fraction_enum convention_;
    calendar_id             calendar_;
    int                     start_;
    int                     end_;
    double                  expected_;
};

constexpr day_count_case day_count_cases[] = {
#define STRATA_DCF(convention, calendar, start, end, expected)                                     \
    {day_count_fraction_enum::convention, calendar_id::calendar, start, end, expected},
#include "../Reference/strata/fixtures/day_counts.inc"
#undef STRATA_DCF
};

struct business_day_case
{
    business_day_convention_enum convention_;
    calendar_id                  calendar_;
    int                          input_;
    int                          expected_;
};

constexpr business_day_case business_day_cases[] = {
#define STRATA_BDC(convention, calendar, input, expected)                                          \
    {business_day_convention_enum::convention, calendar_id::calendar, input, expected},
#include "../Reference/strata/fixtures/business_days.inc"
#undef STRATA_BDC
};

void check_day_count_case(const day_count_case& row)
{
    SCOPED_TRACE(::testing::Message()
                 << "Strata 2.12.78: enum=" << static_cast<int>(row.convention_)
                 << " calendar=" << static_cast<int>(row.calendar_) << " start=" << row.start_
                 << " end=" << row.end_);
    const datetime::day_count_fraction convention(
        row.convention_, reference_calendar(row.calendar_));
    const double actual = convention.fraction(unpack_date(row.start_), unpack_date(row.end_));
    ASSERT_TRUE(std::isfinite(actual));
    // Double.toString preserves the JVM double exactly. Allow a few operations'
    // rounding (e.g. ACT_365_A's intermediate scaling), scaled to the year fraction.
    const double tolerance =
        32 * std::numeric_limits<double>::epsilon() * std::max(1.0, std::abs(row.expected_));
    EXPECT_NEAR(actual, row.expected_, tolerance);
}

void check_day_count(day_count_fraction_enum convention)
{
    int checked = 0;
    for (const auto& row : day_count_cases)
    {
        if (row.convention_ == convention)
        {
            check_day_count_case(row);
            ++checked;
        }
    }
    EXPECT_GT(checked, 0) << "Missing Strata fixtures";
}

void check_business_day(business_day_convention_enum convention)
{
    int checked = 0;
    for (const auto& row : business_day_cases)
    {
        if (row.convention_ == convention)
        {
            SCOPED_TRACE(::testing::Message()
                         << "Strata 2.12.78: enum=" << static_cast<int>(row.convention_)
                         << " calendar=" << static_cast<int>(row.calendar_)
                         << " input=" << row.input_);
            const datetime::business_day_convention_from_convention adjustment(
                row.convention_, reference_calendar(row.calendar_));
            EXPECT_EQ(adjustment.adjust(unpack_date(row.input_)), unpack_date(row.expected_));
            ++checked;
        }
    }
    EXPECT_GT(checked, 0) << "Missing Strata fixtures";
}

#define STRATA_DCF_TEST(convention)                                                                \
    TEST(StrataReference, Dcf_##convention)                                                        \
    {                                                                                              \
        check_day_count(day_count_fraction_enum::convention);                                      \
    }

STRATA_DCF_TEST(ACT_365)
STRATA_DCF_TEST(ACT_360)
STRATA_DCF_TEST(ACT_ACT)
STRATA_DCF_TEST(B_30_360)
STRATA_DCF_TEST(B_30E_360)
STRATA_DCF_TEST(FIXED_360)
STRATA_DCF_TEST(B_30_360_1)
STRATA_DCF_TEST(ACT_365_25)
STRATA_DCF_TEST(ACT_365_A)
STRATA_DCF_TEST(NL_365)
STRATA_DCF_TEST(ACT_364)
STRATA_DCF_TEST(ISMA)
STRATA_DCF_TEST(B_30G_360)
STRATA_DCF_TEST(ACT_1230D)
STRATA_DCF_TEST(B_30U_360)
STRATA_DCF_TEST(B_1_1)
STRATA_DCF_TEST(ACT_ACT_AFB)
STRATA_DCF_TEST(ACT_ACT_YEAR)
STRATA_DCF_TEST(B_30E_360_ISDA)
STRATA_DCF_TEST(ACT_365L)
STRATA_DCF_TEST(B_30U_360_NOEOM)
STRATA_DCF_TEST(NL_360)
STRATA_DCF_TEST(BUS_252)
#undef STRATA_DCF_TEST

#define STRATA_BDC_TEST(convention)                                                                \
    TEST(StrataReference, Bdc_##convention)                                                        \
    {                                                                                              \
        check_business_day(business_day_convention_enum::convention);                              \
    }

STRATA_BDC_TEST(UNADJUSTED)
STRATA_BDC_TEST(FOLLOWING)
STRATA_BDC_TEST(PRECEDING)
STRATA_BDC_TEST(MODIFIED_FOLLOWING)
STRATA_BDC_TEST(MODIFIED_FOLLOWING_BI_MONTHLY)
STRATA_BDC_TEST(MODIFIED_PRECEDING)
STRATA_BDC_TEST(NEAREST_FOLLOWING)
#undef STRATA_BDC_TEST
}  // namespace
