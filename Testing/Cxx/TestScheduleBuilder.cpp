// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"
#include "schedule/schedule_parameters.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "calendar/calendar_single.h"

#include <gtest/gtest.h>

#include <stdexcept>
#include <type_traits>

namespace
{
namespace dt = datetime;

// The factory and the inherited conventions and dates must preserve aggregate initialization.
static_assert(std::is_aggregate_v<dt::schedule_parameters>);

TEST(ScheduleBuilder, FluentFxAndRateDatesUseIndependentPaymentGroups)
{
    const auto cal = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 4, 1}});
    const auto following = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING, cal);
    dt::payment_convention payments;
    payments.payment_frequency_ = dt::tenor("3M");
    dt::reset_convention resets;
    resets.fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-1B"), cal);
    dt::fx_reset_convention fx;
    fx.fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), cal);
    dt::principal_exchange_convention exchanges;
    exchanges.initial_exchange_      = true;
    exchanges.intermediate_exchange_ = true;
    exchanges.final_exchange_        = true;

    const auto parameters =
        dt::schedule_parameters::builder()
            .with_effective_date(dt::date(2024, 1, 31))
            .with_termination_date(dt::date(2025, 1, 31))
            .with_calculation_period_frequency(dt::tenor("1M"))
            .with_roll_convention(dt::business_day_convention::from_string("EOM"))
            .with_calculation_period_dates_roll_convention(following)
            .with_day_count_fraction(dt::util::make_ptr_const<dt::day_count_fraction>(
                dt::day_count_fraction_enum::ACT_360))
            .with_payments(payments)
            .with_resets(resets)
            .with_fx_resets(fx)
            .with_initial_notional_known(true)
            .with_principal_exchanges(exchanges)
            .create();
    const dt::schedule value(parameters);
    ASSERT_EQ(value.periods().size(), 12);
    ASSERT_EQ(value.payments().size(), 4);
    ASSERT_EQ(value.principal_exchanges().size(), 8);
    EXPECT_EQ(value.periods()[1].adjusted_end_date_, dt::date(2024, 4, 2));
    EXPECT_EQ(value.periods()[2].reset_periods_.front().fixing_date_, dt::date(2024, 3, 29));
    EXPECT_DOUBLE_EQ(value.periods()[1].year_fraction_, 33.0 / 360.0);
    EXPECT_EQ(value.payments()[0].period_count_, 3);
    EXPECT_FALSE(value.payments()[0].fx_fixing_date_);
    EXPECT_EQ(value.payments()[1].fx_fixing_date_, dt::date(2024, 4, 26));
    EXPECT_EQ(value.principal_exchanges()[1].fx_fixing_date_, std::nullopt);
    EXPECT_EQ(value.principal_exchanges()[2].fx_fixing_date_, dt::date(2024, 4, 26));
}

TEST(ScheduleBuilder, ReusingOrSeedingABuilderPreservesPreviousSnapshots)
{
    auto builder = dt::schedule_parameters::builder();
    builder.with_effective_date(dt::date(2024, 1, 31))
        .with_termination_date(dt::date(2025, 1, 31))
        .with_calculation_period_frequency(dt::tenor("3M"))
        .with_payments(dt::payment_convention{})
        .with_resets(dt::reset_convention{})
        .with_fx_resets(dt::fx_reset_convention{})
        .with_principal_exchanges(dt::principal_exchange_convention{});
    const auto original = builder.create();
    const auto term     = builder.with_effective_date(dt::tenor("2D"))
                          .with_termination_date(dt::tenor("1Y"))
                          .with_anchor_date(dt::date(2024, 1, 29))
                          .with_calculation_period_frequency(std::nullopt)
                          .with_roll_convention(nullptr)
                          .with_payments(std::nullopt)
                          .with_resets(std::nullopt)
                          .with_fx_resets(std::nullopt)
                          .with_principal_exchanges(std::nullopt)
                          .with_max_periods(1)
                          .create();
    const dt::schedule term_schedule(term);
    EXPECT_EQ(
        term_schedule.unadjusted_dates(), (std::vector<dt::date>{{2024, 1, 31}, {2025, 1, 31}}));
    // An unadjusted roll ("NONE") is no roll, so a term schedule accepts it.
    const auto unadjusted_roll =
        dt::schedule_parameters_builder(term)
            .with_roll_convention(dt::business_day_convention::from_string("NONE"))
            .create();
    EXPECT_EQ(dt::schedule(unadjusted_roll).unadjusted_dates(), term_schedule.unadjusted_dates());
    const auto regular_roll =
        dt::schedule_parameters_builder(term)
            .with_roll_convention(dt::business_day_convention::from_string("EOM"))
            .create();
    EXPECT_THROW(dt::schedule{regular_roll}, std::invalid_argument);
    EXPECT_TRUE(term_schedule.payments().empty());
    EXPECT_TRUE(term_schedule.principal_exchanges().empty());
    const dt::schedule original_schedule(original);
    EXPECT_EQ(original_schedule.periods().size(), 4);
    EXPECT_EQ(original_schedule.payments().size(), 4);
    EXPECT_TRUE(original_schedule.payments().front().fx_fixing_date_);
    const auto changed = dt::schedule_parameters_builder(original)
                             .with_termination_date(dt::date(2024, 7, 31))
                             .with_fx_resets(std::nullopt)
                             .create();
    EXPECT_EQ(dt::schedule(changed).periods().size(), 2);
    EXPECT_FALSE(dt::schedule(changed).payments().front().fx_fixing_date_);
    EXPECT_EQ(dt::schedule(original).periods().size(), 4);
}

