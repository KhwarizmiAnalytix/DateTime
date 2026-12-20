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

TEST(Schedule, CombineEqualAdjustedDatesJoinsCollapsedPeriods)
{
    const auto following = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING,
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    // Friday to Tuesday daily: Saturday and Sunday both adjust to Monday.
    auto p                                  = parameters({2024, 1, 5}, {2024, 1, 9}, "1D", "NONE");
    p.calculation_period_dates_adjustments_ = following;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.combine_equal_adjusted_dates_ = true;
    const dt::schedule combined(p);
    // Of two boundaries that adjust to one date the earlier is dropped.
    EXPECT_EQ(combined.unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 5}, {2024, 1, 8}, {2024, 1, 9}}));
    EXPECT_EQ(combined.adjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 5}, {2024, 1, 8}, {2024, 1, 9}}));
    ASSERT_EQ(combined.periods().size(), 2U);
    // A stated regular boundary that is dropped no longer names a stub.
    p.first_regular_period_start_date_ = dt::date(2024, 1, 6);
    EXPECT_EQ(dt::schedule(p).unadjusted_dates(), combined.unadjusted_dates());
    // Boundaries that all adjust to one date are still rejected.
    p                                       = parameters({2024, 1, 6}, {2024, 1, 7}, "1D", "NONE");
    p.calculation_period_dates_adjustments_ = following;
    p.combine_equal_adjusted_dates_         = true;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    // The builder sets the same flag.
    EXPECT_TRUE(dt::schedule_parameters::builder()
            .with_combine_equal_adjusted_dates(true)
            .create()
            .combine_equal_adjusted_dates_);
}

