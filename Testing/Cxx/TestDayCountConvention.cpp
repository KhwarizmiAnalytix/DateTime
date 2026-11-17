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

#include "common/datetime_macros.h"
#include "calendar.h"
#include "datetime.h"
#include "datetime_helper.h"
#include "day_count_convention.h"
#include "schedule.h"
#include "tenor.h"
#include "year_month_day.h"
#include "serialization_round_trip.h"
#include "datetimeTest.h"

using namespace datetime;

// ============================================================================
// COMPREHENSIVE TESTS FOR DAY COUNT CONVENTION CLASS
// ============================================================================

// Test constructor and basic functionality
DATETIMETEST_VOID(DayCountConventionTest, ConstructorAndBasicFunctionality)
{
    DATETIME_LOG_INFO("Testing day_count_convention constructor and basic functionality...");

    // Test default constructor (should default to ACT_365)
    {
        day_count_convention default_conv;
        ::datetime::datetime             from = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime             to   = year_month_day(2023, 12, 31).to_datetime();

        double fraction = default_conv.fraction(from, to);
        EXPECT_GT(fraction, 0.0);
        EXPECT_LT(fraction, 1.1);  // Should be close to 1 year

        // Test holiday_list accessor
        EXPECT_TRUE(default_conv.holiday_list() == nullptr);

        DATETIME_LOG_INFO("Default constructor test passed");
    }

    // Test constructor with enum only
    {
        day_count_convention act_360_conv(day_count_convention_enum::ACT_360);
        ::datetime::datetime             from = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime             to   = year_month_day(2023, 12, 31).to_datetime();

        double fraction = act_360_conv.fraction(from, to);
        EXPECT_GT(fraction, 0.0);
        EXPECT_TRUE(act_360_conv.holiday_list() == nullptr);

        DATETIME_LOG_INFO("Enum-only constructor test passed");
    }

    // Test constructor with calendar
    {
        auto                 cal = util::make_ptr_const<calendar>();
        day_count_convention conv_with_cal(day_count_convention_enum::ACT_365, cal);

        EXPECT_TRUE(conv_with_cal.holiday_list() != nullptr);
        EXPECT_EQ(conv_with_cal.holiday_list(), cal);

        DATETIME_LOG_INFO("Constructor with calendar test passed");
    }
}

// Test ACT/365 convention
DATETIMETEST_VOID(DayCountConventionTest, ACT_365_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/365 day count convention...");

    day_count_convention conv(day_count_convention_enum::ACT_365);

    // Test exact one year
    ::datetime::datetime from     = year_month_day(2023, 1, 1).to_datetime();
    ::datetime::datetime to       = year_month_day(2024, 1, 1).to_datetime();
    double   fraction = conv.fraction(from, to);

    // Should be exactly 365/365 = 1.0 for non-leap year
    EXPECT_NEAR(fraction, 1.0, 1e-10);

    // Test leap year
    from     = year_month_day(2024, 1, 1).to_datetime();
    to       = year_month_day(2025, 1, 1).to_datetime();
    fraction = conv.fraction(from, to);

    // Should be 366/365 for leap year
    EXPECT_NEAR(fraction, 366.0 / 365.0, 1e-10);

    // Test partial year
    from     = year_month_day(2023, 1, 1).to_datetime();
    to       = year_month_day(2023, 7, 1).to_datetime();
    fraction = conv.fraction(from, to);

    // Should be approximately 0.5 (half year)
    EXPECT_GT(fraction, 0.45);
    EXPECT_LT(fraction, 0.55);

    DATETIME_LOG_INFO("ACT/365 convention test passed");
}

