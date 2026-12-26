// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Rules checked against the source that defines them, not against another library.

#include "business_day_convention/business_day_convention_from_convention.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "day_count_fraction/day_count_context.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/schedule.h"
#include "tenor/tenor.h"

#include <gtest/gtest.h>

#include <vector>

namespace
{
namespace dt = datetime;

// "30/360 Day Count Conventions", ISDA, 22 December 2008: the sample calculations of
// 30-360-2006ISDADefs.xls, sheet "Comparison", with termination date 28 February 2009.
// https://www.isda.org/2008/12/22/30-360-day-count-conventions
struct isda_example
{
    dt::date start_;
    dt::date end_;
    int      bond_basis_;  ///< 30/360, ISDA 2006 §4.16(f)
    int      eurobond_;    ///< 30E/360, §4.16(g)
    int      isda_;        ///< 30E/360 (ISDA), §4.16(h)
};

std::vector<isda_example> isda_examples()
{
    return {
        {{2007, 1, 15}, {2007, 1, 30}, 15, 15, 15},
        {{2007, 1, 15}, {2007, 2, 15}, 30, 30, 30},
        {{2007, 1, 15}, {2007, 7, 15}, 180, 180, 180},
        {{2007, 9, 30}, {2008, 3, 31}, 180, 180, 180},
        {{2007, 9, 30}, {2007, 10, 31}, 30, 30, 30},
        {{2007, 9, 30}, {2008, 9, 30}, 360, 360, 360},
        {{2007, 1, 15}, {2007, 1, 31}, 16, 15, 15},
        {{2007, 1, 31}, {2007, 2, 28}, 28, 28, 30},
        {{2007, 2, 28}, {2007, 3, 31}, 33, 32, 30},
        {{2006, 8, 31}, {2007, 2, 28}, 178, 178, 180},
        {{2007, 2, 28}, {2007, 8, 31}, 183, 182, 180},
        {{2007, 2, 14}, {2007, 2, 28}, 14, 14, 16},
        {{2007, 2, 26}, {2008, 2, 29}, 363, 363, 364},
        {{2008, 2, 29}, {2009, 2, 28}, 359, 359, 358},
        {{2008, 2, 29}, {2008, 3, 30}, 31, 31, 30},
        {{2008, 2, 29}, {2008, 3, 31}, 32, 31, 30},
        {{2007, 2, 28}, {2007, 3, 5}, 7, 7, 5},
        {{2007, 10, 31}, {2007, 11, 28}, 28, 28, 28},
        {{2007, 8, 31}, {2008, 2, 29}, 179, 179, 180},
        {{2008, 2, 29}, {2008, 8, 31}, 182, 181, 180},
        {{2008, 8, 31}, {2009, 2, 28}, 178, 178, 178},
        {{2009, 2, 28}, {2009, 8, 31}, 183, 182, 180},
    };
}

TEST(IsdaReferences, Thirty360FractionsMatchIsdaExamples)
{
    using dcf = dt::day_count_fraction_enum;
    dt::day_count_context context;
    context.maturity_date_ = dt::date(2009, 2, 28);
    for (const auto& example : isda_examples())
    {
        SCOPED_TRACE(example.start_.to_string() + " to " + example.end_.to_string());
        const auto days = [&](dcf fraction)
        {
            return 360.0 *
                   dt::day_count_fraction(fraction).fraction(example.start_, example.end_, context);
        };
        EXPECT_NEAR(days(dcf::B_30_360), example.bond_basis_, 1e-9);
        EXPECT_NEAR(days(dcf::B_30U_360_NOEOM), example.bond_basis_, 1e-9);
        EXPECT_NEAR(days(dcf::B_30E_360), example.eurobond_, 1e-9);
        EXPECT_NEAR(days(dcf::B_30E_360_ISDA), example.isda_, 1e-9);
    }
}

// The auction dates of the 13-week and 26-week bills in 2023 and 2024, cash management bills
// excluded: U.S. Treasury Fiscal Data, "Treasury Securities Auctions Data".
// https://fiscaldata.treasury.gov/datasets/treasury-securities-auctions-data/
std::vector<dt::date> treasury_bill_auctions()
{
    struct month
    {
        int              year_;
        int              month_;
        std::vector<int> days_;
    };
    const std::vector<month> months = {
        {2023, 1, {3, 9, 17, 23, 30}},
        {2023, 2, {6, 13, 21, 27}},
        {2023, 3, {6, 13, 20, 27}},
        {2023, 4, {3, 10, 17, 24}},
        {2023, 5, {1, 8, 15, 22, 30}},
        {2023, 6, {5, 12, 20, 26}},
        {2023, 7, {3, 10, 17, 24, 31}},
        {2023, 8, {7, 14, 21, 28}},
        {2023, 9, {5, 11, 18, 25}},
        {2023, 10, {2, 10, 16, 23, 30}},
        {2023, 11, {6, 13, 20, 27}},
        {2023, 12, {4, 11, 18, 26}},
        {2024, 1, {2, 8, 16, 22, 29}},
        {2024, 2, {5, 12, 20, 26}},
        {2024, 3, {4, 11, 18, 25}},
        {2024, 4, {1, 8, 15, 22, 29}},
        {2024, 5, {6, 13, 20, 28}},
        {2024, 6, {3, 10, 17, 24}},
        {2024, 7, {1, 8, 15, 22, 29}},
        {2024, 8, {5, 12, 19, 26}},
        {2024, 9, {3, 9, 16, 23, 30}},
        {2024, 10, {7, 15, 21, 28}},
        {2024, 11, {4, 12, 18, 25}},
        {2024, 12, {2, 9, 16, 23, 30}},
    };
    std::vector<dt::date> result;
    for (const auto& month : months)
    {
        for (const int day : month.days_)
        {
            result.emplace_back(month.year_, month.month_, day);
        }
    }
    return result;
}

// The Mondays of 2023 and 2024 that are New York holidays.
auto new_york_mondays()
{
    return dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY,
        std::vector<dt::date>{{2023, 1, 2},
            {2023, 1, 16},
            {2023, 2, 20},
            {2023, 5, 29},
            {2023, 6, 19},
            {2023, 9, 4},
            {2023, 10, 9},
            {2023, 12, 25},
            {2024, 1, 1},
            {2024, 1, 15},
            {2024, 2, 19},
            {2024, 5, 27},
            {2024, 9, 2},
            {2024, 10, 14},
            {2024, 11, 11}});
}