TEST(ScheduleBuilder, ExplicitStubsAndEndpointOverridesRetainDayCountRules)
{
    const auto cal =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    const auto following = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING, cal);
    const auto preceding = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::PRECEDING, cal);
    const auto parameters =
        dt::schedule_parameters::builder()
            .with_effective_date(dt::date(2024, 7, 5))
            .with_termination_date(dt::date(2024, 10, 10))
            .with_calculation_period_frequency(dt::tenor("1M"))
            .with_roll_convention(dt::business_day_convention::from_string("EOM"))
            .with_stub_period_type(dt::stub_period_type_enum::NONE)
            .with_first_period_start_date(dt::date(2024, 6, 30))
            .with_first_regular_period_start_date(dt::date(2024, 7, 31))
            .with_last_regular_period_end_date(dt::date(2024, 9, 30))
            .with_calculation_period_dates_roll_convention(following)
            .with_effective_date_roll_convention(following)
            .with_first_period_start_date_roll_convention(preceding)
            .with_termination_date_roll_convention(
                dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                    dt::business_day_convention_enum::UNADJUSTED))
            .with_day_count_fraction(dt::util::make_ptr_const<dt::day_count_fraction>(
                dt::day_count_fraction_enum::ACT_360))
            .with_use_adjusted_dates_for_day_count(false)
            .with_max_periods(4)
            .create();
    const dt::schedule value(parameters);
    ASSERT_EQ(value.periods().size(), 4);
    EXPECT_EQ(value.adjusted_dates().front(), dt::date(2024, 6, 28));
    EXPECT_EQ(value.adjusted_dates()[2], dt::date(2024, 9, 2));
    EXPECT_EQ(value.adjusted_dates().back(), dt::date(2024, 10, 10));
    EXPECT_DOUBLE_EQ(value.periods().front().year_fraction_, 31.0 / 360.0);
}

TEST(ScheduleBuilder, ScheduleConstructionStillValidatesCreatedParameters)
{
    const auto defaults = dt::schedule_parameters::builder().create();
    EXPECT_THROW((void)dt::schedule(defaults), std::invalid_argument);
    auto builder = dt::schedule_parameters::builder();
    builder.with_effective_date(dt::date(2024, 1, 31))
        .with_termination_date(dt::date(2024, 12, 10))
        .with_calculation_period_frequency(dt::tenor("3M"))
        .with_roll_convention(dt::business_day_convention::from_string("EOM"))
        .with_stub_period_type(dt::stub_period_type_enum::SHORT_FINAL)
        .with_max_periods(3);
    EXPECT_THROW((void)dt::schedule(builder.create()), std::invalid_argument);
    EXPECT_EQ(dt::schedule(builder.with_max_periods(4).create()).periods().size(), 4);
    EXPECT_THROW(
        (void)dt::schedule(
            builder.with_payments(std::nullopt).with_fx_resets(dt::fx_reset_convention{}).create()),
        std::invalid_argument);
}
}  // namespace
