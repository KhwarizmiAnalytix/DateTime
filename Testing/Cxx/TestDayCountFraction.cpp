// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "common/datetime_macros.h"
#include "date.h"
#include "datetimeTest.h"
#include "day_count_fraction/day_count_fraction.h"
#include "day_count_fraction/day_count_fraction_enum.h"
#include "serialization_round_trip.h"
#include "tenor/tenor.h"

using namespace datetime;

// ============================================================================
// COMPREHENSIVE TESTS FOR DAY COUNT CONVENTION CLASS
// ============================================================================

// Test constructor and basic functionality
DATETIMETEST_VOID(DayCountConventionTest, ConstructorAndBasicFunctionality)
{
    DATETIME_LOG_INFO("Testing day_count_fraction constructor and basic functionality...");

    // Test default constructor (should default to ACT_365)
    {
        day_count_fraction default_conv;
        ::datetime::date   from = ::datetime::date(2023, 1, 1);
        ::datetime::date   to   = ::datetime::date(2023, 12, 31);

        double fraction = default_conv.fraction(from, to);
        EXPECT_GT(fraction, 0.0);
        EXPECT_LT(fraction, 1.1);  // Should be close to 1 year

        // Test holiday_list accessor
        EXPECT_TRUE(default_conv.holiday_list() == nullptr);

        DATETIME_LOG_INFO("Default constructor test passed");
    }

    // Test constructor with enum only
    {
        day_count_fraction act_360_conv(day_count_fraction_enum::ACT_360);
        ::datetime::date   from = ::datetime::date(2023, 1, 1);
        ::datetime::date   to   = ::datetime::date(2023, 12, 31);

        double fraction = act_360_conv.fraction(from, to);
        EXPECT_GT(fraction, 0.0);
        EXPECT_TRUE(act_360_conv.holiday_list() == nullptr);

        DATETIME_LOG_INFO("Enum-only constructor test passed");
    }

    // Test constructor with calendar
    {
        auto               cal = util::make_ptr_const<calendar_single>();
        day_count_fraction conv_with_cal(day_count_fraction_enum::ACT_365, cal);

        EXPECT_TRUE(conv_with_cal.holiday_list() != nullptr);
        EXPECT_EQ(conv_with_cal.holiday_list(), cal);

        DATETIME_LOG_INFO("Constructor with calendar test passed");
    }
}

// Test ACT/365 convention
DATETIMETEST_VOID(DayCountConventionTest, ACT_365_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/365 day count convention...");

    day_count_fraction conv(day_count_fraction_enum::ACT_365);

    // Test exact one year
    ::datetime::date from     = ::datetime::date(2023, 1, 1);
    ::datetime::date to       = ::datetime::date(2024, 1, 1);
    double           fraction = conv.fraction(from, to);

    // Should be exactly 365/365 = 1.0 for non-leap year
    EXPECT_NEAR(fraction, 1.0, 1e-10);

    // Test leap year
    from     = ::datetime::date(2024, 1, 1);
    to       = ::datetime::date(2025, 1, 1);
    fraction = conv.fraction(from, to);

    // Should be 366/365 for leap year
    EXPECT_NEAR(fraction, 366.0 / 365.0, 1e-10);

    // Test partial year
    from     = ::datetime::date(2023, 1, 1);
    to       = ::datetime::date(2023, 7, 1);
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

    day_count_fraction conv(day_count_fraction_enum::ACT_360);

    // Test exact one year
    ::datetime::date from     = ::datetime::date(2023, 1, 1);
    ::datetime::date to       = ::datetime::date(2024, 1, 1);
    double           fraction = conv.fraction(from, to);

    // Should be 365/360 for non-leap year
    EXPECT_NEAR(fraction, 365.0 / 360.0, 1e-10);

    // Test leap year
    from     = ::datetime::date(2024, 1, 1);
    to       = ::datetime::date(2025, 1, 1);
    fraction = conv.fraction(from, to);

    // Should be 366/360 for leap year
    EXPECT_NEAR(fraction, 366.0 / 360.0, 1e-10);

    DATETIME_LOG_INFO("ACT/360 convention test passed");
}

// Test ACT/ACT convention
DATETIMETEST_VOID(DayCountConventionTest, ACT_ACT_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/ACT day count convention...");

    day_count_fraction conv(day_count_fraction_enum::ACT_ACT);

    // Test exact one year (non-leap)
    ::datetime::date from     = ::datetime::date(2023, 1, 1);
    ::datetime::date to       = ::datetime::date(2024, 1, 1);
    double           fraction = conv.fraction(from, to);

    // ACT/ACT should be close to 1.0 for one year, but may not be exactly 1.0
    EXPECT_GT(fraction, 0.99);
    EXPECT_LT(fraction, 1.01);

    // Test exact one year (leap)
    from     = ::datetime::date(2024, 1, 1);
    to       = ::datetime::date(2025, 1, 1);
    fraction = conv.fraction(from, to);

    // ACT/ACT should be close to 1.0 for one year
    EXPECT_GT(fraction, 0.99);
    EXPECT_LT(fraction, 1.01);

    // Test partial year within same year
    from     = ::datetime::date(2023, 1, 1);
    to       = ::datetime::date(2023, 7, 1);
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
        day_count_fraction conv(day_count_fraction_enum::B_30_360);

        // Test exact one year
        ::datetime::date from     = ::datetime::date(2023, 1, 1);
        ::datetime::date to       = ::datetime::date(2024, 1, 1);
        double           fraction = conv.fraction(from, to);

        // Should be exactly 360/360 = 1.0
        EXPECT_NEAR(fraction, 1.0, 1e-10);

        // Test month-end dates (31st to 31st)
        from     = ::datetime::date(2023, 1, 31);
        to       = ::datetime::date(2023, 3, 31);
        fraction = conv.fraction(from, to);

        // Should be 60/360 (30 days for Feb + 30 days for Mar)
        EXPECT_NEAR(fraction, 60.0 / 360.0, 1e-10);

        DATETIME_LOG_INFO("B_30_360 convention test passed");
    }

    // Test B_30E_360 (European basis)
    {
        day_count_fraction conv(day_count_fraction_enum::B_30E_360);

        ::datetime::date from     = ::datetime::date(2023, 1, 1);
        ::datetime::date to       = ::datetime::date(2024, 1, 1);
        double           fraction = conv.fraction(from, to);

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
    std::vector<::datetime::date> holidays = {
        ::datetime::date(2023, 7, 4),   // Independence Day
        ::datetime::date(2023, 12, 25)  // Christmas
    };
    auto cal = util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY, holidays);

    day_count_fraction conv(day_count_fraction_enum::BUS_252, cal);

    // Test that calendar is properly set
    EXPECT_TRUE(conv.holiday_list() != nullptr);
    EXPECT_EQ(conv.holiday_list(), cal);

    // Test business day calculation
    ::datetime::date from     = ::datetime::date(2023, 1, 2);  // Monday
    ::datetime::date to       = ::datetime::date(2023, 1, 6);  // Friday
    double           fraction = conv.fraction(from, to);

    // Should be 4 business days / 252
    EXPECT_NEAR(fraction, 4.0 / 252.0, 1e-10);

    // Test over weekend
    from     = ::datetime::date(2023, 1, 6);  // Friday
    to       = ::datetime::date(2023, 1, 9);  // Monday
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
        day_count_fraction conv(day_count_fraction_enum::ACT_364);
        ::datetime::date   from     = ::datetime::date(2023, 1, 1);
        ::datetime::date   to       = ::datetime::date(2024, 1, 1);
        double             fraction = conv.fraction(from, to);

        // Should be 365/364 for non-leap year
        EXPECT_NEAR(fraction, 365.0 / 364.0, 1e-10);

        DATETIME_LOG_INFO("ACT/364 convention test passed");
    }

    // Test ACT/365.25
    {
        day_count_fraction conv(day_count_fraction_enum::ACT_365_25);
        ::datetime::date   from     = ::datetime::date(2023, 1, 1);
        ::datetime::date   to       = ::datetime::date(2024, 1, 1);
        double             fraction = conv.fraction(from, to);

        // Should be 365/365.25 for non-leap year
        EXPECT_NEAR(fraction, 365.0 / 365.25, 1e-10);

        DATETIME_LOG_INFO("ACT/365.25 convention test passed");
    }

    // Test B_1_1 (always returns 1)
    {
        day_count_fraction conv(day_count_fraction_enum::B_1_1);
        ::datetime::date   from     = ::datetime::date(2023, 1, 1);
        ::datetime::date   to       = ::datetime::date(2023, 6, 1);
        double             fraction = conv.fraction(from, to);

        // Should always be 1.0
        EXPECT_NEAR(fraction, 1.0, 1e-10);

        DATETIME_LOG_INFO("B_1_1 convention test passed");
    }

    // Test B_1_2 (always returns 0.5)
    {
        day_count_fraction conv(day_count_fraction_enum::B_1_2);
        ::datetime::date   from     = ::datetime::date(2023, 1, 1);
        ::datetime::date   to       = ::datetime::date(2023, 6, 1);
        double             fraction = conv.fraction(from, to);

        // Should always be 0.5
        EXPECT_NEAR(fraction, 0.5, 1e-10);

        DATETIME_LOG_INFO("B_1_2 convention test passed");
    }
}