// Test ACT/360 convention
DATETIMETEST_VOID(DayCountConventionTest, ACT_360_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/360 day count convention...");

    day_count_convention conv(day_count_convention_enum::ACT_360);

    // Test exact one year
    ::datetime::datetime from     = year_month_day(2023, 1, 1).to_datetime();
    ::datetime::datetime to       = year_month_day(2024, 1, 1).to_datetime();
    double   fraction = conv.fraction(from, to);

    // Should be 365/360 for non-leap year
    EXPECT_NEAR(fraction, 365.0 / 360.0, 1e-10);

    // Test leap year
    from     = year_month_day(2024, 1, 1).to_datetime();
    to       = year_month_day(2025, 1, 1).to_datetime();
    fraction = conv.fraction(from, to);

    // Should be 366/360 for leap year
    EXPECT_NEAR(fraction, 366.0 / 360.0, 1e-10);

    DATETIME_LOG_INFO("ACT/360 convention test passed");
}

// Test ACT/ACT convention
DATETIMETEST_VOID(DayCountConventionTest, ACT_ACT_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/ACT day count convention...");

    day_count_convention conv(day_count_convention_enum::ACT_ACT);

    // Test exact one year (non-leap)
    ::datetime::datetime from     = year_month_day(2023, 1, 1).to_datetime();
    ::datetime::datetime to       = year_month_day(2024, 1, 1).to_datetime();
    double   fraction = conv.fraction(from, to);

    // ACT/ACT should be close to 1.0 for one year, but may not be exactly 1.0
    EXPECT_GT(fraction, 0.99);
    EXPECT_LT(fraction, 1.01);

    // Test exact one year (leap)
    from     = year_month_day(2024, 1, 1).to_datetime();
    to       = year_month_day(2025, 1, 1).to_datetime();
    fraction = conv.fraction(from, to);

    // ACT/ACT should be close to 1.0 for one year
    EXPECT_GT(fraction, 0.99);
    EXPECT_LT(fraction, 1.01);

    // Test partial year within same year
    from     = year_month_day(2023, 1, 1).to_datetime();
    to       = year_month_day(2023, 7, 1).to_datetime();
    fraction = conv.fraction(from, to);

    // Should be approximately 0.5 (half year) - ACT/ACT uses actual days
    EXPECT_GT(fraction, 0.45);
    EXPECT_LT(fraction, 0.55);

    DATETIME_LOG_INFO("ACT/ACT convention test passed");
}

// Test 30/360 conventions
DATETIMETEST_VOID(DayCountConventionTest, B_30_360_Conventions)
{
    DATETIME_LOG_INFO("Testing 30/360 day count conventions...");

    // Test B_30_360 (US/Bond basis)
    {
        day_count_convention conv(day_count_convention_enum::B_30_360);

        // Test exact one year
        ::datetime::datetime from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime to       = year_month_day(2024, 1, 1).to_datetime();
        double   fraction = conv.fraction(from, to);

        // Should be exactly 360/360 = 1.0
        EXPECT_NEAR(fraction, 1.0, 1e-10);

        // Test month-end dates (31st to 31st)
        from     = year_month_day(2023, 1, 31).to_datetime();
        to       = year_month_day(2023, 3, 31).to_datetime();
        fraction = conv.fraction(from, to);

        // Should be 60/360 (30 days for Feb + 30 days for Mar)
        EXPECT_NEAR(fraction, 60.0 / 360.0, 1e-10);

        DATETIME_LOG_INFO("B_30_360 convention test passed");
    }

    // Test B_30E_360 (European basis)
    {
        day_count_convention conv(day_count_convention_enum::B_30E_360);

        ::datetime::datetime from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime to       = year_month_day(2024, 1, 1).to_datetime();
        double   fraction = conv.fraction(from, to);

        // Should be exactly 360/360 = 1.0
        EXPECT_NEAR(fraction, 1.0, 1e-10);

        DATETIME_LOG_INFO("B_30E_360 convention test passed");
    }
}

