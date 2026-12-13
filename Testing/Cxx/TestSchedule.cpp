// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_single.h"
#include "schedule/schedule.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "business_day_convention/business_day_convention_shift.h"

#include <charconv>
#include <gtest/gtest.h>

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

dt::schedule_parameters parameters(
    dt::date start, dt::date end, const char* frequency = "3M", const char* roll = "EOM")
{
    dt::schedule_parameters result;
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
        const dt::schedule value(parameters({2024, 1, 31}, {2024, 4, 30}, "1M", roll));
        EXPECT_EQ(value.unadjusted_dates(), expected) << roll;
        EXPECT_EQ(value.adjusted_dates(), expected);
        EXPECT_EQ(value.periods().size(), 3);
        EXPECT_TRUE(value.payments().empty());
        EXPECT_FALSE(value.periods().front().reset_date_);
    }
}

TEST(Schedule, ShortAndLongInitialStubs)
{
    auto p              = parameters({2024, 1, 10}, {2024, 12, 31});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_INITIAL;
    EXPECT_EQ(dt::schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 10}, {2024, 3, 31}, {2024, 6, 30}, {2024, 9, 30}, {2024, 12, 31}}));
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_INITIAL;
    EXPECT_EQ(dt::schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 10}, {2024, 6, 30}, {2024, 9, 30}, {2024, 12, 31}}));
}

TEST(Schedule, ShortAndLongFinalStubs)
{
    auto p              = parameters({2024, 1, 31}, {2024, 12, 10});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    EXPECT_EQ(dt::schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 31}, {2024, 4, 30}, {2024, 7, 31}, {2024, 10, 31}, {2024, 12, 10}}));
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_FINAL;
    EXPECT_EQ(dt::schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 31}, {2024, 4, 30}, {2024, 7, 31}, {2024, 12, 10}}));
}

TEST(Schedule, ExplicitInitialAndFinalStubBoundaries)
{
    auto p                             = parameters({2024, 1, 10}, {2024, 12, 10});
    p.first_regular_period_start_date_ = dt::date(2024, 3, 31);
    p.last_regular_period_end_date_    = dt::date(2024, 9, 30);
    EXPECT_EQ(dt::schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 10}, {2024, 3, 31}, {2024, 6, 30}, {2024, 9, 30}, {2024, 12, 10}}));
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_INITIAL;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
}

TEST(Schedule, NoImplicitStubsAndRegularAnchorMustMatchRoll)
{
    EXPECT_THROW(
        (void)dt::schedule(parameters({2024, 1, 31}, {2024, 12, 10})), std::invalid_argument);
    EXPECT_THROW(
        (void)dt::schedule(parameters({2024, 1, 10}, {2024, 12, 31})), std::invalid_argument);
    auto p              = parameters({2024, 1, 31}, {2025, 1, 31});
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_FINAL;
    EXPECT_EQ(dt::schedule(p).periods().size(), 4);  // No stub to merge on a regular schedule.
}

TEST(Schedule, AccrualAdjustmentsPaymentOffsetsAndFixingOffsetsAreIndependent)
{
    auto       p   = parameters({2024, 1, 31}, {2024, 5, 31}, "1M");
    const auto cal = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 4, 1}});
    p.calculation_period_dates_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    p.payments_.emplace();
    p.payments_->payment_days_offset_ = dt::business_day_convention_sequence::compose(
        dt::util::make_ptr_const<dt::business_day_convention_shift>(2, cal),
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal));
    p.resets_.emplace();
    p.resets_->fixing_dates_ = dt::util::make_ptr_const<dt::business_day_convention_shift>(-2, cal);
    const dt::schedule value(p);
    EXPECT_EQ(value.adjusted_dates(),
        (std::vector<dt::date>{
            {2024, 1, 31}, {2024, 2, 29}, {2024, 4, 2}, {2024, 4, 30}, {2024, 5, 31}}));
    EXPECT_EQ(value.unadjusted_dates()[2], dt::date(2024, 3, 31));
    EXPECT_DOUBLE_EQ(value.periods()[1].year_fraction_, 33.0 / 360.0);
    ASSERT_EQ(value.payments().size(), 4);
    EXPECT_EQ(value.payments()[1].base_date_, dt::date(2024, 4, 2));
    EXPECT_EQ(value.payments()[1].payment_date_, dt::date(2024, 4, 4));
    EXPECT_EQ(value.periods()[2].reset_date_, dt::date(2024, 4, 2));
    EXPECT_EQ(value.periods()[2].fixing_date_, dt::date(2024, 3, 28));
    EXPECT_EQ(value.periods()[1].payment_index_, 1);
    p.use_adjusted_dates_for_day_count_ = false;
    EXPECT_DOUBLE_EQ(dt::schedule(p).periods()[1].year_fraction_, 31.0 / 360.0);
}