// Test edge cases and boundary conditions
DATETIMETEST_VOID(DayCountConventionTest, EdgeCasesAndBoundaryConditions)
{
    DATETIME_LOG_INFO("Testing edge cases and boundary conditions...");

    day_count_fraction conv(day_count_fraction_enum::ACT_365);

    // Test same date (should return 0)
    {
        ::datetime::date same_date = ::datetime::date(2023, 6, 15);
        double           fraction  = conv.fraction(same_date, same_date);
        EXPECT_NEAR(fraction, 0.0, 1e-10);

        DATETIME_LOG_INFO("Same date test passed");
    }

    // Test reverse dates (negative result)
    {
        ::datetime::date from     = ::datetime::date(2023, 12, 31);
        ::datetime::date to       = ::datetime::date(2023, 1, 1);
        double           fraction = conv.fraction(from, to);
        EXPECT_LT(fraction, 0.0);

        DATETIME_LOG_INFO("Reverse dates test passed");
    }

    // Test leap year boundary (Feb 28/29)
    {
        // Non-leap year
        ::datetime::date from     = ::datetime::date(2023, 2, 28);
        ::datetime::date to       = ::datetime::date(2023, 3, 1);
        double           fraction = conv.fraction(from, to);
        EXPECT_NEAR(fraction, 1.0 / 365.0, 1e-10);

        // Leap year
        from     = ::datetime::date(2024, 2, 28);
        to       = ::datetime::date(2024, 3, 1);
        fraction = conv.fraction(from, to);
        EXPECT_NEAR(fraction, 2.0 / 365.0, 1e-10);  // 2 days in leap year

        DATETIME_LOG_INFO("Leap year boundary test passed");
    }

    // Test month-end dates for 30/360
    {
        day_count_fraction conv_30_360(day_count_fraction_enum::B_30_360);

        // Test 31st to 31st (should be adjusted to 30th)
        ::datetime::date from     = ::datetime::date(2023, 1, 31);
        ::datetime::date to       = ::datetime::date(2023, 3, 31);
        double           fraction = conv_30_360.fraction(from, to);

        // Should be 60 days (30 for Feb + 30 for Mar) / 360
        EXPECT_NEAR(fraction, 60.0 / 360.0, 1e-10);

        DATETIME_LOG_INFO("Month-end adjustment test passed");
    }
}

// Test ACT/29 convention (special leap year handling)
DATETIMETEST_VOID(DayCountConventionTest, ACT_29_Convention)
{
    DATETIME_LOG_INFO("Testing ACT/29 day count convention...");

    day_count_fraction conv(day_count_fraction_enum::ACT_29);

    // Test non-leap year
    {
        ::datetime::date from     = ::datetime::date(2023, 1, 1);
        ::datetime::date to       = ::datetime::date(2023, 12, 31);
        double           fraction = conv.fraction(from, to);

        // Should use 365 as denominator for non-leap year
        double expected = 364.0 / 365.0;  // 364 days between Jan 1 and Dec 31
        EXPECT_NEAR(fraction, expected, 1e-10);

        DATETIME_LOG_INFO("ACT/29 non-leap year test passed");
    }

    // Test leap year with Feb 29 included
    {
        ::datetime::date from     = ::datetime::date(2024, 2, 1);
        ::datetime::date to       = ::datetime::date(2024, 3, 1);
        double           fraction = conv.fraction(from, to);

        // Should use 366 as denominator when Feb 29 is included
        double expected = 29.0 / 366.0;  // 29 days in February 2024
        EXPECT_NEAR(fraction, expected, 1e-10);

        DATETIME_LOG_INFO("ACT/29 leap year test passed");
    }
}

// Test serialization functionality
DATETIMETEST_VOID(DayCountConventionTest, SerializationTests)
{
#if 0   // Serialization not available in this build
    DATETIME_LOG_INFO("Testing day_count_fraction serialization...");

    // Test serialization without calendar
    {
        auto original =
            util::make_ptr_mutable<day_count_fraction>(day_count_fraction_enum::ACT_365);

        // Test JSON serialization
        auto json_deserialized =
            tester_helper::json_round_trip(original, "day_count_fraction_act365.json");

        // Test binary serialization
        auto binary_deserialized =
            tester_helper::binary_round_trip(original, "day_count_fraction_act365.bin");

        // Test functionality after deserialization
        ::datetime::date from = ::datetime::date(2023, 1, 1);
        ::datetime::date to   = ::datetime::date(2023, 12, 31);

        EXPECT_NEAR(original->fraction(from, to), json_deserialized->fraction(from, to), 1e-10);
        EXPECT_NEAR(original->fraction(from, to), binary_deserialized->fraction(from, to), 1e-10);

        DATETIME_LOG_INFO("Serialization without calendar test passed");
    }

    // Test serialization with calendar
    {
        std::vector<::datetime::date> holidays = {::datetime::date(2023, 7, 4)};
        auto cal = util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY, holidays);

        auto original =
            util::make_ptr_mutable<day_count_fraction>(day_count_fraction_enum::BUS_252, cal);

        // Test JSON serialization
        auto json_deserialized =
            tester_helper::json_round_trip(original, "day_count_fraction_bus252.json");

        // Test binary serialization
        auto binary_deserialized =
            tester_helper::binary_round_trip(original, "day_count_fraction_bus252.bin");

        // Test functionality after deserialization
        ::datetime::date from = ::datetime::date(2023, 1, 2);  // Monday
        ::datetime::date to   = ::datetime::date(2023, 1, 6);  // Friday

        EXPECT_NEAR(original->fraction(from, to), json_deserialized->fraction(from, to), 1e-10);
        EXPECT_NEAR(original->fraction(from, to), binary_deserialized->fraction(from, to), 1e-10);

        // Test that calendar is preserved
        EXPECT_TRUE(json_deserialized->holiday_list() != nullptr);
        EXPECT_TRUE(binary_deserialized->holiday_list() != nullptr);

        DATETIME_LOG_INFO("Serialization with calendar test passed");
    }

    // Test serialization of different convention types
    {
        std::vector<day_count_fraction_enum> conventions = {
            day_count_fraction_enum::ACT_360,
            day_count_fraction_enum::ACT_ACT,
            day_count_fraction_enum::B_30_360,
            day_count_fraction_enum::B_30E_360,
            day_count_fraction_enum::ACT_364,
            day_count_fraction_enum::B_1_1};

        for (auto conv_type : conventions)
        {
            auto original = util::make_ptr_mutable<day_count_fraction>(conv_type);

            std::string json_filename =
                "day_count_fraction_" + std::to_string(static_cast<int>(conv_type)) + ".json";
            std::string bin_filename =
                "day_count_fraction_" + std::to_string(static_cast<int>(conv_type)) + ".bin";

            auto json_deserialized   = tester_helper::json_round_trip(original, json_filename);
            auto binary_deserialized = tester_helper::binary_round_trip(original, bin_filename);

            // Test basic functionality
            ::datetime::date from = ::datetime::date(2023, 1, 1);
            ::datetime::date to   = ::datetime::date(2023, 6, 1);

            EXPECT_NEAR(original->fraction(from, to), json_deserialized->fraction(from, to), 1e-10);
            EXPECT_NEAR(
                original->fraction(from, to), binary_deserialized->fraction(from, to), 1e-10);
        }

        DATETIME_LOG_INFO("Multiple convention types serialization test passed");
    }
#endif  // Serialization not available
}

// ============================================================================
// EXACT-VALUE REGRESSION TESTS (ISDA 2006 reference values)
// Tests that previously failed or gave loose bounds have precise expected values.
// ============================================================================

