// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// IMM roll conventions (FpML RollConventionEnum IMM / IMMAUD / IMMCAD / IMMNZD / IMM_CDS).
// Expected values follow OpenGamma Strata's StandardRollConventions.

#include "tenor/market_tenor.h"
#include <stdexcept>
#include <vector>

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "datetimeTest.h"

using namespace datetime;

namespace
{
using bdc = business_day_convention_enum;

date imm_adjust(bdc convention, const date& d)
{
    return business_day_convention_from_convention(convention).adjust(d);
}

void register_business_centre(const char* code, const std::vector<date>& holidays = {})
{
    calendar_registry::register_calendar(code,
        util::make_ptr_const<calendar_single>(
            calendar_single(weekend_enum::SATURDAY_SUNDAY, holidays)));
}
}  // namespace

// Runs before any test below registers a business centre. Skipped if something
// else in the process has already registered one (e.g. under --gtest_shuffle).
DATETIMETEST(ImmConvention, UnregisteredCentresFallBackToWeekends)
{
    for (const char* code : {"AUSY", "GBLO", "CATO", "CAMO"})
    {
        if (calendar_registry::is_registered(code))
        {
            GTEST_SKIP() << code << " already registered";
        }
    }
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2021, 3, 1)), date(2021, 3, 11));
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 15));
}

static void grouped_case_ImmConvention_ImmIsThirdWednesday()
{
    // Any day of the month maps to that month's third Wednesday.
    EXPECT_EQ(imm_adjust(bdc::IMM, date(2021, 3, 1)), date(2021, 3, 17));
    EXPECT_EQ(imm_adjust(bdc::IMM, date(2021, 3, 17)), date(2021, 3, 17));
    EXPECT_EQ(imm_adjust(bdc::IMM, date(2021, 3, 31)), date(2021, 3, 17));
    EXPECT_EQ(imm_adjust(bdc::IMM, date(2021, 6, 30)), date(2021, 6, 16));
    EXPECT_EQ(imm_adjust(bdc::IMM, date(2021, 12, 1)), date(2021, 12, 15));
    // Month starting on a Wednesday: the 1st counts as the first Wednesday.
    EXPECT_EQ(imm_adjust(bdc::IMM, date(2021, 9, 20)), date(2021, 9, 15));
}

static void grouped_case_ImmConvention_ImmNzdIsWednesdayAfterNinth()
{
    EXPECT_EQ(imm_adjust(bdc::IMMNZD, date(2021, 3, 1)), date(2021, 3, 10));   // 9th is Tue
    EXPECT_EQ(imm_adjust(bdc::IMMNZD, date(2021, 9, 30)), date(2021, 9, 15));  // 9th is Thu

    // Boundary: the 9th is itself a Wednesday. FpML uses strictly after;
    // a literal reading of FpML's "after the ninth" would give the 16th.
    EXPECT_EQ(imm_adjust(bdc::IMMNZD, date(2021, 6, 1)), date(2021, 6, 16));
    EXPECT_EQ(imm_adjust(bdc::IMMNZD, date(2026, 12, 31)), date(2026, 12, 16));
}

static void grouped_case_ImmConvention_ImmAudIsSydneyDayBeforeSecondFriday()
{
    // Second Friday of March 2021 is the 12th.
    register_business_centre("AUSY");
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2021, 3, 1)), date(2021, 3, 11));
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2025, 3, 31)), date(2025, 3, 13));

    // A Sydney holiday on the Thursday moves it earlier than Thursday.
    register_business_centre("AUSY", {date(2021, 3, 11)});
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2021, 3, 1)), date(2021, 3, 10));

    register_business_centre("AUSY", {date(2021, 3, 10), date(2021, 3, 11)});
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2021, 3, 1)), date(2021, 3, 9));

    // Strictly before the Friday: a holiday on the Friday itself changes nothing.
    register_business_centre("AUSY", {date(2021, 3, 12)});
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2021, 3, 1)), date(2021, 3, 11));
}

static void grouped_case_ImmConvention_ImmCadShiftsOnLondonThenAdjustsOnCanada()
{
    // Third Wednesday of March 2021 is the 17th; two London days back is Mon 15th.
    register_business_centre("GBLO");
    register_business_centre("CATO");
    register_business_centre("CAMO");
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 15));

    // London holiday inside the shift window pushes it back across the weekend.
    register_business_centre("GBLO", {date(2021, 3, 16)});
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 12));

    // London holiday on the Wednesday itself: shift counts strictly earlier days.
    register_business_centre("GBLO", {date(2021, 3, 17)});
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 15));
    register_business_centre("GBLO");

    // Toronto or Montreal holiday on the shifted day: preceding.
    register_business_centre("CATO", {date(2021, 3, 15)});
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 12));
    register_business_centre("CATO");

    register_business_centre("CAMO", {date(2021, 3, 15)});
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 12));

    // The day must be valid in both Toronto and Montreal.
    register_business_centre("CATO", {date(2021, 3, 12)});
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 11));

    // Canadian calendars apply only after the shift, never to London days.
    register_business_centre("CATO", {date(2021, 3, 16)});
    register_business_centre("CAMO");
    EXPECT_EQ(imm_adjust(bdc::IMMCAD, date(2021, 3, 1)), date(2021, 3, 15));
    register_business_centre("CATO");
}

