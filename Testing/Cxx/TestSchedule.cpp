// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_single.h"
#include "schedule/schedule.h"
#include "schedule_terms.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_sequence.h"

#include <charconv>
#include <gtest/gtest.h>
#include <utility>
#include <vector>

#include <limits>
#include <stdexcept>
#include <string_view>

namespace
{
namespace dt = datetime;

dt::ptr_const<dt::business_day_convention> roll_bdc(std::string_view name)
{
    if (name == "NONE")
    {
        return nullptr;
    }
    for (const auto* wd : {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"})
    {
        if (name == wd)
        {
            return dt::business_day_convention::from_string("(" + std::string(name) + ")");
        }
    }
    int day              = 0;
    const auto [ptr, ec] = std::from_chars(name.data(), name.data() + name.size(), day);
    if (ec == std::errc{} && ptr == name.data() + name.size())
    {
        return dt::business_day_convention::from_string("(" + std::string(name) + ")");
    }
    return dt::business_day_convention::from_string(name);
}

dt::testing::schedule_terms parameters(
    dt::date start, dt::date end, const char* frequency = "3M", const char* roll = "EOM")
{
    dt::testing::schedule_terms result;
    result.effective_date_               = start;
    result.termination_date_             = end;
    result.calculation_period_frequency_ = dt::tenor(frequency);
    result.roll_convention_              = roll_bdc(roll);
    return result;
}

TEST(Schedule, EndOfMonthAndDayRollDoNotDrift)
{
    const std::vector<dt::date> expected{
        {2024, 1, 31}, {2024, 2, 29}, {2024, 3, 31}, {2024, 4, 30}};
    for (const auto* roll : {"EOM", "31", "NONE"})
    {
        const auto value =
            dt::testing::make_schedule(parameters({2024, 1, 31}, {2024, 4, 30}, "1M", roll));
        EXPECT_EQ(value.unadjusted_dates(), expected) << roll;
        EXPECT_EQ(value.adjusted_dates(), expected);
        EXPECT_EQ(value.periods().size(), 3);
        EXPECT_TRUE(value.payments().empty());
        EXPECT_TRUE(value.periods().front().reset_periods_.empty());
    }
}

// Every member with_rate_periods() reads.
dt::rate_period complete_rate_period()
{
    return {.fixing_date_      = dt::date(2024, 4, 26),
        .publication_date_     = dt::date(2024, 4, 29),
        .start_date_           = dt::date(2024, 4, 30),
        .end_date_             = dt::date(2024, 7, 31),
        .year_fraction_        = 0.25,
        .effective_date_       = dt::date(2024, 4, 30),
        .maturity_date_        = dt::date(2024, 7, 30),
        .fixing_year_fraction_ = 0.25};
}

TEST(Schedule, RejectsAnIncompleteOrDisorderedRatePeriod)
{
    const auto terms  = parameters({2024, 1, 31}, {2024, 7, 31});
    const auto attach = [&](const dt::rate_period& row)
    {
        const auto                     schedule = dt::testing::make_schedule(terms);
        std::vector<dt::rate_schedule> rates(schedule.periods().size());
        rates.back() = dt::rate_schedule(std::vector{complete_rate_period(), row});
        (void)dt::testing::make_schedule(terms).with_rate_periods(std::move(rates));
    };
    // A lockout repeats a row, and a weight interval may differ from the projection.
    EXPECT_NO_THROW(attach(complete_rate_period()));

    for (const auto member : {&dt::rate_period::fixing_date_,
             &dt::rate_period::publication_date_,
             &dt::rate_period::start_date_,
             &dt::rate_period::end_date_,
             &dt::rate_period::effective_date_,
             &dt::rate_period::maturity_date_})
    {
        auto row    = complete_rate_period();
        row.*member = dt::date{};
        EXPECT_THROW(attach(row), std::invalid_argument);
    }
    auto row      = complete_rate_period();
    row.end_date_ = row.start_date_;
    EXPECT_THROW(attach(row), std::invalid_argument);
    row                = complete_rate_period();
    row.maturity_date_ = row.effective_date_ - 1;
    EXPECT_THROW(attach(row), std::invalid_argument);
    row                = complete_rate_period();
    row.year_fraction_ = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW(attach(row), std::invalid_argument);
    row                       = complete_rate_period();
    row.fixing_year_fraction_ = std::numeric_limits<double>::infinity();
    EXPECT_THROW(attach(row), std::invalid_argument);
}

TEST(Schedule, CouponAndRatePeriodsShareThePaymentGrid)
{
    auto terms                                  = parameters({2024, 1, 31}, {2024, 7, 31});
    terms.payments_.emplace().payment_term_     = true;
    terms.payments_->group_calculation_periods_ = true;
    terms.trade_date_                           = dt::date(2024, 1, 29);
    terms.value_date_                           = dt::date(2024, 8, 1);
    const dt::rate_schedule rates({complete_rate_period()});
    const auto schedule = dt::testing::make_schedule(terms).with_rate_periods({{}, rates});
    EXPECT_EQ(schedule.trade_date(), terms.trade_date_);
    EXPECT_EQ(schedule.value_date(), terms.value_date_);
    ASSERT_EQ(schedule.coupon_periods(0).size(), 2U);
    EXPECT_EQ(schedule.coupon_periods(0).data(), schedule.periods().data());
    EXPECT_TRUE(schedule.rate_periods(0).empty());
    // Every copy shares the rows.
    EXPECT_EQ(schedule.rate_periods(1).data(), rates.periods().data());
    EXPECT_EQ(schedule.coupon_rates(0, 1).periods().data(), rates.periods().data());
    EXPECT_THROW((void)schedule.coupon_rates(0, 2), std::out_of_range);
    EXPECT_THROW((void)schedule.coupon_rates(1, 0), std::out_of_range);
    EXPECT_THROW((void)schedule.rate_periods(2), std::out_of_range);
    EXPECT_THROW((void)schedule.coupon_periods(1), std::out_of_range);
    EXPECT_THROW(
        (void)dt::testing::make_schedule(terms).with_rate_periods({rates}), std::invalid_argument);
    const auto unresolved = dt::testing::make_schedule(terms);
    EXPECT_TRUE(unresolved.rate_periods(1).empty());
    EXPECT_THROW((void)unresolved.rate_periods(2), std::out_of_range);
}

TEST(Schedule, ShortAndLongInitialStubs)
{
    auto p              = parameters({2024, 1, 10}, {2024, 12, 31});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_INITIAL;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 10}, {2024, 3, 31}, {2024, 6, 30}, {2024, 9, 30}, {2024, 12, 31}}));
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_INITIAL;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 10}, {2024, 6, 30}, {2024, 9, 30}, {2024, 12, 31}}));
}