DATETIMETEST_VOID(DayCountConventionTest, ExactValueRegressionTests)
{
    // Helper: build a datetime from y/m/d
    auto D   = [](int y, int m, int d) { return ::datetime::date(y, m, d); };
    auto dcc = [](day_count_fraction_enum e) { return day_count_fraction(e); };

    // --- ACT/ACT ISDA (ISDA 2006 §4.16(b)) ---
    // 2024-01-01 → 2024-07-01: 182 days in leap year 366 → 182/366
    EXPECT_NEAR(dcc(day_count_fraction_enum::ACT_ACT).fraction(D(2024, 1, 1), D(2024, 7, 1)),
        182.0 / 366.0,
        1e-10)
        << "ACT/ACT ISDA 2024 H1: must use 366-day year for leap year";

    // 2023-01-01 → 2023-07-01: 181 days in non-leap year 365 → 181/365
    EXPECT_NEAR(dcc(day_count_fraction_enum::ACT_ACT).fraction(D(2023, 1, 1), D(2023, 7, 1)),
        181.0 / 365.0,
        1e-10)
        << "ACT/ACT ISDA 2023 H1: must use 365-day year for non-leap year";

    // ISDA reference example (§4.16(b)):
    // 2003-11-01 → 2004-05-01: 61/365 + 121/366
    EXPECT_NEAR(dcc(day_count_fraction_enum::ACT_ACT).fraction(D(2003, 11, 1), D(2004, 5, 1)),
        61.0 / 365.0 + 121.0 / 366.0,
        1e-10)
        << "ACT/ACT ISDA cross-year with leap year";

    // Reversed dates must return the negation
    EXPECT_NEAR(dcc(day_count_fraction_enum::ACT_ACT).fraction(D(2024, 7, 1), D(2024, 1, 1)),
        -(182.0 / 366.0),
        1e-10)
        << "ACT/ACT reversed must return negative fraction";

    // --- NL/365 (No-Leap): Feb-29 not counted ---
    // 2024-02-01 → 2024-03-01: 29 calendar days, minus 1 (Feb-29) = 28 days / 365
    EXPECT_NEAR(dcc(day_count_fraction_enum::NL_365).fraction(D(2024, 2, 1), D(2024, 3, 1)),
        28.0 / 365.0,
        1e-10)
        << "NL/365: Feb-29 must not be counted";

    // 2023-02-01 → 2023-03-01: 28 calendar days, no Feb-29 → 28/365
    EXPECT_NEAR(dcc(day_count_fraction_enum::NL_365).fraction(D(2023, 2, 1), D(2023, 3, 1)),
        28.0 / 365.0,
        1e-10)
        << "NL/365: non-leap year must give same result as leap year";

    // --- ACT/365A: denominator 366 when Feb-29 is in the period ---
    // 2024-01-01 → 2024-04-01: 91 days, contains Feb-29 → 91/366
    EXPECT_NEAR(dcc(day_count_fraction_enum::ACT_365_A).fraction(D(2024, 1, 1), D(2024, 4, 1)),
        91.0 / 366.0,
        1e-10)
        << "ACT/365A: must use 366 when Feb-29 falls in the period";

    // 2024-03-01 → 2024-04-01: 31 days, Feb-29 not in period → 31/365
    EXPECT_NEAR(dcc(day_count_fraction_enum::ACT_365_A).fraction(D(2024, 3, 1), D(2024, 4, 1)),
        31.0 / 365.0,
        1e-10)
        << "ACT/365A: must use 365 when Feb-29 is not in the period";

    // --- add_tenor month-end clamping ---
    // Jan-31 + 1M = Feb-29 (not Mar-01/02)
    EXPECT_EQ(D(2024, 1, 31) + tenor(1, tenor_unit_enum::MONTH), D(2024, 2, 29))
        << "Jan-31 + 1M must clamp to Feb-29 in a leap year";

    // Jan-31 + 1M in non-leap year = Feb-28
    EXPECT_EQ(D(2023, 1, 31) + tenor(1, tenor_unit_enum::MONTH), D(2023, 2, 28))
        << "Jan-31 + 1M must clamp to Feb-28 in a non-leap year";

    // Mar-31 - 1M = Feb-29
    EXPECT_EQ(D(2024, 3, 31) - tenor(1, tenor_unit_enum::MONTH), D(2024, 2, 29))
        << "Mar-31 - 1M must clamp to Feb-29 in a leap year";

    // Feb-29 + 1Y = Feb-28 (non-leap target)
    EXPECT_EQ(D(2024, 2, 29) + tenor(1, tenor_unit_enum::YEAR), D(2025, 2, 28))
        << "Feb-29 + 1Y must clamp to Feb-28 in non-leap target year";

    // Jan-31 + 2M = Mar-31 (anchor-based: not stepping from Feb-29 to get Mar-29)
    EXPECT_EQ(D(2024, 1, 31) + tenor(2, tenor_unit_enum::MONTH), D(2024, 3, 31))
        << "Jan-31 + 2M must be Mar-31 (anchor-based)";

    // --- number_of_business_days: [a,b) convention (Strata daysBetween) ---
    {
        calendar_single w(weekend_enum::SATURDAY_SUNDAY, {});
        // Wed 2024-08-21 → Mon 2024-08-26: Wed, Thu, Fri = 3 (Sat, Sun excluded; Mon excluded)
        EXPECT_EQ(w.number_of_business_days(D(2024, 8, 21), D(2024, 8, 26)), 3)
            << "Wed→Mon: Wed, Thu, Fri = 3 business days";
        // Wed → Fri: Wed, Thu = 2
        EXPECT_EQ(w.number_of_business_days(D(2024, 8, 21), D(2024, 8, 23)), 2);
        // Sat → Mon: Sat, Sun are weekend; Mon is excluded = 0
        EXPECT_EQ(w.number_of_business_days(D(2024, 8, 24), D(2024, 8, 26)), 0);
        // Fri → Sat: the Friday start counts = 1 (QuantLib Business252 agrees)
        EXPECT_EQ(w.number_of_business_days(D(2024, 8, 23), D(2024, 8, 24)), 1);
        // Mon → Mon (1 week): 5 business days
        EXPECT_EQ(w.number_of_business_days(D(2024, 8, 19), D(2024, 8, 26)), 5);
        // Negation symmetry
        EXPECT_EQ(w.number_of_business_days(D(2024, 8, 26), D(2024, 8, 19)), -5);
    }
}

// Main test function that runs all day count convention tests
DATETIMETEST(Util, DayCountConvention)
{
    START_LOG_TO_FILE_NAME(day_count_fraction);

    DATETIME_LOG_INFO("Starting comprehensive day_count_fraction tests...");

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

    // Exact-value regression tests (ISDA reference values)
    DATETIMETEST_CALL(DayCountConventionTest, ExactValueRegressionTests)

    // Serialization tests
    // DATETIMETEST_CALL(DayCountConventionTest, SerializationTests)  // Serialization not available

    DATETIME_LOG_INFO("All day_count_fraction tests completed successfully!");

    END_LOG_TO_FILE_NAME(day_count_fraction);
    END_TEST();
}

static void grouped_case_DayCountConvention_Bus252CountsStartNotEnd()
{
    // [start, end), as Strata Bus/252 and QuantLib Business252.
    const auto weekends = util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
    const day_count_fraction bus(day_count_fraction_enum::BUS_252, weekends);
    EXPECT_DOUBLE_EQ(bus.fraction(date(2024, 8, 23), date(2024, 8, 24)), 1.0 / 252.0);  // Fri→Sat
    EXPECT_DOUBLE_EQ(bus.fraction(date(2024, 8, 24), date(2024, 8, 26)), 0.0);          // Sat→Mon
}