// Test BUS/252 convention (requires calendar)
DATETIMETEST_VOID(DayCountConventionTest, BUS_252_Convention)
{
    DATETIME_LOG_INFO("Testing BUS/252 day count convention...");

    // Create calendar with some holidays
    std::vector<::datetime::datetime> holidays = {
        year_month_day(2023, 7, 4).to_datetime(),   // Independence Day
        year_month_day(2023, 12, 25).to_datetime()  // Christmas
    };
    auto cal = util::make_ptr_const<calendar>(weekend_type_enum::SATURDAY_SUNDAY, holidays);

    day_count_convention conv(day_count_convention_enum::BUS_252, cal);

    // Test that calendar is properly set
    EXPECT_TRUE(conv.holiday_list() != nullptr);
    EXPECT_EQ(conv.holiday_list(), cal);

    // Test business day calculation
    ::datetime::datetime from     = year_month_day(2023, 1, 2).to_datetime();  // Monday
    ::datetime::datetime to       = year_month_day(2023, 1, 6).to_datetime();  // Friday
    double   fraction = conv.fraction(from, to);

    // Should be 4 business days / 252
    EXPECT_NEAR(fraction, 4.0 / 252.0, 1e-10);

    // Test over weekend
    from     = year_month_day(2023, 1, 6).to_datetime();  // Friday
    to       = year_month_day(2023, 1, 9).to_datetime();  // Monday
    fraction = conv.fraction(from, to);

    // Should be 1 business day / 252 (weekend doesn't count)
    EXPECT_NEAR(fraction, 1.0 / 252.0, 1e-10);

    DATETIME_LOG_INFO("BUS/252 convention test passed");
}

// Test other specialized conventions
DATETIMETEST_VOID(DayCountConventionTest, SpecializedConventions)
{
    DATETIME_LOG_INFO("Testing specialized day count conventions...");

    // Test ACT/364
    {
        day_count_convention conv(day_count_convention_enum::ACT_364);
        ::datetime::datetime             from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime             to       = year_month_day(2024, 1, 1).to_datetime();
        double               fraction = conv.fraction(from, to);

        // Should be 365/364 for non-leap year
        EXPECT_NEAR(fraction, 365.0 / 364.0, 1e-10);

        DATETIME_LOG_INFO("ACT/364 convention test passed");
    }

    // Test ACT/365.25
    {
        day_count_convention conv(day_count_convention_enum::ACT_365_25);
        ::datetime::datetime             from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime             to       = year_month_day(2024, 1, 1).to_datetime();
        double               fraction = conv.fraction(from, to);

        // Should be 365/365.25 for non-leap year
        EXPECT_NEAR(fraction, 365.0 / 365.25, 1e-10);

        DATETIME_LOG_INFO("ACT/365.25 convention test passed");
    }

    // Test B_1_1 (always returns 1)
    {
        day_count_convention conv(day_count_convention_enum::B_1_1);
        ::datetime::datetime             from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime             to       = year_month_day(2023, 6, 1).to_datetime();
        double               fraction = conv.fraction(from, to);

        // Should always be 1.0
        EXPECT_NEAR(fraction, 1.0, 1e-10);

        DATETIME_LOG_INFO("B_1_1 convention test passed");
    }

    // Test B_1_2 (always returns 0.5)
    {
        day_count_convention conv(day_count_convention_enum::B_1_2);
        ::datetime::datetime             from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime             to       = year_month_day(2023, 6, 1).to_datetime();
        double               fraction = conv.fraction(from, to);

        // Should always be 0.5
        EXPECT_NEAR(fraction, 0.5, 1e-10);

        DATETIME_LOG_INFO("B_1_2 convention test passed");
    }
}