static void grouped_case_ImmConvention_CalendarsResolvedAtConstruction()
{
    register_business_centre("AUSY");
    const business_day_convention_from_convention aud(bdc::IMMAUD);

    register_business_centre("AUSY", {date(2021, 3, 11)});
    EXPECT_EQ(aud.adjust(date(2021, 3, 1)), date(2021, 3, 11));
    EXPECT_EQ(imm_adjust(bdc::IMMAUD, date(2021, 3, 1)), date(2021, 3, 10));
    register_business_centre("AUSY");
}

static void grouped_case_ImmConvention_ImmAudEqualsComposedForm()
{
    register_business_centre("AUSY");

    // IMMAUD ≡ (2,FRIDAY) & -1D,AUSY: second Friday of the month, then back one Sydney BD.
    const auto composed = business_day_convention::from_string("(2,FRIDAY) & -1D,AUSY");
    for (const date& d :
        {date(2021, 3, 1), date(2025, 3, 31), date(2021, 6, 1), date(2026, 12, 31)})
    {
        EXPECT_EQ(composed->adjust(d), imm_adjust(bdc::IMMAUD, d));
    }
}

static void grouped_case_ImmConvention_FromStringAcceptsFpmlNames()
{
    register_business_centre("AUSY");
    register_business_centre("GBLO");
    register_business_centre("CATO");
    register_business_centre("CAMO");

    const date d(2021, 6, 1);
    EXPECT_EQ(business_day_convention::from_string("IMM")->adjust(d), date(2021, 6, 16));
    EXPECT_EQ(business_day_convention::from_string("IMMAUD")->adjust(d), date(2021, 6, 10));
    EXPECT_EQ(business_day_convention::from_string("IMMCAD")->adjust(d), date(2021, 6, 14));
    EXPECT_EQ(business_day_convention::from_string("IMMNZD")->adjust(d), date(2021, 6, 16));

    // Case-insensitive.
    EXPECT_EQ(business_day_convention::from_string("immaud")->adjust(d), date(2021, 6, 10));
    EXPECT_EQ(business_day_convention::from_string("ImmCad")->adjust(d), date(2021, 6, 14));
    EXPECT_EQ(business_day_convention::from_string("immnzd")->adjust(d), date(2021, 6, 16));

    // Only the FpML spellings are accepted; the legacy underscore names are rejected.
    EXPECT_THROW((void)business_day_convention::from_string("IMM_AUD"), std::invalid_argument);
    EXPECT_THROW((void)business_day_convention::from_string("IMM_CAD"), std::invalid_argument);
    EXPECT_THROW((void)business_day_convention::from_string("IMM_NZD"), std::invalid_argument);

    // Composes in a sequence: roll to the 1st, then to that month's IMM date.
    const auto seq = business_day_convention::from_string("(1) & IMM");
    EXPECT_EQ(seq->adjust(date(2021, 9, 30)), date(2021, 9, 15));
}

// ─── IMM_CDS ─────────────────────────────────────────────────────────────────
//
// CDS IMM dates: 20-Mar, 20-Jun, 20-Sep, 20-Dec.
// Rule: return the first CDS IMM date on or after the input date.
// Expected values cross-checked against Strata StandardRollConventions.IMM_CDS.

static void grouped_case_ImmConvention_ImmCds_OnImmDate()
{
    // On the 20th of an IMM month → return unchanged.
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 3, 20)), date(2024, 3, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 6, 20)), date(2024, 6, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 9, 20)), date(2024, 9, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 12, 20)), date(2024, 12, 20));
}

static void grouped_case_ImmConvention_ImmCds_BeforeImmDayInImmMonth()
{
    // Before the 20th of an IMM month → same month's 20th.
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 3, 1)), date(2024, 3, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 6, 19)), date(2024, 6, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 9, 1)), date(2024, 9, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 12, 1)), date(2024, 12, 20));
}

static void grouped_case_ImmConvention_ImmCds_AfterImmDayInImmMonth()
{
    // After the 20th of an IMM month → next IMM quarter's 20th.
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 3, 21)), date(2024, 6, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 6, 21)), date(2024, 9, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 9, 21)), date(2024, 12, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 12, 21)), date(2025, 3, 20));
}