static void grouped_case_DayCountConvention_ThirtyU360AppliesFebruaryRule()
{
    // Strata THIRTY_U_360 (two-arg yearFraction, end-of-month convention true).
    const day_count_fraction u(day_count_fraction_enum::B_30U_360);
    const day_count_fraction bond(day_count_fraction_enum::B_30_360);

    // Last day of February start: d1 = 30, then d2 = 31 → 30.
    EXPECT_DOUBLE_EQ(u.fraction(date(2024, 2, 29), date(2024, 3, 31)), 30.0 / 360.0);
    EXPECT_DOUBLE_EQ(bond.fraction(date(2024, 2, 29), date(2024, 3, 31)), 32.0 / 360.0);
    EXPECT_DOUBLE_EQ(u.fraction(date(2023, 2, 28), date(2023, 3, 31)), 30.0 / 360.0);

    // Both last day of February: d1 = d2 = 30.
    EXPECT_DOUBLE_EQ(u.fraction(date(2023, 2, 28), date(2024, 2, 29)), 1.0);
    EXPECT_DOUBLE_EQ(bond.fraction(date(2023, 2, 28), date(2024, 2, 29)), 361.0 / 360.0);

    // End on the last day of February alone: no adjustment.
    EXPECT_DOUBLE_EQ(u.fraction(date(2024, 1, 31), date(2024, 2, 29)), 29.0 / 360.0);

    // Away from February, identical to Bond Basis.
    EXPECT_DOUBLE_EQ(u.fraction(date(2024, 1, 31), date(2024, 3, 31)), 60.0 / 360.0);
    EXPECT_DOUBLE_EQ(u.fraction(date(2024, 1, 15), date(2024, 7, 31)),
        bond.fraction(date(2024, 1, 15), date(2024, 7, 31)));
}

static void grouped_case_DayCountConvention_ThirtyE360IsdaAppliesFebruaryRule()
{
    // §4.16(f): last day of February is treated as 30 on both endpoints,
    // unconditionally. Plain 30E/360 (§4.16(e)) has no such rule.
    const day_count_fraction e360_isda(day_count_fraction_enum::B_30E_360_ISDA);
    const day_count_fraction e360(day_count_fraction_enum::B_30E_360);

    // start = last day of Feb (non-leap): d1 → 30 under ISDA, stays 28 under plain.
    // end = 2023-03-31: d2=31 → 30 under both.
    // ISDA: (30-30) + 1*30 = 30  → 30/360
    // plain: (30-28) + 1*30 = 32  → 32/360
    EXPECT_DOUBLE_EQ(e360_isda.fraction(date(2023, 2, 28), date(2023, 3, 31)), 30.0 / 360.0);
    EXPECT_DOUBLE_EQ(e360.fraction(date(2023, 2, 28), date(2023, 3, 31)), 32.0 / 360.0);

    // start = last day of Feb (leap year, Feb-29): d1 → 30 under ISDA, stays 29 plain.
    // end = 2024-03-31: d2=31 → 30 under both.
    // ISDA: (30-30) + 1*30 = 30  → 30/360
    // plain: (30-29) + 1*30 = 31  → 31/360
    EXPECT_DOUBLE_EQ(e360_isda.fraction(date(2024, 2, 29), date(2024, 3, 31)), 30.0 / 360.0);
    EXPECT_DOUBLE_EQ(e360.fraction(date(2024, 2, 29), date(2024, 3, 31)), 31.0 / 360.0);

    // end = last day of Feb: d2 → 30 under ISDA, stays 28 under plain.
    // start = 2023-01-15 (d1=15, neither 31 nor last-of-Feb).
    // ISDA: (30-15) + 1*30 = 45  → 45/360
    // plain: (28-15) + 1*30 = 43  → 43/360
    EXPECT_DOUBLE_EQ(e360_isda.fraction(date(2023, 1, 15), date(2023, 2, 28)), 45.0 / 360.0);
    EXPECT_DOUBLE_EQ(e360.fraction(date(2023, 1, 15), date(2023, 2, 28)), 43.0 / 360.0);

    // Away from February both conventions agree.
    EXPECT_DOUBLE_EQ(e360_isda.fraction(date(2023, 1, 31), date(2023, 3, 31)),
        e360.fraction(date(2023, 1, 31), date(2023, 3, 31)));
}

static void grouped_case_DayCountConvention_Act29IsAntisymmetric()
{
    const day_count_fraction act29(day_count_fraction_enum::ACT_29);
    for (const auto& [a, b] : {std::pair{date(2024, 1, 15), date(2024, 6, 15)},
             std::pair{date(2023, 11, 1), date(2024, 3, 1)},
             std::pair{date(2024, 2, 29), date(2025, 2, 28)},
             std::pair{date(2023, 3, 1), date(2023, 9, 1)}})
    {
        EXPECT_DOUBLE_EQ(act29.fraction(b, a), -act29.fraction(a, b))
            << a.to_string() << " / " << b.to_string();
    }
}

static void grouped_case_DayCountConvention_ActActAfbExactValues()
{
    auto                     D = [](int y, int m, int d) { return date(y, m, d); };
    const day_count_fraction afb(day_count_fraction_enum::ACT_ACT_AFB);
    const day_count_fraction isda(day_count_fraction_enum::ACT_ACT);

    // Within non-leap year: same as ISDA (whole period in 2023, no Feb-29).
    EXPECT_NEAR(afb.fraction(D(2023, 1, 1), D(2023, 7, 1)), 181.0 / 365.0, 1e-10);
    EXPECT_NEAR(afb.fraction(D(2023, 1, 1), D(2023, 7, 1)),
        isda.fraction(D(2023, 1, 1), D(2023, 7, 1)),
        1e-10);

    // Period containing Feb-29, all within 2024: same result.
    // AFB: the stub [2024-01-01, 2024-07-01) includes February 29.
    EXPECT_NEAR(afb.fraction(D(2024, 1, 1), D(2024, 7, 1)), 182.0 / 366.0, 1e-10);
    EXPECT_NEAR(afb.fraction(D(2024, 1, 1), D(2024, 7, 1)),
        isda.fraction(D(2024, 1, 1), D(2024, 7, 1)),
        1e-10);

    // The divergence case: 2003-02-28 → 2004-02-29 (366 days, contains Feb-29).
    // AFB: rolling the original end back one year reaches start, so one whole year.
    // ISDA: 307/365 + 59/366 > 1.0.
    EXPECT_DOUBLE_EQ(afb.fraction(D(2003, 2, 28), D(2004, 2, 29)), 1.0);
    EXPECT_NEAR(isda.fraction(D(2003, 2, 28), D(2004, 2, 29)), 307.0 / 365.0 + 59.0 / 366.0, 1e-10);
    EXPECT_GT(isda.fraction(D(2003, 2, 28), D(2004, 2, 29)), 1.0);

    // Antisymmetric.
    EXPECT_DOUBLE_EQ(afb.fraction(D(2004, 2, 29), D(2003, 2, 28)),
        -afb.fraction(D(2003, 2, 28), D(2004, 2, 29)));

    // Same date → 0.
    EXPECT_DOUBLE_EQ(afb.fraction(D(2024, 3, 15), D(2024, 3, 15)), 0.0);

    // Multi-year: 2003-11-01 → 2005-11-01.
    // Two whole years are anchored to the original end date.
    EXPECT_NEAR(afb.fraction(D(2003, 11, 1), D(2005, 11, 1)), 2.0, 1e-10);

    // The AFB stub includes its start and excludes its end, including leap days.
    EXPECT_DOUBLE_EQ(afb.fraction(D(2024, 2, 28), D(2024, 2, 29)), 1.0 / 365.0);
    EXPECT_DOUBLE_EQ(afb.fraction(D(2024, 2, 29), D(2024, 3, 1)), 1.0 / 366.0);
    EXPECT_DOUBLE_EQ(afb.fraction(D(2024, 3, 1), D(2024, 2, 29)), -1.0 / 366.0);

    // Every anniversary is derived from the original end date. Repeatedly
    // subtracting one year would lose February 29 at the first non-leap year.
    EXPECT_DOUBLE_EQ(afb.fraction(D(2004, 2, 29), D(2008, 2, 29)), 4.0);
    // The one-day stub ends on February 29, so that leap day is excluded.
    EXPECT_DOUBLE_EQ(afb.fraction(D(2004, 2, 28), D(2008, 2, 29)), 4.0 + 1.0 / 365.0);
    EXPECT_DOUBLE_EQ(afb.fraction(D(2004, 2, 29), D(2005, 2, 28)), 365.0 / 366.0);
}