// Test edge cases and boundary conditions
DATETIMETEST_VOID(DayCountConventionTest, EdgeCasesAndBoundaryConditions)
{
    DATETIME_LOG_INFO("Testing edge cases and boundary conditions...");

    day_count_convention conv(day_count_convention_enum::ACT_365);

    // Test same date (should return 0)
    {
        ::datetime::datetime same_date = year_month_day(2023, 6, 15).to_datetime();
        double   fraction  = conv.fraction(same_date, same_date);
        EXPECT_NEAR(fraction, 0.0, 1e-10);

        DATETIME_LOG_INFO("Same date test passed");
    }

    // Test reverse dates (negative result)
    {
        ::datetime::datetime from     = year_month_day(2023, 12, 31).to_datetime();
        ::datetime::datetime to       = year_month_day(2023, 1, 1).to_datetime();
        double   fraction = conv.fraction(from, to);
        EXPECT_LT(fraction, 0.0);

        DATETIME_LOG_INFO("Reverse dates test passed");
    }

    // Test leap year boundary (Feb 28/29)
    {
        // Non-leap year
        ::datetime::datetime from     = year_month_day(2023, 2, 28).to_datetime();
        ::datetime::datetime to       = year_month_day(2023, 3, 1).to_datetime();
        double   fraction = conv.fraction(from, to);
        EXPECT_NEAR(fraction, 1.0 / 365.0, 1e-10);

        // Leap year
        from     = year_month_day(2024, 2, 28).to_datetime();
        to       = year_month_day(2024, 3, 1).to_datetime();
        fraction = conv.fraction(from, to);
        EXPECT_NEAR(fraction, 2.0 / 365.0, 1e-10);  // 2 days in leap year

        DATETIME_LOG_INFO("Leap year boundary test passed");
    }

    // Test month-end dates for 30/360
    {
        day_count_convention conv_30_360(day_count_convention_enum::B_30_360);

        // Test 31st to 31st (should be adjusted to 30th)
        ::datetime::datetime from     = year_month_day(2023, 1, 31).to_datetime();
        ::datetime::datetime to       = year_month_day(2023, 3, 31).to_datetime();
        double   fraction = conv_30_360.fraction(from, to);

        // Should be 60 days (30 for Feb + 30 for Mar) / 360
        EXPECT_NEAR(fraction, 60.0 / 360.0, 1e-10);

        DATETIME_LOG_INFO("Month-end adjustment test passed");
    }
}

// Test ACT/29 convention (special leap year handling)
DATETIMETEST_VOID(DayCountConventionTest, ACT_29_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/29 day count convention...");

    day_count_convention conv(day_count_convention_enum::ACT_29);

    // Test non-leap year
    {
        ::datetime::datetime from     = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime to       = year_month_day(2023, 12, 31).to_datetime();
        double   fraction = conv.fraction(from, to);

        // Should use 365 as denominator for non-leap year
        double expected = 364.0 / 365.0;  // 364 days between Jan 1 and Dec 31
        EXPECT_NEAR(fraction, expected, 1e-10);

        DATETIME_LOG_INFO("ACT/29 non-leap year test passed");
    }

    // Test leap year with Feb 29 included
    {
        ::datetime::datetime from     = year_month_day(2024, 2, 1).to_datetime();
        ::datetime::datetime to       = year_month_day(2024, 3, 1).to_datetime();
        double   fraction = conv.fraction(from, to);

        // Should use 366 as denominator when Feb 29 is included
        double expected = 29.0 / 366.0;  // 29 days in February 2024
        EXPECT_NEAR(fraction, expected, 1e-10);

        DATETIME_LOG_INFO("ACT/29 leap year test passed");
    }
}