TEST(Schedule, EndpointAdjustmentsAndFirstPeriodStart)
{
    auto       p = parameters({2024, 6, 30}, {2024, 8, 31}, "1M");
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    p.calculation_period_dates_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    p.effective_date_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::UNADJUSTED);
    p.termination_date_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::UNADJUSTED);
    EXPECT_EQ(dt::schedule(p).adjusted_dates().front(), dt::date(2024, 6, 30));
    EXPECT_EQ(dt::schedule(p).adjusted_dates().back(), dt::date(2024, 8, 31));
    p.effective_date_          = dt::date(2024, 7, 1);
    p.first_period_start_date_ = dt::date(2024, 6, 30);
    p.first_period_start_date_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::PRECEDING, cal);
    EXPECT_EQ(dt::schedule(p).adjusted_dates().front(), dt::date(2024, 6, 28));
    EXPECT_EQ(dt::schedule(p).unadjusted_dates().front(), dt::date(2024, 6, 30));
}

TEST(Schedule, CoarserPaymentsCoverWholeAccrualGroups)
{
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    p.payments_.emplace();
    p.payments_->payment_frequency_ = dt::tenor("6M");
    const dt::schedule value(p);
    ASSERT_EQ(value.payments().size(), 2);
    EXPECT_EQ(value.payments()[0].first_period_, 0);
    EXPECT_EQ(value.payments()[0].period_count_, 2);
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 7, 31));
    EXPECT_EQ(value.payments()[1].first_period_, 2);
    EXPECT_EQ(value.periods()[0].payment_index_, 0);
    EXPECT_EQ(value.periods()[1].payment_index_, 0);
    EXPECT_EQ(value.periods()[2].payment_index_, 1);
    p.payments_->pay_relative_to_     = dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    p.payments_->payment_days_offset_ = nullptr;
    EXPECT_EQ(dt::schedule(p).payments()[0].payment_date_, dt::date(2024, 1, 31));
}

TEST(Schedule, TermAccrualAndTermPayment)
{
    dt::schedule_parameters p;
    p.effective_date_   = dt::date(2024, 1, 10);
    p.termination_date_ = dt::date(2025, 2, 18);
    EXPECT_EQ(dt::schedule(p).periods().size(), 1);
    p                   = parameters({2024, 1, 31}, {2024, 12, 10});
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    p.payments_.emplace();
    p.payments_->term_ = true;
    const dt::schedule value(p);
    ASSERT_EQ(value.payments().size(), 1);
    EXPECT_EQ(value.payments()[0].period_count_, value.periods().size());
    EXPECT_EQ(value.payments()[0].payment_date_, std::get<dt::date>(p.termination_date_));
}

TEST(Schedule, WeeklyDailyAndImmRolls)
{
    EXPECT_EQ(
        dt::schedule(parameters({2024, 1, 3}, {2024, 1, 31}, "2W", "WED")).periods().size(), 2);
    EXPECT_THROW((void)dt::schedule(parameters({2024, 1, 3}, {2024, 1, 31}, "2W", "MON")),
        std::invalid_argument);
    EXPECT_EQ(
        dt::schedule(parameters({2024, 1, 3}, {2024, 1, 31}, "2W", "NONE")).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 3}, {2024, 1, 17}, {2024, 1, 31}}));
    EXPECT_EQ(
        dt::schedule(parameters({2024, 1, 2}, {2024, 1, 8}, "2D", "NONE")).periods().size(), 3);
    EXPECT_EQ(
        dt::schedule(parameters({2024, 3, 20}, {2024, 12, 18}, "3M", "IMM")).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 3, 20}, {2024, 6, 19}, {2024, 9, 18}, {2024, 12, 18}}));
}