TEST(Schedule, ShortAndLongFinalStubs)
{
    auto p              = parameters({2024, 1, 31}, {2024, 12, 10});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 31}, {2024, 4, 30}, {2024, 7, 31}, {2024, 10, 31}, {2024, 12, 10}}));
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_FINAL;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 31}, {2024, 4, 30}, {2024, 7, 31}, {2024, 12, 10}}));
}

TEST(Schedule, ExplicitInitialAndFinalStubBoundaries)
{
    auto p                             = parameters({2024, 1, 10}, {2024, 12, 10});
    p.first_regular_period_start_date_ = dt::date(2024, 3, 31);
    p.last_regular_period_end_date_    = dt::date(2024, 9, 30);
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 10}, {2024, 3, 31}, {2024, 6, 30}, {2024, 9, 30}, {2024, 12, 10}}));
}

TEST(Schedule, StatedRegularBoundariesWinOverTheStubType)
{
    using enum dt::stub_period_type_enum;
    // An ICMA stub counts nominal periods from its regular side; the first one, from 10 January
    // to 31 March, is 81 days of the 91 between 31 December and 31 March, a quarter of a year.
    auto p = parameters({2024, 1, 10}, {2024, 12, 10});
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_ACT_ICMA);
    p.first_regular_period_start_date_       = dt::date(2024, 3, 31);
    p.payments_.emplace().payment_frequency_ = dt::tenor("6M");
    // The regular periods must then reach the end: a stub type does not supply a missing boundary.
    for (const auto stub : {NONE, SHORT_INITIAL, LONG_INITIAL, SHORT_FINAL, LONG_FINAL})
    {
        p.stub_period_type_ = stub;
        EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    }
    p.last_regular_period_end_date_ = dt::date(2024, 9, 30);
    p.stub_period_type_             = NONE;
    // 10 January is off the month-end compounding grid, so the first end is stated.
    p.compounding_                       = true;
    p.compounding_frequency_             = dt::tenor("1M");
    p.first_compounding_period_end_date_ = dt::date(2024, 1, 31);
    const auto expected                  = dt::testing::make_schedule(p);
    EXPECT_DOUBLE_EQ(expected.periods().front().year_fraction_, 81.0 / 91.0 / 4.0);
    for (const auto stub : {SHORT_INITIAL, LONG_INITIAL, SHORT_FINAL, LONG_FINAL})
    {
        p.stub_period_type_ = stub;
        const auto value    = dt::testing::make_schedule(p);
        EXPECT_EQ(value.unadjusted_dates(), expected.unadjusted_dates());
        for (std::size_t i = 0; i < value.periods().size(); ++i)
        {
            EXPECT_EQ(value.periods()[i].is_stub_, expected.periods()[i].is_stub_);
            EXPECT_EQ(value.periods()[i].year_fraction_, expected.periods()[i].year_fraction_);
        }
        ASSERT_EQ(value.payments().size(), expected.payments().size());
        for (std::size_t i = 0; i < value.payments().size(); ++i)
        {
            EXPECT_EQ(value.payments()[i].period_count_, expected.payments()[i].period_count_);
        }
        ASSERT_EQ(value.compounding_periods().size(), expected.compounding_periods().size());
        for (std::size_t i = 0; i < value.compounding_periods().size(); ++i)
        {
            EXPECT_EQ(value.compounding_periods()[i].unadjusted_end_date_,
                expected.compounding_periods()[i].unadjusted_end_date_);
        }
    }
    // An unknown stub type is still an error.
    p.stub_period_type_ = static_cast<dt::stub_period_type_enum>(-1);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, UnstatedPaymentAndResetAdjustmentsInheritTheAccrualRule)
{
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    const auto none = dt::business_day_convention::from_string("NONE");
    ASSERT_TRUE(none);
    // 31 March and 30 June 2024 are Sundays, and the endpoints stay on them.
    auto p = parameters({2024, 3, 31}, {2024, 6, 30});
    p.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    p.effective_date_roll_convention_   = none;
    p.termination_date_roll_convention_ = none;
    auto&      payments                 = p.payments_.emplace();
    auto&      resets                   = p.resets_.emplace();
    const auto payment                  = [&p]
    { return dt::testing::make_schedule(p).payments().front().payment_date_; };
    const auto reset = [&p]
    { return dt::testing::make_schedule(p).periods().front().reset_periods_.front().reset_date_; };

    EXPECT_EQ(dt::testing::make_schedule(p).adjusted_dates(),
        (std::vector<dt::date>{{2024, 3, 31}, {2024, 6, 30}}));
    EXPECT_EQ(payment(), dt::date(2024, 7, 1));
    EXPECT_EQ(reset(), dt::date(2024, 4, 1));
    // An unstated fixing offset is no offset, from the inherited reset date.
    EXPECT_EQ(dt::testing::make_schedule(p).periods().front().reset_periods_.front().fixing_date_,
        dt::date(2024, 4, 1));

    // Per accrual, the inherited rule also adjusts the dividing boundaries.
    resets.per_calculation_period_ = true;
    resets.reset_frequency_        = dt::tenor("1M");
    const auto divided             = dt::testing::make_schedule(p).periods().front().reset_periods_;
    ASSERT_EQ(divided.size(), 3U);
    EXPECT_EQ(divided.front().start_date_, dt::date(2024, 4, 1));
    EXPECT_EQ(divided.back().end_date_, dt::date(2024, 7, 1));

    // A stated NONE does not inherit.
    payments.payment_dates_roll_convention_ = none;
    resets.reset_dates_roll_convention_     = none;
    EXPECT_EQ(payment(), dt::date(2024, 6, 30));
    EXPECT_EQ(reset(), dt::date(2024, 3, 31));
    EXPECT_EQ(dt::testing::make_schedule(p).periods().front().reset_periods_.back().end_date_,
        dt::date(2024, 6, 30));

    // Neither does a stated offset without an adjustment: 29 June is a Saturday.
    payments.payment_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-1D"));
    EXPECT_EQ(payment(), dt::date(2024, 6, 29));

    // Without an accrual rule there is nothing to inherit.
    p.calculation_period_dates_roll_convention_ = nullptr;
    payments.payment_dates_roll_convention_     = nullptr;
    resets.reset_dates_roll_convention_         = nullptr;
    EXPECT_EQ(payment(), dt::date(2024, 6, 30));
    EXPECT_EQ(reset(), dt::date(2024, 3, 31));
}