// Test serialization functionality
DATETIMETEST_VOID(DayCountConventionTest, SerializationTests)
{
#if 0  // Serialization not available in this build
    DATETIME_LOG_INFO("Testing day_count_convention serialization...");

    // Test serialization without calendar
    {
        auto original =
            util::make_ptr_mutable<day_count_convention>(day_count_convention_enum::ACT_365);

        // Test JSON serialization
        auto json_deserialized =
            tester_helper::json_round_trip(original, "day_count_convention_act365.json");

        // Test binary serialization
        auto binary_deserialized =
            tester_helper::binary_round_trip(original, "day_count_convention_act365.bin");

        // Test functionality after deserialization
        ::datetime::datetime from = year_month_day(2023, 1, 1).to_datetime();
        ::datetime::datetime to   = year_month_day(2023, 12, 31).to_datetime();

        EXPECT_NEAR(original->fraction(from, to), json_deserialized->fraction(from, to), 1e-10);
        EXPECT_NEAR(original->fraction(from, to), binary_deserialized->fraction(from, to), 1e-10);

        DATETIME_LOG_INFO("Serialization without calendar test passed");
    }

    // Test serialization with calendar
    {
        std::vector<::datetime::datetime> holidays = {year_month_day(2023, 7, 4).to_datetime()};
        auto cal = util::make_ptr_const<calendar>(weekend_type_enum::SATURDAY_SUNDAY, holidays);

        auto original =
            util::make_ptr_mutable<day_count_convention>(day_count_convention_enum::BUS_252, cal);

        // Test JSON serialization
        auto json_deserialized =
            tester_helper::json_round_trip(original, "day_count_convention_bus252.json");

        // Test binary serialization
        auto binary_deserialized =
            tester_helper::binary_round_trip(original, "day_count_convention_bus252.bin");

        // Test functionality after deserialization
        ::datetime::datetime from = year_month_day(2023, 1, 2).to_datetime();  // Monday
        ::datetime::datetime to   = year_month_day(2023, 1, 6).to_datetime();  // Friday

        EXPECT_NEAR(original->fraction(from, to), json_deserialized->fraction(from, to), 1e-10);
        EXPECT_NEAR(original->fraction(from, to), binary_deserialized->fraction(from, to), 1e-10);

        // Test that calendar is preserved
        EXPECT_TRUE(json_deserialized->holiday_list() != nullptr);
        EXPECT_TRUE(binary_deserialized->holiday_list() != nullptr);

        DATETIME_LOG_INFO("Serialization with calendar test passed");
    }

    // Test serialization of different convention types
    {
        std::vector<day_count_convention_enum> conventions = {
            day_count_convention_enum::ACT_360,
            day_count_convention_enum::ACT_ACT,
            day_count_convention_enum::B_30_360,
            day_count_convention_enum::B_30E_360,
            day_count_convention_enum::ACT_364,
            day_count_convention_enum::B_1_1};

        for (auto conv_type : conventions)
        {
            auto original = util::make_ptr_mutable<day_count_convention>(conv_type);

            std::string json_filename =
                "day_count_convention_" + std::to_string(static_cast<int>(conv_type)) + ".json";
            std::string bin_filename =
                "day_count_convention_" + std::to_string(static_cast<int>(conv_type)) + ".bin";

            auto json_deserialized   = tester_helper::json_round_trip(original, json_filename);
            auto binary_deserialized = tester_helper::binary_round_trip(original, bin_filename);

            // Test basic functionality
            ::datetime::datetime from = year_month_day(2023, 1, 1).to_datetime();
            ::datetime::datetime to   = year_month_day(2023, 6, 1).to_datetime();

            EXPECT_NEAR(original->fraction(from, to), json_deserialized->fraction(from, to), 1e-10);
            EXPECT_NEAR(
                original->fraction(from, to), binary_deserialized->fraction(from, to), 1e-10);
        }

        DATETIME_LOG_INFO("Multiple convention types serialization test passed");
    }
#endif  // Serialization not available
}

// ============================================================================
// EXACT-VALUE REGRESSION TESTS (ISDA 2006 and OpenGamma reference values)
// Tests that previously failed or gave loose bounds have precise expected values.
// ============================================================================