static void grouped_case_ImmConvention_ImmCds_NonImmMonth()
{
    // Non-IMM months roll to the same quarter's 20th.
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 1, 15)), date(2024, 3, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 2, 1)), date(2024, 3, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 4, 1)), date(2024, 6, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 5, 31)), date(2024, 6, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 7, 1)), date(2024, 9, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 10, 1)), date(2024, 12, 20));
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 11, 1)), date(2024, 12, 20));
}

static void grouped_case_ImmConvention_ImmCds_YearEnd()
{
    // Dec 31 → first IMM date of the following year.
    EXPECT_EQ(imm_adjust(bdc::IMM_CDS, date(2024, 12, 31)), date(2025, 3, 20));
}

static void grouped_case_ImmConvention_ImmCds_FromString()
{
    EXPECT_EQ(business_day_convention::from_string("IMM_CDS")->adjust(date(2024, 1, 15)),
        date(2024, 3, 20));
}

// Related cases share scenario-level test results; each helper keeps fatal failures local.
TEST(ImmConvention, StandardRollDates)
{
    {
        SCOPED_TRACE("ImmIsThirdWednesday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmIsThirdWednesday());
    }
    {
        SCOPED_TRACE("ImmNzdIsWednesdayAfterNinth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmNzdIsWednesdayAfterNinth());
    }
}

TEST(ImmConvention, BusinessCenterRollDates)
{
    {
        SCOPED_TRACE("ImmAudIsSydneyDayBeforeSecondFriday");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmAudIsSydneyDayBeforeSecondFriday());
    }
    {
        SCOPED_TRACE("ImmCadShiftsOnLondonThenAdjustsOnCanada");
        EXPECT_NO_FATAL_FAILURE(
            grouped_case_ImmConvention_ImmCadShiftsOnLondonThenAdjustsOnCanada());
    }
    {
        SCOPED_TRACE("CalendarsResolvedAtConstruction");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_CalendarsResolvedAtConstruction());
    }
}

TEST(ImmConvention, FpmlNamesAndComposition)
{
    {
        SCOPED_TRACE("FromStringAcceptsFpmlNames");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_FromStringAcceptsFpmlNames());
    }
    {
        SCOPED_TRACE("ImmAudEqualsComposedForm");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmAudEqualsComposedForm());
    }
}

TEST(ImmConvention, CdsImmDateRules)
{
    {
        SCOPED_TRACE("ImmCds_OnImmDate");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmCds_OnImmDate());
    }
    {
        SCOPED_TRACE("ImmCds_BeforeImmDayInImmMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmCds_BeforeImmDayInImmMonth());
    }
    {
        SCOPED_TRACE("ImmCds_AfterImmDayInImmMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmCds_AfterImmDayInImmMonth());
    }
    {
        SCOPED_TRACE("ImmCds_NonImmMonth");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmCds_NonImmMonth());
    }
    {
        SCOPED_TRACE("ImmCds_YearEnd");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmCds_YearEnd());
    }
    {
        SCOPED_TRACE("ImmCds_FromString");
        EXPECT_NO_FATAL_FAILURE(grouped_case_ImmConvention_ImmCds_FromString());
    }
}

// The IMM conventions that need no calendar are expressible as weekday-roll
// strings; check the two implementations agree for every month in a long range.
TEST(ImmConvention, ImmNzdMatchesWeekdayRollStrings)
{
    const auto strict    = business_day_convention::from_string("(WEDNESDAY>9)");
    const auto inclusive = business_day_convention::from_string("(WEDNESDAY>=10)");
    const auto on_ninth  = business_day_convention::from_string("(WEDNESDAY>=9)");
    ASSERT_NE(strict, nullptr);
    ASSERT_NE(inclusive, nullptr);
    ASSERT_NE(on_ninth, nullptr);

    int ninth_is_wednesday = 0;
    for (int year = 2000; year <= 2040; ++year)
    {
        for (int month = 1; month <= 12; ++month)
        {
            SCOPED_TRACE(testing::Message() << year << "-" << month);
            const date base(year, month, 1);
            const date expected = imm_adjust(bdc::IMMNZD, base);

            EXPECT_EQ(strict->adjust(base), expected);
            EXPECT_EQ(inclusive->adjust(base), expected);
            EXPECT_EQ(expected.weekday(), std::chrono::Wednesday);

            // Result is independent of which day of the month is adjusted.
            EXPECT_EQ(strict->adjust(date(year, month, 28)), expected);

            if (date(year, month, 9).weekday() == std::chrono::Wednesday)
            {
                // Strictly-after skips the 9th; on-or-after (>=9) keeps it.
                ++ninth_is_wednesday;
                EXPECT_EQ(on_ninth->adjust(base), date(year, month, 9));
                EXPECT_EQ(expected, date(year, month, 16));
            }
            else
            {
                EXPECT_EQ(on_ninth->adjust(base), expected);
            }
        }
    }
    EXPECT_GT(ninth_is_wednesday, 0);
}