TEST(Schedule, NullOffsetLeavesBaseDateUnchangedBeforeAdjustment)
{
    // compose() with a null offset reduces to the adjustment alone
    auto p = parameters({2024, 1, 31}, {2024, 5, 31}, "1M");
    p.payments_.emplace();
    p.payments_->payment_days_offset_ = dt::business_day_convention_sequence::compose(nullptr,
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING,
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY)));
    // Last payment base = 2024-05-31 (Friday) → no offset → FOLLOWING → 2024-05-31
    EXPECT_EQ(dt::schedule(p).payments().back().payment_date_, dt::date(2024, 5, 31));
}

TEST(Schedule, RejectsMissingCalendarsAndCollapsedAccruals)
{
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    // With the new API the BDC is constructed up-front: FOLLOWING without a calendar
    // throws at construction, which is still the expected failure mode.
    EXPECT_ANY_THROW(dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING));
    p = parameters({2024, 1, 5}, {2024, 1, 9}, "1D", "NONE");
    p.calculation_period_dates_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING,
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    // business_day_convention_shift requires a non-null calendar at construction
    EXPECT_THROW((void)dt::business_day_convention_shift(1, nullptr), std::invalid_argument);
}

TEST(Schedule, RejectsInvalidRangesFrequenciesAndRolls)
{
    EXPECT_THROW((void)dt::schedule(dt::schedule_parameters{}), std::invalid_argument);
    EXPECT_THROW(
        (void)dt::schedule(parameters({2025, 1, 31}, {2024, 1, 31})), std::invalid_argument);
    EXPECT_THROW(
        (void)dt::schedule(parameters({2024, 1, 31}, {2024, 1, 31})), std::invalid_argument);
    for (const auto& f : {dt::tenor(0, dt::tenor_unit_enum::MONTH),
             dt::tenor(-1, dt::tenor_unit_enum::MONTH),
             dt::tenor(1, dt::tenor_unit_enum::BUSINESS_DAY)})
    {
        auto p                          = parameters({2024, 1, 31}, {2025, 1, 31});
        p.calculation_period_frequency_ = f;
        EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    }
    // roll_bdc() throws at construction for invalid or incompatible roll strings
    EXPECT_ANY_THROW(parameters({2024, 1, 31}, {2025, 1, 31}, "3M", "32"));
    EXPECT_ANY_THROW(parameters({2024, 1, 31}, {2025, 1, 31}, "3M", "unknown"));
    EXPECT_THROW((void)dt::schedule(parameters({2024, 1, 1}, {2024, 1, 8}, "1W", "EOM")),
        std::invalid_argument);
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    p.calculation_period_frequency_ =
        dt::tenor(std::numeric_limits<int>::max(), dt::tenor_unit_enum::YEAR);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
}

TEST(Schedule, RejectsInvalidExplicitBoundariesAndPeriodLimit)
{
    auto p                             = parameters({2024, 1, 31}, {2025, 1, 31});
    p.first_regular_period_start_date_ = std::get<dt::date>(p.effective_date_);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.first_regular_period_start_date_ = dt::date(2025, 2, 28);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.first_regular_period_start_date_.reset();
    p.last_regular_period_end_date_ = dt::date(2023, 12, 31);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.last_regular_period_end_date_.reset();
    p.first_period_start_date_ = dt::date(2024, 2, 1);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.first_period_start_date_.reset();
    p.max_periods_ = 2;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
}

TEST(Schedule, RejectsUnsupportedPaymentAndResetConfigurations)
{
    auto p = parameters({2024, 1, 31}, {2025, 1, 31});
    p.payments_.emplace();
    p.payments_->payment_frequency_ = dt::tenor("2M");
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.payments_->payment_frequency_ = dt::tenor("9M");
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.payments_->payment_frequency_ = dt::tenor("6M");
    p.stub_period_type_             = dt::stub_period_type_enum::SHORT_FINAL;
    p.termination_date_             = dt::date(2024, 12, 10);
    const dt::schedule stubbed(p);
    ASSERT_EQ(stubbed.payments().size(), 2);
    EXPECT_EQ(stubbed.payments().back().payment_date_, dt::date(2024, 12, 10));
    p.payments_.reset();
    p.resets_.emplace();
}
struct reference_input
{
    const char*                      name_;
    int                              start_;
    int                              end_;
    const char*                      frequency_;
    const char*                      roll_;
    dt::stub_period_type_enum        stub_;
    int                              first_regular_;
    int                              last_regular_;
    dt::business_day_convention_enum adjustment_;
};