TEST(Schedule, NoImplicitStubsAndRegularAnchorMustMatchRoll)
{
    EXPECT_THROW((void)dt::testing::make_schedule(parameters({2024, 1, 31}, {2024, 12, 10})),
        std::invalid_argument);
    EXPECT_THROW((void)dt::testing::make_schedule(parameters({2024, 1, 10}, {2024, 12, 31})),
        std::invalid_argument);
    auto p              = parameters({2024, 1, 31}, {2025, 1, 31});
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_FINAL;
    EXPECT_EQ(dt::testing::make_schedule(p).periods().size(),
        4);  // No stub to merge on a regular schedule.
}

TEST(Schedule, AccrualAdjustmentsPaymentOffsetsAndFixingOffsetsAreIndependent)
{
    auto       p   = parameters({2024, 1, 31}, {2024, 5, 31}, "1M");
    const auto cal = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 4, 1}});
    p.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    p.payments_.emplace();
    p.payments_->payment_dates_roll_convention_ = dt::business_day_convention_sequence::compose(
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("2B"), cal),
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal));
    p.resets_.emplace();
    p.resets_->fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), cal);
    const auto value = dt::testing::make_schedule(p);
    EXPECT_EQ(value.adjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 31}, {2024, 2, 29}, {2024, 4, 2}, {2024, 4, 30}, {2024, 5, 31}}));
    EXPECT_EQ(value.unadjusted_dates()[2], dt::date(2024, 3, 31));
    EXPECT_DOUBLE_EQ(value.periods()[1].year_fraction_, 33.0 / 360.0);
    ASSERT_EQ(value.payments().size(), 4);
    EXPECT_EQ(value.payments()[1].payment_date_, dt::date(2024, 4, 4));
    EXPECT_EQ(value.periods()[2].reset_periods_.front().reset_date_, dt::date(2024, 4, 2));
    EXPECT_EQ(value.periods()[2].reset_periods_.front().fixing_date_, dt::date(2024, 3, 28));
    EXPECT_EQ(value.periods()[1].payment_index_, 1);
    p.use_adjusted_dates_for_day_count_ = false;
    EXPECT_DOUBLE_EQ(dt::testing::make_schedule(p).periods()[1].year_fraction_, 31.0 / 360.0);
}

TEST(Schedule, EndpointAdjustmentsAndFirstPeriodStart)
{
    auto       p = parameters({2024, 6, 30}, {2024, 8, 31}, "1M");
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    p.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    p.effective_date_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::UNADJUSTED);
    p.termination_date_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::UNADJUSTED);
    EXPECT_EQ(dt::testing::make_schedule(p).adjusted_dates().front(), dt::date(2024, 6, 30));
    EXPECT_EQ(dt::testing::make_schedule(p).adjusted_dates().back(), dt::date(2024, 8, 31));
    p.effective_date_          = dt::date(2024, 7, 1);
    p.first_period_start_date_ = dt::date(2024, 6, 30);
    p.first_period_start_date_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::PRECEDING, cal);
    EXPECT_EQ(dt::testing::make_schedule(p).adjusted_dates().front(), dt::date(2024, 6, 28));
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates().front(), dt::date(2024, 6, 30));
}

TEST(Schedule, CoarserPaymentsCoverWholeAccrualGroups)
{
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    p.payments_.emplace();
    p.payments_->payment_frequency_ = dt::tenor("6M");
    const auto value                = dt::testing::make_schedule(p);
    ASSERT_EQ(value.payments().size(), 2);
    EXPECT_EQ(value.payments()[0].first_period_, 0);
    EXPECT_EQ(value.payments()[0].period_count_, 2);
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 7, 31));
    EXPECT_EQ(value.payments()[1].first_period_, 2);
    EXPECT_EQ(value.periods()[0].payment_index_, 0);
    EXPECT_EQ(value.periods()[1].payment_index_, 0);
    EXPECT_EQ(value.periods()[2].payment_index_, 1);
    p.payments_->pay_relative_to_ = dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    p.payments_->payment_dates_roll_convention_ = nullptr;
    EXPECT_EQ(dt::testing::make_schedule(p).payments()[0].payment_date_, dt::date(2024, 1, 31));
}

TEST(Schedule, TermAccrualAndTermPayment)
{
    dt::testing::schedule_terms p;
    p.effective_date_   = dt::date(2024, 1, 10);
    p.termination_date_ = dt::date(2025, 2, 18);
    EXPECT_EQ(dt::testing::make_schedule(p).periods().size(), 1);
    p                   = parameters({2024, 1, 31}, {2024, 12, 10});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    p.payments_.emplace();
    p.payments_->payment_term_ = true;
    const auto value           = dt::testing::make_schedule(p);
    ASSERT_EQ(value.payments().size(), 1);
    EXPECT_EQ(value.payments()[0].period_count_, value.periods().size());
    EXPECT_EQ(value.payments()[0].payment_date_, std::get<dt::date>(p.termination_date_));
}