TEST(ImmConvention, ImmAudUsesSuppliedCurrencyCalendar)
{
    register_business_centre("AUSY", {date(2021, 3, 10)});
    const auto currency_calendar = util::make_ptr_const<calendar_single>(
        calendar_single(weekend_enum::SATURDAY_SUNDAY, {date(2021, 3, 11)}));
    const business_day_convention_from_convention aud(bdc::IMMAUD, currency_calendar);

    EXPECT_EQ(aud.adjust(date(2021, 3, 1)), date(2021, 3, 10));
    EXPECT_EQ(
        aud.roll(date(2021, 3, 9), tenor(1, tenor_unit_enum::BUSINESS_DAY)), date(2021, 3, 10));
    register_business_centre("AUSY");
}

TEST(ImmConvention, ImmCadUsesCurrencyCalendarAndCapturesLondonShiftCalendar)
{
    register_business_centre("GBLO");
    register_business_centre("CATO", {date(2021, 3, 15)});
    register_business_centre("CAMO", {date(2021, 3, 15)});
    const auto currency_calendar = util::make_ptr_const<calendar_single>(
        calendar_single(weekend_enum::SATURDAY_SUNDAY, {date(2021, 3, 12)}));
    const business_day_convention_from_convention cad(bdc::IMMCAD, currency_calendar);

    // Explicit currency holidays take precedence over registered Canadian centres.
    EXPECT_EQ(cad.adjust(date(2021, 3, 1)), date(2021, 3, 15));
    EXPECT_EQ(
        cad.roll(date(2021, 3, 11), tenor(1, tenor_unit_enum::BUSINESS_DAY)), date(2021, 3, 15));

    register_business_centre("GBLO", {date(2021, 3, 16)});
    const business_day_convention_from_convention shifted(bdc::IMMCAD, currency_calendar);
    // London shifts to the 12th; the currency holiday then moves it to the 11th.
    EXPECT_EQ(shifted.adjust(date(2021, 3, 1)), date(2021, 3, 11));
    EXPECT_EQ(cad.adjust(date(2021, 3, 1)), date(2021, 3, 15));

    register_business_centre("GBLO");
    register_business_centre("CATO");
    register_business_centre("CAMO");
}

TEST(ImmConvention, ImmMatchesNthWeekdayString)
{
    const auto third_wednesday = business_day_convention::from_string("(3,WEDNESDAY)");
    ASSERT_NE(third_wednesday, nullptr);
    for (int year = 2000; year <= 2040; ++year)
    {
        for (int month = 1; month <= 12; ++month)
        {
            SCOPED_TRACE(testing::Message() << year << "-" << month);
            const date base(year, month, 1);
            EXPECT_EQ(third_wednesday->adjust(base), imm_adjust(bdc::IMM, base));
        }
    }
}

TEST(ImmConvention, StrictAndInclusiveWeekdayRollsDifferOnlyOnAnchor)
{
    // Anchor on a matching weekday: strict skips it, inclusive keeps it.
    // 2021-06-09 is a Wednesday.
    const date base(2021, 6, 1);
    EXPECT_EQ(
        business_day_convention::from_string("(WEDNESDAY>=9)")->adjust(base), date(2021, 6, 9));
    EXPECT_EQ(
        business_day_convention::from_string("(WEDNESDAY>9)")->adjust(base), date(2021, 6, 16));
    EXPECT_EQ(
        business_day_convention::from_string("(WEDNESDAY<=9)")->adjust(base), date(2021, 6, 9));
    EXPECT_EQ(
        business_day_convention::from_string("(WEDNESDAY<9)")->adjust(base), date(2021, 6, 2));
    // Anchor on a non-matching weekday (8th is Tuesday): both forms agree.
    EXPECT_EQ(business_day_convention::from_string("(WEDNESDAY>8)")->adjust(base),
        business_day_convention::from_string("(WEDNESDAY>=8)")->adjust(base));
    EXPECT_EQ(business_day_convention::from_string("(WEDNESDAY<8)")->adjust(base),
        business_day_convention::from_string("(WEDNESDAY<=8)")->adjust(base));
}

TEST(ImmConvention, SignedImmStepsUseTheSelectedMonthRoll)
{
    const date                                    start(2027, 1, 31);
    const business_day_convention_from_convention rule(bdc::IMMNZD);
    EXPECT_EQ(rule.next(start, market_tenor("1IM").get<imm_tenor>().months()),
        rule.next(start, tenor("1M")));
    EXPECT_EQ(rule.previous(start, market_tenor("1IM").get<imm_tenor>().months()),
        rule.previous(start, tenor("1M")));
    EXPECT_EQ(rule.advance(start, market_tenor("-2IM").get<imm_tenor>().months()),
        rule.advance(start, tenor("-2M")));
}