constexpr reference_input reference_inputs[] = {
#define STRATA_SCHEDULE_INPUT(name, start, end, frequency, roll, stub, first, last, adjustment)    \
    {#name,                                                                                        \
        start,                                                                                     \
        end,                                                                                       \
        frequency,                                                                                 \
        roll,                                                                                      \
        dt::stub_period_type_enum::stub,                                                           \
        first,                                                                                     \
        last,                                                                                      \
        dt::business_day_convention_enum::adjustment},
#define STRATA_SCHEDULE_PERIOD(...)
#include "../Reference/strata/fixtures/schedules.inc"
#undef STRATA_SCHEDULE_PERIOD
#undef STRATA_SCHEDULE_INPUT
};

struct reference_period
{
    const char* name_;
    std::size_t index_;
    int         unadjusted_start_;
    int         unadjusted_end_;
    int         adjusted_start_;
    int         adjusted_end_;
    int         payment_;
    int         fixing_;
    double      fraction_;
};

constexpr reference_period reference_periods[] = {
#define STRATA_SCHEDULE_INPUT(...)
#define STRATA_SCHEDULE_PERIOD(                                                                    \
    name, index, unadj_start, unadj_end, adj_start, adj_end, payment, fixing, fraction)            \
    {#name, index, unadj_start, unadj_end, adj_start, adj_end, payment, fixing, fraction},
#include "../Reference/strata/fixtures/schedules.inc"
#undef STRATA_SCHEDULE_PERIOD
#undef STRATA_SCHEDULE_INPUT
};

dt::date unpack(int value)
{
    return dt::date(value / 10000, value / 100 % 100, value % 100);
}

TEST(StrataReference, SwapSchedules)
{
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    for (const auto& input : reference_inputs)
    {
        SCOPED_TRACE(input.name_);
        dt::schedule_parameters p;
        p.effective_date_   = unpack(input.start_);
        p.termination_date_ = unpack(input.end_);
        if (std::string_view(input.frequency_) != "T")
        {
            p.calculation_period_frequency_ = dt::tenor(input.frequency_);
        }
        p.roll_convention_  = roll_bdc(input.roll_);
        p.stub_period_type_ = input.stub_;
        if (input.first_regular_ != 0)
        {
            p.first_regular_period_start_date_ = unpack(input.first_regular_);
        }
        if (input.last_regular_ != 0)
        {
            p.last_regular_period_end_date_ = unpack(input.last_regular_);
        }
        p.calculation_period_dates_adjustments_ =
            dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                input.adjustment_, cal);
        p.day_count_fraction_ =
            dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
        p.payments_.emplace();
        p.payments_->payment_days_offset_ =
            dt::util::make_ptr_const<dt::business_day_convention_shift>(2, cal);
        p.resets_.emplace();
        p.resets_->fixing_dates_ =
            dt::util::make_ptr_const<dt::business_day_convention_shift>(-2, cal);
        const dt::schedule value(p);
        std::size_t        checked = 0;
        for (const auto& row : reference_periods)
        {
            if (std::string_view(row.name_) != input.name_)
            {
                continue;
            }
            SCOPED_TRACE(row.index_);
            ASSERT_LT(row.index_, value.periods().size());
            ASSERT_LT(row.index_, value.payments().size());
            const auto& actual = value.periods()[row.index_];
            EXPECT_EQ(actual.unadjusted_start_date_, unpack(row.unadjusted_start_));
            EXPECT_EQ(actual.unadjusted_end_date_, unpack(row.unadjusted_end_));
            EXPECT_EQ(actual.adjusted_start_date_, unpack(row.adjusted_start_));
            EXPECT_EQ(actual.adjusted_end_date_, unpack(row.adjusted_end_));
            EXPECT_EQ(value.payments()[row.index_].payment_date_, unpack(row.payment_));
            EXPECT_EQ(actual.reset_date_, unpack(row.adjusted_start_));
            EXPECT_EQ(actual.fixing_date_, unpack(row.fixing_));
            EXPECT_DOUBLE_EQ(actual.year_fraction_, row.fraction_);
            EXPECT_EQ(actual.payment_index_, row.index_);
            ++checked;
        }
        EXPECT_GT(checked, 0);
        EXPECT_EQ(checked, value.periods().size());
        EXPECT_EQ(checked, value.payments().size());
    }
}
}  // namespace