DATETIMETEST_VOID(DayCountConventionTest, ExactValueRegressionTests)
{
    // Helper: build a datetime from y/m/d
    auto D = [](int y, int m, int d) {
        return year_month_day(y, m, d).to_datetime();
    };
    auto dcc = [](day_count_convention_enum e) {
        return day_count_convention(e);
    };

    // --- ACT/ACT ISDA (ISDA 2006 §4.16(b)) ---
    // 2024-01-01 → 2024-07-01: 182 days in leap year 366 → 182/366
    EXPECT_NEAR(dcc(day_count_convention_enum::ACT_ACT).fraction(D(2024,1,1), D(2024,7,1)),
                182.0 / 366.0, 1e-10)
        << "ACT/ACT ISDA 2024 H1: must use 366-day year for leap year";

    // 2023-01-01 → 2023-07-01: 181 days in non-leap year 365 → 181/365
    EXPECT_NEAR(dcc(day_count_convention_enum::ACT_ACT).fraction(D(2023,1,1), D(2023,7,1)),
                181.0 / 365.0, 1e-10)
        << "ACT/ACT ISDA 2023 H1: must use 365-day year for non-leap year";

    // ISDA reference example (OpenGamma paper, §4.16(b)):
    // 2003-11-01 → 2004-05-01: 61/365 + 121/366
    EXPECT_NEAR(dcc(day_count_convention_enum::ACT_ACT).fraction(D(2003,11,1), D(2004,5,1)),
                61.0/365.0 + 121.0/366.0, 1e-10)
        << "ACT/ACT ISDA cross-year with leap year";

    // Reversed dates must return the negation
    EXPECT_NEAR(dcc(day_count_convention_enum::ACT_ACT).fraction(D(2024,7,1), D(2024,1,1)),
                -(182.0 / 366.0), 1e-10)
        << "ACT/ACT reversed must return negative fraction";

    // --- NL/365 (No-Leap): Feb-29 not counted ---
    // 2024-02-01 → 2024-03-01: 29 calendar days, minus 1 (Feb-29) = 28 days / 365
    EXPECT_NEAR(dcc(day_count_convention_enum::NL_365).fraction(D(2024,2,1), D(2024,3,1)),
                28.0 / 365.0, 1e-10)
        << "NL/365: Feb-29 must not be counted";

    // 2023-02-01 → 2023-03-01: 28 calendar days, no Feb-29 → 28/365
    EXPECT_NEAR(dcc(day_count_convention_enum::NL_365).fraction(D(2023,2,1), D(2023,3,1)),
                28.0 / 365.0, 1e-10)
        << "NL/365: non-leap year must give same result as leap year";

    // --- ACT/365A: denominator 366 when Feb-29 is in the period ---
    // 2024-01-01 → 2024-04-01: 91 days, contains Feb-29 → 91/366
    EXPECT_NEAR(dcc(day_count_convention_enum::ACT_365_A).fraction(D(2024,1,1), D(2024,4,1)),
                91.0 / 366.0, 1e-10)
        << "ACT/365A: must use 366 when Feb-29 falls in the period";

    // 2024-03-01 → 2024-04-01: 31 days, Feb-29 not in period → 31/365
    EXPECT_NEAR(dcc(day_count_convention_enum::ACT_365_A).fraction(D(2024,3,1), D(2024,4,1)),
                31.0 / 365.0, 1e-10)
        << "ACT/365A: must use 365 when Feb-29 is not in the period";

    // --- add_tenor month-end clamping ---
    // Jan-31 + 1M = Feb-29 (not Mar-01/02)
    EXPECT_EQ(datetime_helper::add_tenor(D(2024,1,31), tenor(1, tenor_unit_enum::MONTH)),
              D(2024,2,29))
        << "Jan-31 + 1M must clamp to Feb-29 in a leap year";

    // Jan-31 + 1M in non-leap year = Feb-28
    EXPECT_EQ(datetime_helper::add_tenor(D(2023,1,31), tenor(1, tenor_unit_enum::MONTH)),
              D(2023,2,28))
        << "Jan-31 + 1M must clamp to Feb-28 in a non-leap year";

    // Mar-31 - 1M = Feb-29
    EXPECT_EQ(datetime_helper::add_tenor(D(2024,3,31), tenor(1, tenor_unit_enum::MONTH), -1),
              D(2024,2,29))
        << "Mar-31 - 1M must clamp to Feb-29 in a leap year";

    // Feb-29 + 1Y = Feb-28 (non-leap target)
    EXPECT_EQ(datetime_helper::add_tenor(D(2024,2,29), tenor(1, tenor_unit_enum::YEAR)),
              D(2025,2,28))
        << "Feb-29 + 1Y must clamp to Feb-28 in non-leap target year";

    // Jan-31 + 2M = Mar-31 (anchor-based: not stepping from Feb-29 to get Mar-29)
    EXPECT_EQ(datetime_helper::add_tenor(D(2024,1,31), tenor(1, tenor_unit_enum::MONTH), 2),
              D(2024,3,31))
        << "Jan-31 + 2M must be Mar-31 (anchor-based)";

    // --- schedule: EOM propagation ---
    {
        std::vector<::datetime::datetime> g;
        schedule::generate_unadjusted_grid(g, D(2024,1,31), D(2024,7,31),
                                           tenor(1, tenor_unit_enum::MONTH));
        ASSERT_EQ(g.size(), 7u) << "1M grid Jan-31→Jul-31 must have 7 dates";
        EXPECT_EQ(g[0], D(2024,1,31));
        EXPECT_EQ(g[1], D(2024,2,29)) << "k=1: Feb EOM in leap year";
        EXPECT_EQ(g[2], D(2024,3,31)) << "k=2: anchor-based, not stepped from Feb-29";
        EXPECT_EQ(g[3], D(2024,4,30)) << "k=3: Apr EOM";
        EXPECT_EQ(g[4], D(2024,5,31)) << "k=4";
        EXPECT_EQ(g[5], D(2024,6,30)) << "k=5: Jun EOM";
        EXPECT_EQ(g[6], D(2024,7,31)) << "k=6: endpoint";
    }

    // --- number_of_business_days: (a,b] convention ---
    {
        calendar w(weekend_type_enum::SATURDAY_SUNDAY, {});
        // Wed 2024-08-21 → Mon 2024-08-26: Thu+Fri = 2 business days (Sat+Sun excluded)
        EXPECT_EQ(w.number_of_business_days(D(2024,8,21), D(2024,8,26)), 3)
            << "Wed→Mon: Thu, Fri, Mon = 3 business days";
        // Wed → Fri: Thu, Fri = 2
        EXPECT_EQ(w.number_of_business_days(D(2024,8,21), D(2024,8,23)), 2);
        // Sat → Mon: Sun (skip), Mon = 1
        EXPECT_EQ(w.number_of_business_days(D(2024,8,24), D(2024,8,26)), 1);
        // Mon → Mon (1 week): 5 business days
        EXPECT_EQ(w.number_of_business_days(D(2024,8,19), D(2024,8,26)), 5);
        // Negation symmetry
        EXPECT_EQ(w.number_of_business_days(D(2024,8,26), D(2024,8,19)), -5);
    }
}