// FpML RollConventionEnum TBILL: "Each Monday except for U.S. (New York) holidays when it will
// occur on a Tuesday."
TEST(FpmlReferences, TbillRollsMatchTreasuryAuctions)
{
    const auto auctions = treasury_bill_auctions();
    ASSERT_EQ(auctions.size(), 105U);
    const dt::business_day_convention_from_convention tbill(
        dt::business_day_convention_enum::TBILL, new_york_mondays());
    const dt::tenor week("1W");
    for (std::size_t i = 1; i < auctions.size(); ++i)
    {
        SCOPED_TRACE(auctions[i].to_string());
        EXPECT_EQ(tbill.adjust(auctions[i]), auctions[i]);
        EXPECT_EQ(tbill.next(auctions[i - 1], week), auctions[i]);
        EXPECT_EQ(tbill.previous(auctions[i], week), auctions[i - 1]);
    }
}

TEST(FpmlReferences, WeeklyTbillScheduleIsTheTreasuryAuctions)
{
    const auto auctions = treasury_bill_auctions();
    const auto terms =
        dt::schedule_parameters::builder()
            .with_effective_date(auctions.front())
            .with_termination_date(auctions.back())
            .with_calculation_period_frequency(dt::tenor("1W"))
            .with_roll_convention(
                dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                    dt::business_day_convention_enum::TBILL, new_york_mondays()))
            .create();
    EXPECT_EQ(dt::schedule(terms).unadjusted_dates(), auctions);
}
}  // namespace