static void grouped_case_DayCountConvention_ActActYearExactValues()
{
    const day_count_fraction act_year(day_count_fraction_enum::ACT_ACT_YEAR);
    const day_count_fraction afb(day_count_fraction_enum::ACT_ACT_AFB);
    struct test_case
    {
        date   start_;
        date   end_;
        double expected_;
    };
    const test_case cases[] = {
        {date(2016, 1, 10), date(2016, 1, 20), 10.0 / 366.0},
        {date(2003, 2, 28), date(2004, 2, 29), 1.0 + 1.0 / 366.0},
        {date(2004, 2, 29), date(2005, 2, 28), 1.0},
        {date(2004, 2, 29), date(2008, 2, 28), 4.0},
        {date(2004, 2, 29), date(2008, 2, 29), 4.0},
        // After the leap anniversary, the denominator starts on February 29.
        {date(2004, 2, 29), date(2008, 3, 1), 4.0 + 1.0 / 365.0},
        {date(2004, 2, 29), date(2004, 2, 29), 0.0},
        {date(2023, 6, 15), date(2023, 6, 15), 0.0},
    };
    for (const auto& row : cases)
    {
        SCOPED_TRACE(row.start_.to_string() + " / " + row.end_.to_string());
        EXPECT_DOUBLE_EQ(act_year.fraction(row.start_, row.end_), row.expected_);
        EXPECT_DOUBLE_EQ(act_year.fraction(row.end_, row.start_), -row.expected_);
        EXPECT_DOUBLE_EQ(
            act_year.fraction(row.start_, row.end_, day_count_context{}), row.expected_);
    }
    EXPECT_DOUBLE_EQ(afb.fraction(date(2003, 2, 28), date(2004, 2, 29)), 1.0);
    EXPECT_EQ(from_string("Act/Act Year"), day_count_fraction_enum::ACT_ACT_YEAR);
    EXPECT_EQ(to_string(day_count_fraction_enum::ACT_ACT_YEAR), "Act/Act Year");
}

// ============================================================================
// from_string tests (FpML strings → day_count_fraction_enum)
//
// Not covered (no FpML representation): FIXED_360, ACT_29, ACT_3656, ACT_1230D.
// ============================================================================