TEST(Schedule, WeeklyDailyAndImmRolls)
{
    EXPECT_EQ(dt::testing::make_schedule(parameters({2024, 1, 3}, {2024, 1, 31}, "2W", "WED"))
                  .periods()
                  .size(),
        2);
    EXPECT_THROW(
        (void)dt::testing::make_schedule(parameters({2024, 1, 3}, {2024, 1, 31}, "2W", "MON")),
        std::invalid_argument);
    EXPECT_EQ(dt::testing::make_schedule(parameters({2024, 1, 3}, {2024, 1, 31}, "2W", "NONE"))
                  .unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 3}, {2024, 1, 17}, {2024, 1, 31}}));
    EXPECT_EQ(dt::testing::make_schedule(parameters({2024, 1, 2}, {2024, 1, 8}, "2D", "NONE"))
                  .periods()
                  .size(),
        3);
    EXPECT_EQ(dt::testing::make_schedule(parameters({2024, 3, 20}, {2024, 12, 18}, "3M", "IMM"))
                  .unadjusted_dates(),
        (std::vector<dt::date>{{2024, 3, 20}, {2024, 6, 19}, {2024, 9, 18}, {2024, 12, 18}}));
}

TEST(Schedule, NullOffsetLeavesBaseDateUnchangedBeforeAdjustment)
{
    // compose() with a null offset reduces to the adjustment alone
    auto p = parameters({2024, 1, 31}, {2024, 5, 31}, "1M");
    p.payments_.emplace();
    p.payments_->payment_dates_roll_convention_ =
        dt::business_day_convention_sequence::compose(nullptr,
            dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                dt::business_day_convention_enum::FOLLOWING,
                dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY)));
    // Last payment base = 2024-05-31 (Friday) → no offset → FOLLOWING → 2024-05-31
    EXPECT_EQ(dt::testing::make_schedule(p).payments().back().payment_date_, dt::date(2024, 5, 31));
}

TEST(Schedule, RejectsMissingCalendarsAndCollapsedAccruals)
{
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    // With the new API the BDC is constructed up-front: FOLLOWING without a calendar
    // throws at construction, which is still the expected failure mode.
    EXPECT_ANY_THROW(dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING));
    p = parameters({2024, 1, 5}, {2024, 1, 9}, "1D", "NONE");
    p.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING,
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    // business_day_convention_offset requires a non-null calendar at construction
    EXPECT_THROW(
        (void)dt::business_day_convention_offset(dt::tenor("1B"), nullptr), std::invalid_argument);
}

TEST(Schedule, CombineEqualAdjustedDatesJoinsCollapsedPeriods)
{
    const auto following = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING,
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    // Friday to Tuesday daily: Saturday and Sunday both adjust to Monday.
    auto p = parameters({2024, 1, 5}, {2024, 1, 9}, "1D", "NONE");
    p.calculation_period_dates_roll_convention_ = following;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.combine_equal_adjusted_periods_ = true;
    const auto combined               = dt::testing::make_schedule(p);
    // Of two boundaries that adjust to one date the earlier is dropped.
    EXPECT_EQ(combined.unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 5}, {2024, 1, 8}, {2024, 1, 9}}));
    EXPECT_EQ(combined.adjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 5}, {2024, 1, 8}, {2024, 1, 9}}));
    ASSERT_EQ(combined.periods().size(), 2U);
    // A stated regular boundary that is dropped no longer names a stub.
    p.first_regular_period_start_date_ = dt::date(2024, 1, 6);
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(), combined.unadjusted_dates());
    // Boundaries that all adjust to one date are still rejected.
    p = parameters({2024, 1, 6}, {2024, 1, 7}, "1D", "NONE");
    p.calculation_period_dates_roll_convention_ = following;
    p.combine_equal_adjusted_periods_           = true;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, CombinedDatesKeepTheirPaymentGroups)
{
    // Saturday 10 and Sunday 11 January 2026 are dropped: they adjust to Monday 12.
    auto p = parameters({2026, 1, 6}, {2026, 1, 22}, "1D", "NONE");
    p.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING,
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    p.combine_equal_adjusted_periods_ = true;
    p.payments_.emplace();
    const auto payment_dates = [&p]
    {
        std::vector<dt::date> result;
        std::size_t           covered = 0;
        const auto            value   = dt::testing::make_schedule(p);
        for (const auto& payment : value.payments())
        {
            EXPECT_EQ(payment.first_period_, covered);
            covered += payment.period_count_;
            result.push_back(payment.payment_date_);
        }
        EXPECT_EQ(covered, value.periods().size());
        return result;
    };
    // The payment boundary on Saturday 10 joins Monday 12; those on 14, 18 and 22 follow.
    p.payments_->payment_frequency_ = dt::tenor("4D");
    EXPECT_EQ(payment_dates(),
        (std::vector<dt::date>{{2026, 1, 12}, {2026, 1, 14}, {2026, 1, 19}, {2026, 1, 22}}));
    // At the accrual frequency a payment whose accrual is dropped goes with it.
    p.payments_->payment_frequency_ = dt::tenor("1D");
    EXPECT_EQ(payment_dates().size(), dt::testing::make_schedule(p).periods().size());
    // Payments count from the stated start, here a dropped Saturday: 14, 18, 22.
    p.effective_date_               = dt::date(2026, 1, 10);
    p.payments_->payment_frequency_ = dt::tenor("4D");
    EXPECT_EQ(
        payment_dates(), (std::vector<dt::date>{{2026, 1, 14}, {2026, 1, 19}, {2026, 1, 22}}));
    // A payment boundary that joins the termination date leaves no empty payment.
    p.effective_date_               = dt::date(2026, 1, 6);
    p.termination_date_             = dt::date(2026, 1, 12);
    p.payments_->payment_frequency_ = dt::tenor("5D");
    p.stub_period_type_             = dt::stub_period_type_enum::SHORT_FINAL;
    EXPECT_EQ(payment_dates(), (std::vector<dt::date>{{2026, 1, 12}}));
}