TEST(Schedule, StubByPeriodLengthIgnoresARegularBoundaryOfRegularLength)
{
    auto p                          = parameters({2024, 1, 31}, {2024, 7, 31});
    p.last_regular_period_end_date_ = dt::date(2024, 4, 30);
    // By default a period a stated regular boundary names is a stub.
    EXPECT_TRUE(dt::schedule(p).periods().back().is_stub_);
    p.stub_by_period_length_ = true;
    EXPECT_FALSE(dt::schedule(p).periods().back().is_stub_);
    p.last_regular_period_end_date_.reset();
    p.first_regular_period_start_date_ = dt::date(2024, 4, 30);
    EXPECT_FALSE(dt::schedule(p).periods().front().is_stub_);
    // A period shorter than a frequency step stays a stub.
    p.effective_date_ = dt::date(2024, 2, 15);
    EXPECT_TRUE(dt::schedule(p).periods().front().is_stub_);
    EXPECT_FALSE(dt::schedule(p).periods().back().is_stub_);
    EXPECT_TRUE(dt::schedule_parameters::builder()
            .with_stub_by_period_length(true)
            .create()
            .stub_by_period_length_);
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

dt::schedule_parameters per_period_resets(
    dt::date start, dt::date end, const char* accrual, const char* reset, const char* roll = "15")
{
    auto            p = parameters(start, end, accrual, roll);
    dt::reset_dates resets;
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
    const dt::schedule four(per_period_resets({2024, 1, 15}, {2025, 1, 15}, "6M", "4M"));
    EXPECT_EQ(reset_intervals(four.periods()[0]),
        (std::vector<interval>{{{2024, 1, 15}, {2024, 5, 15}}, {{2024, 5, 15}, {2024, 7, 15}}}));
    EXPECT_EQ(reset_intervals(four.periods()[1]),
        (std::vector<interval>{{{2024, 7, 15}, {2024, 11, 15}}, {{2024, 11, 15}, {2025, 1, 15}}}));
    // A reset longer than its accrual observes once, anchored on that accrual.
    const dt::schedule year(per_period_resets({2024, 1, 15}, {2024, 7, 15}, "3M", "12M"));
    EXPECT_EQ(reset_intervals(year.periods()[1]),
        (std::vector<interval>{{{2024, 4, 15}, {2024, 7, 15}}}));
    // A reset of the accrual frequency, 12M against 1Y, observes once per accrual.
    const dt::schedule annual(per_period_resets({2024, 1, 15}, {2026, 1, 15}, "1Y", "12M"));
    EXPECT_EQ(annual.periods()[0].reset_periods_.size(), 1U);
    // Weekly resets of a month-based accrual start on the accrual's own weekday.
    const dt::schedule weekly(per_period_resets({2024, 1, 3}, {2024, 3, 3}, "1M", "1W", "3"));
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
    const dt::schedule stub(p);
    ASSERT_TRUE(stub.periods().back().is_stub_);
    EXPECT_EQ(stub.periods().back().reset_periods_.size(), 1U);
    EXPECT_GT(stub.periods().front().reset_periods_.size(), 1U);
    // The initial fixing rule replaces the first observation's fixing only.
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    p.resets_->initial_fixing_dates_ =
        dt::util::make_ptr_const<dt::business_day_convention_shift>(-1, cal);
    const dt::schedule shifted(p);
    const auto&        first = shifted.periods().front().reset_periods_;
    EXPECT_EQ(first[0].fixing_date_, dt::date(2024, 1, 12));
    EXPECT_EQ(first[1].fixing_date_, first[1].reset_date_);
    // Month-based resets need month-based accruals; leg-wide terms are not per period.
    EXPECT_THROW((void)dt::schedule(per_period_resets({2024, 1, 15}, {2024, 5, 15}, "2W", "1M")),
        std::invalid_argument);
    p.resets_->term_ = true;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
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

dt::schedule_parameters grouped(dt::date start, dt::date end, const char* payment)
{
    auto p                   = parameters(start, end, "3M", "7");
    p.stub_by_period_length_ = true;
    dt::payment_dates payments;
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
    EXPECT_EQ(groups_of(dt::schedule(p)), (groups{{0, 2}, {2, 1}}));
    EXPECT_EQ(dt::schedule(p).payments().back().payment_date_, dt::date(2024, 10, 7));
    p.payments_->group_calculation_periods_ = false;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    // After an initial stub the partial group comes first, and the stub is paid alone.
    p                                  = grouped({2024, 2, 20}, {2025, 1, 7}, "6M");
    p.first_regular_period_start_date_ = dt::date(2024, 4, 7);
    EXPECT_EQ(groups_of(dt::schedule(p)), (groups{{0, 1}, {1, 1}, {2, 2}}));
    // Stated boundaries select calculation boundaries and enclose whole groups.
    p = grouped({2024, 1, 7}, {2025, 1, 7}, "6M");
    ASSERT_TRUE(p.payments_.has_value());
    p.payments_->first_payment_date_        = dt::date(2024, 4, 7);
    p.payments_->last_regular_payment_date_ = dt::date(2024, 10, 7);
    EXPECT_EQ(groups_of(dt::schedule(p)), (groups{{0, 1}, {1, 2}, {3, 1}}));
    p.payments_->last_regular_payment_date_ = dt::date(2024, 7, 7);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    // A payment frequency must be a multiple of the accrual frequency.
    p = grouped({2024, 1, 7}, {2025, 1, 7}, "4M");
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
}

TEST(Schedule, PaymentCalendarOffsetPrecedesTheDaysOffset)
{
    auto p = grouped({2024, 1, 7}, {2024, 7, 7}, "3M");
    ASSERT_TRUE(p.payments_.has_value());
    p.payments_->payment_calendar_offset_ = dt::tenor("1M");
    const dt::schedule shifted(p);
    EXPECT_EQ(shifted.payments().front().payment_date_, dt::date(2024, 5, 7));
    EXPECT_EQ(shifted.payments().front().base_date_, dt::date(2024, 4, 7));
    // 7 June 2024 is a Friday; one business day later is Monday 10 June.
    p.payments_->payment_days_offset_ = dt::util::make_ptr_const<dt::business_day_convention_shift>(
        1, dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY));
    p.payments_->payment_calendar_offset_ = dt::tenor("2M");
    EXPECT_EQ(dt::schedule(p).payments().front().payment_date_, dt::date(2024, 6, 10));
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