static void grouped_case_DayCountConventionFromString_FpMLCanonicalNames()
{
    EXPECT_EQ(from_string("ACT/360"), day_count_fraction_enum::ACT_360);
    EXPECT_EQ(from_string("ACT/365.FIXED"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("ACT/ACT.ISDA"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("ACT/ACT.AFB"), day_count_fraction_enum::ACT_ACT_AFB);
    EXPECT_EQ(from_string("ACT/ACT.ICMA"), day_count_fraction_enum::ACT_ACT_ICMA);
    EXPECT_EQ(from_string("ACT/ACT.ISMA"), day_count_fraction_enum::ACT_ACT_ICMA);
    EXPECT_EQ(from_string("30/360"), day_count_fraction_enum::B_30_360);
    EXPECT_EQ(from_string("30E/360"), day_count_fraction_enum::B_30E_360);
    EXPECT_EQ(from_string("30E/360.ISDA"), day_count_fraction_enum::B_30E_360_ISDA);
    EXPECT_EQ(from_string("30E+/360"), day_count_fraction_enum::B_30G_360);
    EXPECT_EQ(from_string("BUS/252"), day_count_fraction_enum::BUS_252);
    EXPECT_EQ(from_string("ACT/365L"), day_count_fraction_enum::ACT_365L);
    EXPECT_EQ(from_string("1/1"), day_count_fraction_enum::B_1_1);
}

static void grouped_case_DayCountConventionFromString_GsQuantCamelCase()
{
    EXPECT_EQ(from_string("Actual360"), day_count_fraction_enum::ACT_360);
    EXPECT_EQ(from_string("Act360"), day_count_fraction_enum::ACT_360);
    EXPECT_EQ(from_string("Actual365Fixed"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("Act365f"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("ActualActual"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("ActualActualISDA"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("ActActISDA"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("ActualActualAFB"), day_count_fraction_enum::ACT_ACT_AFB);
    EXPECT_EQ(from_string("ActualActualICMA"), day_count_fraction_enum::ACT_ACT_ICMA);
    EXPECT_EQ(from_string("ActActICMA"), day_count_fraction_enum::ACT_ACT_ICMA);
    EXPECT_EQ(from_string("Thirty360"), day_count_fraction_enum::B_30_360);
    EXPECT_EQ(from_string("ThirtyE360"), day_count_fraction_enum::B_30E_360);
    EXPECT_EQ(from_string("ThirtyE360ISDA"), day_count_fraction_enum::B_30E_360_ISDA);
    EXPECT_EQ(from_string("ThirtyEPlus360"), day_count_fraction_enum::B_30G_360);
    EXPECT_EQ(from_string("ThirtyU360"), day_count_fraction_enum::B_30U_360);
    EXPECT_EQ(from_string("Business252"), day_count_fraction_enum::BUS_252);
}

static void grouped_case_DayCountConventionFromString_StrataAndAliases()
{
    EXPECT_EQ(from_string("ACT/365F"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("ACT/365"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("ACT/ACT ISDA"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("ACT/ACT"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("ACT/ACT ICMA"), day_count_fraction_enum::ACT_ACT_ICMA);
    EXPECT_EQ(from_string("30/360 ISDA"), day_count_fraction_enum::B_30_360);
    EXPECT_EQ(from_string("30/360 US"), day_count_fraction_enum::B_30_360_1);
    EXPECT_EQ(from_string("30U/360"), day_count_fraction_enum::B_30U_360_NOEOM);
    EXPECT_EQ(from_string("30U/360 EOM"), day_count_fraction_enum::B_30U_360);
    EXPECT_EQ(from_string("NL/365"), day_count_fraction_enum::NL_365);
    EXPECT_EQ(from_string("NL/360"), day_count_fraction_enum::NL_360);
    EXPECT_EQ(from_string("ACT/365A"), day_count_fraction_enum::ACT_365_A);
    EXPECT_EQ(from_string("ACT/364"), day_count_fraction_enum::ACT_364);
    EXPECT_EQ(from_string("ACT/365.25"), day_count_fraction_enum::ACT_365_25);
    EXPECT_EQ(from_string("1/2"), day_count_fraction_enum::B_1_2);
    EXPECT_EQ(from_string("1/4"), day_count_fraction_enum::B_1_4);
}

static void grouped_case_DayCountConventionFromString_NonFpMLNames()
{
    EXPECT_EQ(from_string("Fixed360"), day_count_fraction_enum::FIXED_360);
    EXPECT_EQ(from_string("Actual29"), day_count_fraction_enum::ACT_29);
    EXPECT_EQ(from_string("ACT/365.6"), day_count_fraction_enum::ACT_3656);
    EXPECT_EQ(from_string("Actual3656"), day_count_fraction_enum::ACT_3656);
    EXPECT_EQ(from_string("ACT/1230D"), day_count_fraction_enum::ACT_1230D);
}

static void grouped_case_DayCountConventionFromString_UnknownStringThrows()
{
    EXPECT_THROW((void)from_string(""), std::invalid_argument);
    EXPECT_THROW((void)from_string("ACT/252"), std::invalid_argument);
    EXPECT_THROW((void)from_string("actual365fixed"), std::invalid_argument);  // case-sensitive
    EXPECT_THROW((void)from_string("30/360EOM"), std::invalid_argument);
}

static void grouped_case_DayCountConventionToString_RoundTrip()
{
    // Every non-INVALID enum value must satisfy from_string(to_string(e)) == e.
    const day_count_fraction_enum values[] = {
        day_count_fraction_enum::ACT_360,
        day_count_fraction_enum::ACT_365,
        day_count_fraction_enum::ACT_ACT,
        day_count_fraction_enum::B_30_360,
        day_count_fraction_enum::B_30E_360,
        day_count_fraction_enum::B_30G_360,
        day_count_fraction_enum::B_30U_360,
        day_count_fraction_enum::B_30_360_1,
        day_count_fraction_enum::ISMA,
        day_count_fraction_enum::ACT_ACT_ICMA,
        day_count_fraction_enum::BUS_252,
        day_count_fraction_enum::NL_365,
        day_count_fraction_enum::ACT_365_A,
        day_count_fraction_enum::ACT_364,
        day_count_fraction_enum::ACT_365_25,
        day_count_fraction_enum::B_1_1,
        day_count_fraction_enum::B_1_2,
        day_count_fraction_enum::B_1_4,
        day_count_fraction_enum::FIXED_360,
        day_count_fraction_enum::ACT_29,
        day_count_fraction_enum::ACT_3656,
        day_count_fraction_enum::ACT_1230D,
        day_count_fraction_enum::ACT_ACT_AFB,
        day_count_fraction_enum::ACT_ACT_YEAR,
        day_count_fraction_enum::B_30E_360_ISDA,
        day_count_fraction_enum::ACT_365L,
        day_count_fraction_enum::B_30U_360_NOEOM,
        day_count_fraction_enum::NL_360,
    };
    for (auto e : values)
    {
        EXPECT_EQ(from_string(to_string(e)), e)
            << "round-trip failed for value " << static_cast<int>(e);
    }
}

static void grouped_case_DayCountConventionToString_InvalidThrows()
{
    EXPECT_THROW((void)to_string(day_count_fraction_enum::INVALID), std::invalid_argument);
}

// ============================================================================
// ACT/365L (FpML §4.16(i)): denominator 366 when end-date's year is a leap year.
// ============================================================================

static void grouped_case_DayCountConvention_Act365LEndYearLeapRule()
{
    auto                     D = [](int y, int m, int d) { return date(y, m, d); };
    const day_count_fraction l(day_count_fraction_enum::ACT_365L);

    // End year 2023 (non-leap): denom = 365.
    // 2023-01-01 → 2023-07-01: 181 days / 365
    EXPECT_NEAR(l.fraction(D(2023, 1, 1), D(2023, 7, 1)), 181.0 / 365.0, 1e-10)
        << "ACT/365L: non-leap end year must use 365";

    // End year 2024 (leap): denom = 366.
    // 2024-01-01 → 2024-07-01: 182 days / 366
    EXPECT_NEAR(l.fraction(D(2024, 1, 1), D(2024, 7, 1)), 182.0 / 366.0, 1e-10)
        << "ACT/365L: leap end year must use 366";

    // Key distinction from ACT/365A:
    // 2024-03-01 → 2024-04-01 (31 days, no Feb-29 in period, end year is leap).
    // ACT/365L: end year 2024 is leap → 31/366.
    // ACT/365A: no Feb-29 in period    → 31/365.
    const day_count_fraction a(day_count_fraction_enum::ACT_365_A);
    EXPECT_NEAR(l.fraction(D(2024, 3, 1), D(2024, 4, 1)), 31.0 / 366.0, 1e-10)
        << "ACT/365L vs ACT/365A: post-Feb period in leap year";
    EXPECT_NEAR(a.fraction(D(2024, 3, 1), D(2024, 4, 1)), 31.0 / 365.0, 1e-10)
        << "ACT/365A: no Feb-29 in period uses 365 regardless of year";

    // Cross-year period ending in a leap year: 2023-11-01 → 2024-05-01 (182 days).
    EXPECT_NEAR(l.fraction(D(2023, 11, 1), D(2024, 5, 1)), 182.0 / 366.0, 1e-10)
        << "ACT/365L: cross-year ending in leap year uses 366";

    // Reversed: same magnitude, opposite sign.
    EXPECT_NEAR(l.fraction(D(2024, 7, 1), D(2024, 1, 1)), -(182.0 / 366.0), 1e-10)
        << "ACT/365L reversed: for reversed period use start date (which was the end)";
}

static void grouped_case_DayCountConventionFromString_Act365LRouting()
{
    EXPECT_EQ(from_string("ACT/365L"), day_count_fraction_enum::ACT_365L);
    EXPECT_EQ(to_string(day_count_fraction_enum::ACT_365L), "ACT/365L");
}

// ============================================================================
// 30U/360 split: no-EOM (B_30U_360_NOEOM) vs EOM (B_30U_360).
// ============================================================================

static void grouped_case_DayCountConvention_ThirtyU360SplitNoEomAndEom()
{
    const day_count_fraction noeom(day_count_fraction_enum::B_30U_360_NOEOM);
    const day_count_fraction eom(day_count_fraction_enum::B_30U_360);
    const day_count_fraction bond(day_count_fraction_enum::B_30_360);

    // Away from February: all three agree.
    EXPECT_DOUBLE_EQ(noeom.fraction(date(2024, 1, 31), date(2024, 3, 31)),
        bond.fraction(date(2024, 1, 31), date(2024, 3, 31)));
    EXPECT_DOUBLE_EQ(eom.fraction(date(2024, 1, 31), date(2024, 3, 31)),
        bond.fraction(date(2024, 1, 31), date(2024, 3, 31)));

    // Last day of February start: EOM adjusts d1→30, no-EOM and bond do not.
    // end = 2024-03-31: d2=31 → 30 (US rule, d1 was already 30 for EOM).
    // EOM:   d1=30, d2=30 → (30-30) + 1*30 = 30  → 30/360
    // no-EOM and bond: d1=29 (Feb-29), d2=31 → d1<30 so d2 stays 31 → (31-29)+30=32 → 32/360
    EXPECT_DOUBLE_EQ(eom.fraction(date(2024, 2, 29), date(2024, 3, 31)), 30.0 / 360.0);
    EXPECT_DOUBLE_EQ(noeom.fraction(date(2024, 2, 29), date(2024, 3, 31)), 32.0 / 360.0);
    EXPECT_DOUBLE_EQ(bond.fraction(date(2024, 2, 29), date(2024, 3, 31)), 32.0 / 360.0);

    // Both endpoints last day of February: EOM → d1=d2=30, noeom/bond: d1=28,d2=29 → different.
    EXPECT_DOUBLE_EQ(eom.fraction(date(2023, 2, 28), date(2024, 2, 29)), 1.0);
    EXPECT_DOUBLE_EQ(noeom.fraction(date(2023, 2, 28), date(2024, 2, 29)),
        bond.fraction(date(2023, 2, 28), date(2024, 2, 29)));
}

static void grouped_case_DayCountConventionFromString_ThirtyU360SplitStrings()
{
    EXPECT_EQ(from_string("30U/360"), day_count_fraction_enum::B_30U_360_NOEOM);
    EXPECT_EQ(from_string("30U/360 EOM"), day_count_fraction_enum::B_30U_360);
    EXPECT_EQ(to_string(day_count_fraction_enum::B_30U_360), "30U/360 EOM");
    EXPECT_EQ(to_string(day_count_fraction_enum::B_30U_360_NOEOM), "30U/360");
}

// ============================================================================
// NL/360: actual days minus Feb-29, denominator 360.
// ============================================================================

static void grouped_case_DayCountConvention_NL360ExactValues()
{
    auto                     D = [](int y, int m, int d) { return date(y, m, d); };
    const day_count_fraction nl360(day_count_fraction_enum::NL_360);
    const day_count_fraction nl365(day_count_fraction_enum::NL_365);

    // 2024-02-01 → 2024-03-01: 29 actual days, minus 1 (Feb-29) = 28 days / 360.
    EXPECT_NEAR(nl360.fraction(D(2024, 2, 1), D(2024, 3, 1)), 28.0 / 360.0, 1e-10)
        << "NL/360: Feb-29 excluded, denominator 360";

    // 2023-02-01 → 2023-03-01: 28 actual days, no Feb-29 = 28 days / 360.
    EXPECT_NEAR(nl360.fraction(D(2023, 2, 1), D(2023, 3, 1)), 28.0 / 360.0, 1e-10)
        << "NL/360: non-leap year same numerator as leap year";

    // NL/365 and NL/360 have the same numerator, different denominator.
    const double num = 28.0;
    EXPECT_NEAR(nl365.fraction(D(2024, 2, 1), D(2024, 3, 1)), num / 365.0, 1e-10);
    EXPECT_NEAR(nl360.fraction(D(2024, 2, 1), D(2024, 3, 1)), num / 360.0, 1e-10);

    // Away from Feb-29 the numerator is just actual days.
    EXPECT_NEAR(nl360.fraction(D(2024, 3, 1), D(2024, 4, 1)), 31.0 / 360.0, 1e-10);
}

// ============================================================================
// Mixed-case aliases (Priority 3).
// ============================================================================

static void grouped_case_DayCountConventionFromString_MixedCaseAliases()
{
    EXPECT_EQ(from_string("Act/360"), day_count_fraction_enum::ACT_360);
    EXPECT_EQ(from_string("Act/365F"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("Act/365 Fixed"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("ACT/365 (Fixed)"), day_count_fraction_enum::ACT_365);
    EXPECT_EQ(from_string("Act/Act ISDA"), day_count_fraction_enum::ACT_ACT);
    EXPECT_EQ(from_string("Act/Act"), day_count_fraction_enum::ACT_ACT);
}

// ============================================================================
// Priority-4 exact-value tests: B_30G_360, FIXED_360, ACT_3656, B_1_4.
// ============================================================================

static void grouped_case_DayCountConvention_ThirtyGPlus360ExactValues()
{
    // 30E+/360: d2=31 → d2=1, m2++; February endpoints are unchanged.
    auto                     D = [](int y, int m, int d) { return date(y, m, d); };
    const day_count_fraction g(day_count_fraction_enum::B_30G_360);

    // 2023-01-31 → 2023-03-31:
    // d1=31→30; d2=31 (EUROPEAN_PLUS) → d2=1, m2=4;
    // (2023-2023)*360 + (4-1)*30 + (1-30) = 90 - 29 = 61 → 61/360
    EXPECT_NEAR(g.fraction(D(2023, 1, 31), D(2023, 3, 31)), 61.0 / 360.0, 1e-10)
        << "30E+/360: d2=31 rolls to 1st of next month";

    // 2024-01-31 → 2024-02-29: d1=30, d2=29, so 29/360.
    EXPECT_NEAR(g.fraction(D(2024, 1, 31), D(2024, 2, 29)), 29.0 / 360.0, 1e-10)
        << "30E+/360: leap February end remains 29";

    // 2023-01-15 → 2023-02-28: neither endpoint changes, so 43/360.
    EXPECT_NEAR(g.fraction(D(2023, 1, 15), D(2023, 2, 28)), 43.0 / 360.0, 1e-10)
        << "30E+/360: non-leap February end remains 28";
}

static void grouped_case_DayCountConvention_Fixed360ExactValues()
{
    // FIXED_360: actual calendar days / 360.
    auto                     D = [](int y, int m, int d) { return date(y, m, d); };
    const day_count_fraction f(day_count_fraction_enum::FIXED_360);

    // 2023-01-01 → 2023-04-01: 90 actual days / 360
    EXPECT_NEAR(f.fraction(D(2023, 1, 1), D(2023, 4, 1)), 90.0 / 360.0, 1e-10);

    // Non-leap year 2023-01-01 → 2024-01-01: 365 / 360
    EXPECT_NEAR(f.fraction(D(2023, 1, 1), D(2024, 1, 1)), 365.0 / 360.0, 1e-10);

    // Leap year 2024-01-01 → 2025-01-01: 366 / 360
    EXPECT_NEAR(f.fraction(D(2024, 1, 1), D(2025, 1, 1)), 366.0 / 360.0, 1e-10);
}

static void grouped_case_DayCountConvention_Act3656ExactValues()
{
    // ACT/365.6: actual calendar days / 365.6.
    auto                     D = [](int y, int m, int d) { return date(y, m, d); };
    const day_count_fraction f(day_count_fraction_enum::ACT_3656);

    // Non-leap: 365 / 365.6
    EXPECT_NEAR(f.fraction(D(2023, 1, 1), D(2024, 1, 1)), 365.0 / 365.6, 1e-10);

    // Leap: 366 / 365.6
    EXPECT_NEAR(f.fraction(D(2024, 1, 1), D(2025, 1, 1)), 366.0 / 365.6, 1e-10);

    // Partial: 2023-01-01 → 2023-07-01: 181 days / 365.6
    EXPECT_NEAR(f.fraction(D(2023, 1, 1), D(2023, 7, 1)), 181.0 / 365.6, 1e-10);
}

static void grouped_case_DayCountConvention_B1_4ExactValues()
{
    // B_1_4: always returns 1/4 = 0.25, regardless of dates.
    const day_count_fraction q(day_count_fraction_enum::B_1_4);

    EXPECT_DOUBLE_EQ(q.fraction(date(2023, 1, 1), date(2023, 4, 1)), 0.25);
    EXPECT_DOUBLE_EQ(q.fraction(date(2024, 1, 1), date(2025, 1, 1)), 0.25);
    EXPECT_DOUBLE_EQ(q.fraction(date(2023, 6, 15), date(2023, 6, 15)), 0.25);

    // Same rule as 1/1: reversed periods return the negated ratio.
    EXPECT_DOUBLE_EQ(q.fraction(date(2023, 4, 1), date(2023, 1, 1)), -0.25);
    const day_count_fraction h(day_count_fraction_enum::B_1_2);
    EXPECT_DOUBLE_EQ(h.fraction(date(2023, 6, 1), date(2023, 1, 1)), -0.5);
}

// With an empty context both fraction() overloads must agree, including the
// same-date and reversed cases.
TEST(DayCountConvention, OverloadsAgreeWithEmptyContext)
{
    const day_count_fraction_enum kinds[]   = {day_count_fraction_enum::B_1_1,
          day_count_fraction_enum::B_1_2,
          day_count_fraction_enum::B_1_4,
          day_count_fraction_enum::B_30G_360,
          day_count_fraction_enum::B_30E_360,
          day_count_fraction_enum::B_30_360,
          day_count_fraction_enum::ACT_360,
          day_count_fraction_enum::ACT_365,
          day_count_fraction_enum::ACT_ACT};
    const std::pair<date, date>   periods[] = {{date(2023, 1, 31), date(2023, 1, 31)},
          {date(2023, 1, 15), date(2023, 1, 15)},
          {date(2023, 1, 1), date(2023, 7, 1)},
          {date(2023, 7, 1), date(2023, 1, 1)},
          {date(2024, 1, 31), date(2024, 3, 31)}};
    const day_count_context       context;

    for (const auto kind : kinds)
    {
        const day_count_fraction dcf(kind);
        for (const auto& [from, to] : periods)
        {
            EXPECT_NEAR(dcf.fraction(from, to, context), dcf.fraction(from, to), 1e-12)
                << "convention " << static_cast<int>(kind);
        }
    }

    // 30E+/360 same-date on the 31st keeps the Strata value in both overloads.
    const day_count_fraction plus(day_count_fraction_enum::B_30G_360);
    EXPECT_NEAR(plus.fraction(date(2023, 1, 31), date(2023, 1, 31), context), 1.0 / 360.0, 1e-12);
}

// Related cases share scenario-level test results; each helper keeps fatal failures local.
TEST(DayCountConvention, ActualAndBusinessDayRules)
{
    {
        SCOPED_TRACE("Bus252CountsStartNotEnd");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_Bus252CountsStartNotEnd());
    }
    {
        SCOPED_TRACE("Act29IsAntisymmetric");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_Act29IsAntisymmetric());
    }
    {
        SCOPED_TRACE("ActActAfbExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_ActActAfbExactValues());
    }
    {
        SCOPED_TRACE("ActActYearExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_ActActYearExactValues());
    }
    {
        SCOPED_TRACE("Act365LEndYearLeapRule");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_Act365LEndYearLeapRule());
    }
    {
        SCOPED_TRACE("NL360ExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_NL360ExactValues());
    }
    {
        SCOPED_TRACE("Fixed360ExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_Fixed360ExactValues());
    }
    {
        SCOPED_TRACE("Act3656ExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_Act3656ExactValues());
    }
    {
        SCOPED_TRACE("B1_4ExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_B1_4ExactValues());
    }
}

TEST(DayCountConvention, Thirty360EndpointRules)
{
    {
        SCOPED_TRACE("ThirtyU360AppliesFebruaryRule");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_ThirtyU360AppliesFebruaryRule());
    }
    {
        SCOPED_TRACE("ThirtyE360IsdaAppliesFebruaryRule");
        EXPECT_NO_FATAL_FAILURE(
            grouped_case_DayCountConvention_ThirtyE360IsdaAppliesFebruaryRule());
    }
    {
        SCOPED_TRACE("ThirtyU360SplitNoEomAndEom");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_ThirtyU360SplitNoEomAndEom());
    }
    {
        SCOPED_TRACE("ThirtyGPlus360ExactValues");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConvention_ThirtyGPlus360ExactValues());
    }
}

TEST(DayCountConventionFromString, AcceptedAliases)
{
    {
        SCOPED_TRACE("FpMLCanonicalNames");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_FpMLCanonicalNames());
    }
    {
        SCOPED_TRACE("GsQuantCamelCase");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_GsQuantCamelCase());
    }
    {
        SCOPED_TRACE("StrataAndAliases");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_StrataAndAliases());
    }
    {
        SCOPED_TRACE("NonFpMLNames");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_NonFpMLNames());
    }
    {
        SCOPED_TRACE("Act365LRouting");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_Act365LRouting());
    }
    {
        SCOPED_TRACE("ThirtyU360SplitStrings");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_ThirtyU360SplitStrings());
    }
    {
        SCOPED_TRACE("MixedCaseAliases");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_MixedCaseAliases());
    }
}

TEST(DayCountConventionFromString, RejectsUnknownNames)
{
    {
        SCOPED_TRACE("UnknownStringThrows");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionFromString_UnknownStringThrows());
    }
}

TEST(DayCountFraction, TimeOfDayDoesNotChangeTheYearFraction)
{
    day_count_fraction act365(day_count_fraction_enum::ACT_365);
    EXPECT_DOUBLE_EQ(act365.fraction(date(2024, 1, 1, 23, 0, 0), date(2024, 1, 3, 1, 0, 0)),
        act365.fraction(date(2024, 1, 1), date(2024, 1, 3)));
    EXPECT_DOUBLE_EQ(act365.fraction(date(2024, 1, 3, 1, 0, 0), date(2024, 1, 1, 23, 0, 0)),
        act365.fraction(date(2024, 1, 3), date(2024, 1, 1)));
    EXPECT_DOUBLE_EQ(act365.fraction(date(2024, 1, 1, 9, 0, 0), date(2024, 1, 1, 18, 0, 0)), 0.0);

    day_count_fraction afb(day_count_fraction_enum::ACT_ACT_AFB);
    EXPECT_DOUBLE_EQ(afb.fraction(date(2023, 1, 1, 10, 0, 0), date(2024, 1, 1, 9, 0, 0)),
        afb.fraction(date(2023, 1, 1), date(2024, 1, 1)));
}

TEST(DayCountConventionToString, CanonicalNamesRoundTrip)
{
    {
        SCOPED_TRACE("RoundTrip");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionToString_RoundTrip());
    }
    {
        SCOPED_TRACE("InvalidThrows");
        EXPECT_NO_FATAL_FAILURE(grouped_case_DayCountConventionToString_InvalidThrows());
    }
}

TEST(DayCountFraction, BuiltFromItsName)
{
    const date start(2026, 1, 15);
    const date end(2026, 7, 15);
    EXPECT_EQ(
        day_count_fraction::from_string("30E/360").type(), day_count_fraction_enum::B_30E_360);
    EXPECT_DOUBLE_EQ(
        day_count_fraction::from_string("ACT/360").fraction(start, end), 181.0 / 360.0);

    const auto weekdays =
        util::make_ptr_const<calendar_single>(calendar_single(weekend_enum::SATURDAY_SUNDAY));
    calendar_registry::register_calendar("DCF_WEEKDAYS", weekdays);
    const auto bus = day_count_fraction::from_string("BUS/252,DCF_WEEKDAYS");
    EXPECT_DOUBLE_EQ(
        bus.fraction(start, end), weekdays->number_of_business_days(start, end) / 252.0);
    EXPECT_EQ(bus.to_string(), "BUS/252,DCF_WEEKDAYS");
    EXPECT_EQ(day_count_fraction::from_string(bus.to_string()), bus);
    EXPECT_EQ(day_count_fraction::from_string("BUS/252,DCF_WEEKDAYS+DCF_WEEKDAYS").to_string(),
        "BUS/252,DCF_WEEKDAYS+DCF_WEEKDAYS");
    EXPECT_ANY_THROW(static_cast<void>(day_count_fraction::from_string("BUS/252")));
    EXPECT_THROW(static_cast<void>(day_count_fraction::from_string("BUS/252,DCF_NOT_REGISTERED")),
        std::invalid_argument);
    EXPECT_THROW(static_cast<void>(day_count_fraction::from_string("ACT/360,DCF_WEEKDAYS")),
        std::invalid_argument);
    EXPECT_THROW(
        static_cast<void>(day_count_fraction::from_string("act/360")), std::invalid_argument);
    // The text comes from the calendar: its registered name, or none for an unnamed one.
    EXPECT_EQ(day_count_fraction(day_count_fraction_enum::BUS_252, weekdays).to_string(),
        "BUS/252,DCF_WEEKDAYS");
    const auto unnamed =
        util::make_ptr_const<calendar_single>(calendar_single(weekend_enum::SATURDAY_SUNDAY));
    EXPECT_EQ(day_count_fraction(day_count_fraction_enum::BUS_252, unnamed).to_string(), "BUS/252");
    calendar_registry::unregister_calendar("DCF_WEEKDAYS");
}

// Equality, hash and name: what the Python bindings show as ==, hash() and repr().
TEST(DayCountConvention, CalendarHashFollowsCopyAndReassignment)
{
    auto cal = std::make_shared<calendar_single>(
        weekend_enum::SATURDAY_SUNDAY, std::vector{date(2026, 1, 1), date(2026, 1, 1, 15, 0, 0)});
    const day_count_fraction original(day_count_fraction_enum::BUS_252, cal);
    const auto               before = original.hash();
    const day_count_fraction copied(
        day_count_fraction_enum::BUS_252, std::make_shared<calendar_single>(*cal));
    EXPECT_EQ(before, copied.hash());
    const calendar_single replacement(weekend_enum::FRIDAY_SATURDAY, {date(2026, 2, 2)});
    *cal = replacement;
    const day_count_fraction expected(
        day_count_fraction_enum::BUS_252, std::make_shared<calendar_single>(replacement));
    EXPECT_EQ(original.hash(), expected.hash());
    EXPECT_EQ(copied.hash(), before);
    *cal = calendar_single(weekend_enum::SATURDAY_SUNDAY, {date(2026, 1, 1)});
    EXPECT_EQ(original.hash(), before);
}

TEST(DayCountConvention, EqualityHashAndName)
{
    const day_count_fraction a(day_count_fraction_enum::ACT_360);
    const day_count_fraction b = day_count_fraction::from_string("ACT/360");
    const day_count_fraction c(day_count_fraction_enum::ACT_365);
    EXPECT_TRUE(a == b);
    EXPECT_FALSE(a == c);
    EXPECT_EQ(a.hash(), b.hash());
    EXPECT_EQ(a.to_string(), "ACT/360");
    EXPECT_EQ(day_count_fraction::from_string(c.to_string()), c);

    // BUS/252 is equal when its calendar has the same content, not only the same object:
    // a copy (an unpickled one, say) equals the original.
    const auto weekdays =
        util::make_ptr_const<calendar_single>(calendar_single(weekend_enum::SATURDAY_SUNDAY));
    const auto copy =
        util::make_ptr_const<calendar_single>(calendar_single(weekend_enum::SATURDAY_SUNDAY));
    const auto sunday =
        util::make_ptr_const<calendar_single>(calendar_single(weekend_enum::SUNDAY));
    const auto christmas = util::make_ptr_const<calendar_single>(
        calendar_single(weekend_enum::SATURDAY_SUNDAY, {date(2026, 12, 25)}));
    const day_count_fraction bus(day_count_fraction_enum::BUS_252, weekdays);
    const day_count_fraction bus_copy(day_count_fraction_enum::BUS_252, copy);
    EXPECT_TRUE(bus == day_count_fraction(day_count_fraction_enum::BUS_252, weekdays));
    EXPECT_TRUE(bus == bus_copy);
    EXPECT_EQ(bus.hash(), bus_copy.hash());
    EXPECT_FALSE(bus == day_count_fraction(day_count_fraction_enum::BUS_252, sunday));
    EXPECT_FALSE(bus == day_count_fraction(day_count_fraction_enum::BUS_252, christmas));
    EXPECT_FALSE(bus == a);

    // Combined calendars compare member by member, in order.
    const auto sequence = [&](std::vector<ptr_const<calendar>> members)
    {
        return day_count_fraction(day_count_fraction_enum::BUS_252,
            util::make_ptr_const<calendar_sequence>(std::move(members)));
    };
    const auto combined = [&](std::vector<ptr_const<calendar>> members)
    {
        return day_count_fraction(day_count_fraction_enum::BUS_252,
            util::make_ptr_const<calendar_union>(std::move(members)));
    };
    EXPECT_TRUE(sequence({weekdays, christmas}) == sequence({copy, christmas}));
    EXPECT_EQ(sequence({weekdays, christmas}).hash(), sequence({copy, christmas}).hash());
    EXPECT_FALSE(sequence({weekdays, christmas}) == sequence({christmas, weekdays}));
    EXPECT_FALSE(sequence({weekdays, christmas}) == sequence({weekdays}));
    EXPECT_TRUE(combined({weekdays, christmas}) == combined({copy, christmas}));
    EXPECT_FALSE(combined({weekdays, christmas}) == sequence({weekdays, christmas}));
    EXPECT_EQ(bus.holiday_list(), weekdays);
    EXPECT_EQ(a.holiday_list(), nullptr);
}