TEST(Schedule, CompoundingKeepsTheMonthEndOfALegWithoutARoll)
{
    auto p = parameters({2024, 1, 31}, {2024, 7, 31}, "1M", "NONE");
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_ACT_ICMA);
    p.payments_.emplace().payment_frequency_ = dt::tenor("3M");
    p.compounding_                           = true;
    const std::vector<dt::date> month_ends{{2024, 1, 31},
        {2024, 2, 29},
        {2024, 3, 31},
        {2024, 4, 30},
        {2024, 5, 31},
        {2024, 6, 30},
        {2024, 7, 31}};
    const auto                  expect_months = [&](const dt::schedule& value)
    {
        const auto& periods = value.compounding_periods();
        ASSERT_EQ(periods.size(), 6U);
        for (std::size_t i = 0; i < periods.size(); ++i)
        {
            EXPECT_EQ(periods[i].unadjusted_start_date_, month_ends[i]);
            EXPECT_EQ(periods[i].unadjusted_end_date_, month_ends[i + 1]);
            EXPECT_EQ(periods[i].payment_index_, i / 3);
            EXPECT_DOUBLE_EQ(periods[i].year_fraction_, 1.0 / 12.0);
        }
    };
    // Compounding at the accrual frequency repeats the accruals.
    expect_months(dt::testing::make_schedule(p));
    // UNADJUSTED states the same absence of a roll.
    p.roll_convention_ = dt::business_day_convention::from_string("UNADJUSTED");
    expect_months(dt::testing::make_schedule(p));
    p.roll_convention_ = nullptr;
    // A finer grid starts again on 30 April and still finds 31 May.
    p.calculation_period_frequency_ = dt::tenor("3M");
    p.compounding_frequency_        = dt::tenor("1M");
    expect_months(dt::testing::make_schedule(p));
    // A backward leg takes its day from the termination date.
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_INITIAL;
    expect_months(dt::testing::make_schedule(p));
}

TEST(Schedule, CompoundingAtTheAccrualFrequencyFollowsStubsAndStatedDates)
{
    auto p              = parameters({2024, 1, 10}, {2024, 4, 30}, "1M", "EOM");
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_INITIAL;
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_ACT_ICMA);
    p.payments_.emplace().payment_term_ = true;
    p.compounding_                      = true;
    const auto expect_accruals          = [](const dt::schedule& value, std::size_t skipped)
    {
        const auto& accruals    = value.periods();
        const auto& compounding = value.compounding_periods();
        ASSERT_EQ(compounding.size() + skipped, accruals.size());
        for (std::size_t i = skipped; i < accruals.size(); ++i)
        {
            const auto& actual = compounding[i - skipped];
            EXPECT_EQ(actual.unadjusted_end_date_, accruals[i].unadjusted_end_date_);
            EXPECT_EQ(actual.adjusted_end_date_, accruals[i].adjusted_end_date_);
            if (i > skipped)
            {
                EXPECT_EQ(actual.unadjusted_start_date_, accruals[i].unadjusted_start_date_);
                EXPECT_EQ(actual.adjusted_start_date_, accruals[i].adjusted_start_date_);
                EXPECT_DOUBLE_EQ(actual.year_fraction_, accruals[i].year_fraction_);
            }
        }
    };
    // A stub start that is not a roll day is no longer rejected.
    expect_accruals(dt::testing::make_schedule(p), 0);
    // A stated first compounding end merges the accruals before it.
    p.first_compounding_period_end_date_ = dt::date(2024, 2, 29);
    const auto merged                    = dt::testing::make_schedule(p);
    expect_accruals(merged, 1);
    EXPECT_EQ(merged.compounding_periods().front().unadjusted_start_date_, dt::date(2024, 1, 10));
    p.first_compounding_period_end_date_.reset();
    // Supplied adjusted dates are kept.
    p.stub_period_type_          = dt::stub_period_type_enum::NONE;
    p.explicit_unadjusted_dates_ = {
        {2024, 1, 10}, {2024, 1, 31}, {2024, 2, 29}, {2024, 3, 31}, {2024, 4, 30}};
    p.explicit_adjusted_dates_ = {
        {2024, 1, 10}, {2024, 2, 1}, {2024, 3, 1}, {2024, 4, 2}, {2024, 5, 1}};
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    expect_accruals(dt::testing::make_schedule(p), 0);
}

TEST(Schedule, StubByPeriodLengthIgnoresARegularBoundaryOfRegularLength)
{
    auto p                          = parameters({2024, 1, 31}, {2024, 7, 31});
    p.last_regular_period_end_date_ = dt::date(2024, 4, 30);
    // By default a period a stated regular boundary names is a stub.
    EXPECT_TRUE(dt::testing::make_schedule(p).periods().back().is_stub_);
    p.stub_by_period_length_ = true;
    EXPECT_FALSE(dt::testing::make_schedule(p).periods().back().is_stub_);
    p.last_regular_period_end_date_.reset();
    p.first_regular_period_start_date_ = dt::date(2024, 4, 30);
    EXPECT_FALSE(dt::testing::make_schedule(p).periods().front().is_stub_);
    // A period shorter than a frequency step stays a stub.
    p.effective_date_ = dt::date(2024, 2, 15);
    EXPECT_TRUE(dt::testing::make_schedule(p).periods().front().is_stub_);
    EXPECT_FALSE(dt::testing::make_schedule(p).periods().back().is_stub_);
}