// Main test function that runs all day count convention tests
DATETIMETEST(Util, DayCountConvention)
{
    START_LOG_TO_FILE_NAME(day_count_convention);

    DATETIME_LOG_INFO("Starting comprehensive day_count_convention tests...");

    // Basic functionality tests
    DATETIMETEST_CALL(DayCountConventionTest, ConstructorAndBasicFunctionality)

    // Convention-specific tests
    DATETIMETEST_CALL(DayCountConventionTest, ACT_365_Convention)
    DATETIMETEST_CALL(DayCountConventionTest, ACT_360_Convention)
    DATETIMETEST_CALL(DayCountConventionTest, ACT_ACT_Convention)
    DATETIMETEST_CALL(DayCountConventionTest, B_30_360_Conventions)
    DATETIMETEST_CALL(DayCountConventionTest, BUS_252_Convention)
    DATETIMETEST_CALL(DayCountConventionTest, SpecializedConventions)
    DATETIMETEST_CALL(DayCountConventionTest, ACT_29_Convention)

    // Edge cases and boundary conditions
    DATETIMETEST_CALL(DayCountConventionTest, EdgeCasesAndBoundaryConditions)

    // Exact-value regression tests (ISDA/OpenGamma reference values)
    DATETIMETEST_CALL(DayCountConventionTest, ExactValueRegressionTests)

    // Serialization tests
    // DATETIMETEST_CALL(DayCountConventionTest, SerializationTests)  // Serialization not available

    DATETIME_LOG_INFO("All day_count_convention tests completed successfully!");

    END_LOG_TO_FILE_NAME(day_count_convention);
    END_TEST();
}