namespace
{
std::vector<std::pair<dt::date, dt::date>> reset_intervals(const dt::calculation_period& period)
{
    std::vector<std::pair<dt::date, dt::date>> result;
    result.reserve(period.reset_periods_.size());
    for (const auto& reset : period.reset_periods_)
    {
        result.emplace_back(reset.start_date_, reset.end_date_);
    }
    return result;
}

dt::testing::schedule_terms per_period_resets(
    dt::date start, dt::date end, const char* accrual, const char* reset, const char* roll = "15")
{
    auto                 p = parameters(start, end, accrual, roll);
    dt::reset_convention resets;
    resets.per_calculation_period_ = true;
    resets.reset_frequency_        = dt::tenor(reset);
    p.resets_                      = resets;
    p.stub_by_period_length_       = true;
    return p;
}
}  // namespace

TEST(Schedule, PerPeriodResetsDivideEachAccrualFromItsOwnStart)
{
    using interval = std::pair<dt::date, dt::date>;
    // 4M resets of 6M accruals restart at each accrual, with the short period last.
    const auto four =
        dt::testing::make_schedule(per_period_resets({2024, 1, 15}, {2025, 1, 15}, "6M", "4M"));
    EXPECT_EQ(reset_intervals(four.periods()[0]),
        (std::vector<interval>{{{2024, 1, 15}, {2024, 5, 15}}, {{2024, 5, 15}, {2024, 7, 15}}}));
    EXPECT_EQ(reset_intervals(four.periods()[1]),
        (std::vector<interval>{{{2024, 7, 15}, {2024, 11, 15}}, {{2024, 11, 15}, {2025, 1, 15}}}));
    // A reset longer than its accrual observes once, anchored on that accrual.
    const auto year =
        dt::testing::make_schedule(per_period_resets({2024, 1, 15}, {2024, 7, 15}, "3M", "12M"));
    EXPECT_EQ(reset_intervals(year.periods()[1]),
        (std::vector<interval>{{{2024, 4, 15}, {2024, 7, 15}}}));
    // A reset of the accrual frequency, 12M against 1Y, observes once per accrual.
    const auto annual =
        dt::testing::make_schedule(per_period_resets({2024, 1, 15}, {2026, 1, 15}, "1Y", "12M"));
    EXPECT_EQ(annual.periods()[0].reset_periods_.size(), 1U);
    // Weekly resets of a month-based accrual start on the accrual's own weekday.
    const auto weekly =
        dt::testing::make_schedule(per_period_resets({2024, 1, 3}, {2024, 3, 3}, "1M", "1W", "3"));
    EXPECT_EQ(reset_intervals(weekly.periods()[0]),
        (std::vector<interval>{{{2024, 1, 3}, {2024, 1, 10}},
            {{2024, 1, 10}, {2024, 1, 17}},
            {{2024, 1, 17}, {2024, 1, 24}},
            {{2024, 1, 24}, {2024, 1, 31}},
            {{2024, 1, 31}, {2024, 2, 3}}}));
}

TEST(Schedule, PerPeriodResetsObserveAStubOnceAndOverrideOnlyTheFirstFixing)
{
    auto p = per_period_resets({2024, 1, 15}, {2024, 5, 30}, "1M", "1W");
    ASSERT_TRUE(p.resets_.has_value());
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    // The resets of a stub accrual are not divided.
    const auto stub = dt::testing::make_schedule(p);
    ASSERT_TRUE(stub.periods().back().is_stub_);
    EXPECT_EQ(stub.periods().back().reset_periods_.size(), 1U);
    EXPECT_GT(stub.periods().front().reset_periods_.size(), 1U);
    // The initial fixing rule replaces the first observation's fixing only.
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    p.resets_->initial_fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-1B"), cal);
    const auto  shifted = dt::testing::make_schedule(p);
    const auto& first   = shifted.periods().front().reset_periods_;
    EXPECT_EQ(first[0].fixing_date_, dt::date(2024, 1, 12));
    EXPECT_EQ(first[1].fixing_date_, first[1].reset_date_);
    // Month-based resets need month-based accruals; leg-wide terms are not per period.
    EXPECT_THROW((void)dt::testing::make_schedule(
                     per_period_resets({2024, 1, 15}, {2024, 5, 15}, "2W", "1M")),
        std::invalid_argument);
    p.resets_->term_ = true;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

namespace
{
std::vector<std::pair<std::size_t, std::size_t>> groups_of(const dt::schedule& schedule)
{
    std::vector<std::pair<std::size_t, std::size_t>> result;
    for (const auto& payment : schedule.payments())
    {
        result.emplace_back(payment.first_period_, payment.period_count_);
    }
    return result;
}

dt::testing::schedule_terms grouped(dt::date start, dt::date end, const char* payment)
{
    auto p                   = parameters(start, end, "3M", "7");
    p.stub_by_period_length_ = true;
    dt::payment_convention payments;
    payments.group_calculation_periods_ = true;
    payments.payment_frequency_         = dt::tenor(payment);
    p.payments_                         = payments;
    return p;
}
}  // namespace

TEST(Schedule, GroupedPaymentsMergeExistingAccruals)
{
    using groups = std::vector<std::pair<std::size_t, std::size_t>>;
    // 7 January to 7 October with 3M accruals and 6M payments: two accruals, then one. A
    // generated 6M grid has no such boundary and is rejected.
    auto p = grouped({2024, 1, 7}, {2024, 10, 7}, "6M");
    ASSERT_TRUE(p.payments_.has_value());
    EXPECT_EQ(groups_of(dt::testing::make_schedule(p)), (groups{{0, 2}, {2, 1}}));
    EXPECT_EQ(dt::testing::make_schedule(p).payments().back().payment_date_, dt::date(2024, 10, 7));
    p.payments_->group_calculation_periods_ = false;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    // After an initial stub the partial group comes first, and the stub is paid alone.
    p                                  = grouped({2024, 2, 20}, {2025, 1, 7}, "6M");
    p.first_regular_period_start_date_ = dt::date(2024, 4, 7);
    EXPECT_EQ(groups_of(dt::testing::make_schedule(p)), (groups{{0, 1}, {1, 1}, {2, 2}}));
    // Stated boundaries select calculation boundaries and enclose whole groups.
    p = grouped({2024, 1, 7}, {2025, 1, 7}, "6M");
    ASSERT_TRUE(p.payments_.has_value());
    p.first_payment_date_        = dt::date(2024, 4, 7);
    p.last_regular_payment_date_ = dt::date(2024, 10, 7);
    EXPECT_EQ(groups_of(dt::testing::make_schedule(p)), (groups{{0, 1}, {1, 2}, {3, 1}}));
    p.last_regular_payment_date_ = dt::date(2024, 7, 7);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    // A payment frequency must be a multiple of the accrual frequency.
    p = grouped({2024, 1, 7}, {2025, 1, 7}, "4M");
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, ReadsConventionsWhereTheCallerKeepsThem)
{
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    const dt::day_count_fraction      counter(dt::day_count_fraction_enum::ACT_360);
    dt::calculation_period_convention periods;
    periods.calculation_period_frequency_ = dt::tenor("3M");
    periods.roll_convention_              = dt::business_day_convention::from_string("EOM");
    periods.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::MODIFIED_FOLLOWING, cal);
    dt::payment_convention payments;
    payments.payment_frequency_ = dt::tenor("6M");
    dt::reset_convention resets;
    resets.fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), cal);
    const dt::fx_reset_convention     fx;
    dt::principal_exchange_convention exchanges;
    exchanges.initial_exchange_ = exchanges.intermediate_exchange_ = exchanges.final_exchange_ =
        true;

    dt::schedule_dates dates;
    dates.effective_date_      = dt::date(2024, 1, 31);
    dates.termination_date_    = dt::date(2026, 1, 31);
    dates.initial_fixing_date_ = dt::date(2024, 1, 25);
    // One set of conventions serves every trade; only the dates differ.
    const auto build = [&](const dt::schedule_dates& trade)
    {
        return dt::schedule(periods,
            trade,
            &counter,
            &payments,
            &resets,
            &fx,
            &exchanges,
            true,
            false,
            false,
            false,
            std::nullopt);
    };
    const auto value = build(dates);
    EXPECT_EQ(value.unadjusted_dates(), dt::schedule::generate_unadjusted_dates(periods, dates));
    ASSERT_EQ(value.periods().size(), 8U);
    for (const auto& period : value.periods())
    {
        EXPECT_GT(period.year_fraction_, 0.0);
        ASSERT_EQ(period.reset_periods_.size(), 1U);
    }
    EXPECT_EQ(value.periods()[0].reset_periods_.front().fixing_date_, dt::date(2024, 1, 25));
    ASSERT_EQ(value.payments().size(), 4U);
    EXPECT_FALSE(value.payments()[0].fx_fixing_date_);
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 7, 31));
    EXPECT_EQ(value.payments()[1].fx_fixing_date_, dt::date(2024, 7, 31));
    ASSERT_EQ(value.principal_exchanges().size(), 8U);
    EXPECT_EQ(value.principal_exchanges().back().payment_date_, dt::date(2026, 1, 30));

    dates.termination_date_ = dt::date(2025, 1, 31);
    EXPECT_EQ(build(dates).periods().size(), 4U);
    // max_periods is the only argument with a default.
    EXPECT_THROW(
        (void)dt::schedule::generate_unadjusted_dates(periods, dates, 3), std::invalid_argument);
    EXPECT_THROW((void)dt::schedule(periods,
                     dates,
                     nullptr,
                     nullptr,
                     nullptr,
                     nullptr,
                     nullptr,
                     false,
                     false,
                     false,
                     false,
                     std::nullopt,
                     3),
        std::invalid_argument);
}

TEST(Schedule, DatesWithoutTheirConventionAreRejected)
{
    const dt::date              on(2024, 7, 31);
    dt::testing::schedule_terms base;
    base.effective_date_               = dt::date(2024, 1, 31);
    base.termination_date_             = dt::date(2025, 1, 31);
    base.calculation_period_frequency_ = dt::tenor("3M");
    base.payments_.emplace();
    EXPECT_NO_THROW((void)dt::testing::make_schedule(base));
    const auto rejected = [&base](auto&& state)
    {
        auto p = base;
        state(p);
        EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    };
    rejected([&](auto& p) { p.explicit_reset_dates_ = {on}; });
    rejected([&](auto& p) { p.initial_fixing_date_ = on; });
    rejected([&](auto& p) { p.initial_exchange_date_ = on; });
    rejected([&](auto& p) { p.final_exchange_date_ = on; });
    rejected([&](auto& p) { p.notional_change_dates_ = {on}; });
    rejected([&](auto& p) { p.initial_notional_known_ = true; });
    base.payments_.reset();
    EXPECT_NO_THROW((void)dt::testing::make_schedule(base));
    rejected([&](auto& p) { p.first_payment_date_ = on; });
    rejected([&](auto& p) { p.last_regular_payment_date_ = on; });
    rejected([&](auto& p) { p.payment_reference_dates_ = {on}; });
}

TEST(Schedule, PaymentCalendarOffsetPrecedesTheDaysOffset)
{
    auto p = grouped({2024, 1, 7}, {2024, 7, 7}, "3M");
    ASSERT_TRUE(p.payments_.has_value());
    p.payments_->payment_calendar_offset_ = dt::tenor("1M");
    const auto shifted                    = dt::testing::make_schedule(p);
    EXPECT_EQ(shifted.payments().front().payment_date_, dt::date(2024, 5, 7));
    // 7 June 2024 is a Friday; one business day later is Monday 10 June.
    p.payments_->payment_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("1B"),
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    p.payments_->payment_calendar_offset_ = dt::tenor("2M");
    EXPECT_EQ(
        dt::testing::make_schedule(p).payments().front().payment_date_, dt::date(2024, 6, 10));
}

TEST(Schedule, TermFrequencyAcceptsOnlyAnUnadjustedRoll)
{
    dt::testing::schedule_terms p;
    p.effective_date_   = dt::tenor("2D");
    p.termination_date_ = dt::tenor("1Y");
    p.anchor_date_      = dt::date(2024, 1, 29);
    p.max_periods_      = 1;
    const std::vector<dt::date> expected{{2024, 1, 31}, {2025, 1, 31}};
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(), expected);
    // An unadjusted roll ("NONE") is no roll, so a term schedule accepts it.
    p.roll_convention_ = dt::business_day_convention::from_string("NONE");
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(), expected);
    EXPECT_TRUE(dt::testing::make_schedule(p).payments().empty());
    EXPECT_TRUE(dt::testing::make_schedule(p).principal_exchanges().empty());
    p.roll_convention_ = dt::business_day_convention::from_string("EOM");
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, MaxPeriodsBoundsTheAccrualsStubIncluded)
{
    auto p              = parameters({2024, 1, 31}, {2024, 12, 10});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    p.max_periods_      = 3;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.max_periods_ = 4;
    EXPECT_EQ(dt::testing::make_schedule(p).periods().size(), 4);
}

TEST(Schedule, ExplicitStubsAndEndpointOverridesRetainDayCountRules)
{
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    const auto following = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING, cal);
    const auto preceding = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::PRECEDING, cal);
    dt::testing::schedule_terms parameters;
    parameters.effective_date_                  = dt::date(2024, 7, 5);
    parameters.termination_date_                = dt::date(2024, 10, 10);
    parameters.calculation_period_frequency_    = dt::tenor("1M");
    parameters.roll_convention_                 = dt::business_day_convention::from_string("EOM");
    parameters.stub_period_type_                = dt::stub_period_type_enum::NONE;
    parameters.first_period_start_date_         = dt::date(2024, 6, 30);
    parameters.first_regular_period_start_date_ = dt::date(2024, 7, 31);
    parameters.last_regular_period_end_date_    = dt::date(2024, 9, 30);
    parameters.calculation_period_dates_roll_convention_ = following;
    parameters.effective_date_roll_convention_           = following;
    parameters.first_period_start_date_roll_convention_  = preceding;
    parameters.termination_date_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::UNADJUSTED);
    parameters.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    parameters.use_adjusted_dates_for_day_count_ = false;
    parameters.max_periods_                      = 4;
    const auto value                             = dt::testing::make_schedule(parameters);
    ASSERT_EQ(value.periods().size(), 4);
    EXPECT_EQ(value.adjusted_dates().front(), dt::date(2024, 6, 28));
    EXPECT_EQ(value.adjusted_dates()[2], dt::date(2024, 9, 2));
    EXPECT_EQ(value.adjusted_dates().back(), dt::date(2024, 10, 10));
    EXPECT_DOUBLE_EQ(value.periods().front().year_fraction_, 31.0 / 360.0);
}

TEST(Schedule, RejectsInvalidRangesFrequenciesAndRolls)
{
    EXPECT_THROW(
        (void)dt::testing::make_schedule(dt::testing::schedule_terms{}), std::invalid_argument);
    EXPECT_THROW((void)dt::testing::make_schedule(parameters({2025, 1, 31}, {2024, 1, 31})),
        std::invalid_argument);
    EXPECT_THROW((void)dt::testing::make_schedule(parameters({2024, 1, 31}, {2024, 1, 31})),
        std::invalid_argument);
    for (const auto& f : {dt::tenor(0, dt::tenor_unit_enum::MONTH),
             dt::tenor(-1, dt::tenor_unit_enum::MONTH),
             dt::tenor(1, dt::tenor_unit_enum::BUSINESS_DAY)})
    {
        auto p                          = parameters({2024, 1, 31}, {2025, 1, 31});
        p.calculation_period_frequency_ = f;
        EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    }
    // roll_bdc() throws at construction for invalid or incompatible roll strings
    EXPECT_ANY_THROW(parameters({2024, 1, 31}, {2025, 1, 31}, "3M", "32"));
    EXPECT_ANY_THROW(parameters({2024, 1, 31}, {2025, 1, 31}, "3M", "unknown"));
    EXPECT_THROW(
        (void)dt::testing::make_schedule(parameters({2024, 1, 1}, {2024, 1, 8}, "1W", "EOM")),
        std::invalid_argument);
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    p.calculation_period_frequency_ =
        dt::tenor(std::numeric_limits<int>::max(), dt::tenor_unit_enum::YEAR);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, RejectsInvalidExplicitBoundariesAndPeriodLimit)
{
    auto p                             = parameters({2024, 1, 31}, {2025, 1, 31});
    p.first_regular_period_start_date_ = std::get<dt::date>(p.effective_date_);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.first_regular_period_start_date_ = dt::date(2025, 2, 28);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.first_regular_period_start_date_.reset();
    p.last_regular_period_end_date_ = dt::date(2023, 12, 31);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.last_regular_period_end_date_.reset();
    p.first_period_start_date_ = dt::date(2024, 2, 1);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.first_period_start_date_.reset();
    p.max_periods_ = 2;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, RejectsUnsupportedPaymentAndResetConfigurations)
{
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    p.payments_.emplace();
    p.payments_->payment_frequency_ = dt::tenor("2M");
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.payments_->payment_frequency_ = dt::tenor("9M");
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.payments_->payment_frequency_ = dt::tenor("6M");
    p.stub_period_type_             = dt::stub_period_type_enum::SHORT_FINAL;
    p.termination_date_             = dt::date(2024, 12, 10);
    const auto stubbed              = dt::testing::make_schedule(p);
    ASSERT_EQ(stubbed.payments().size(), 2);
    EXPECT_EQ(stubbed.payments().back().payment_date_, dt::date(2024, 12, 10));
    p.payments_.reset();
    p.resets_.emplace();
}
}  // namespace
