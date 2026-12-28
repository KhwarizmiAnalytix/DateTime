// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"
#include "schedule_terms.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar_single.h"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string_view>

namespace
{
namespace dt = datetime;

dt::testing::schedule_terms fx_parameters()
{
    dt::testing::schedule_terms p;
    p.effective_date_               = dt::date(2024, 1, 31);
    p.termination_date_             = dt::date(2025, 1, 31);
    p.calculation_period_frequency_ = dt::tenor("3M");
    p.roll_convention_              = dt::business_day_convention::from_string("EOM");
    p.payments_.emplace();
    return p;
}

TEST(Schedule, OptionalFxDatesLeaveVanillaSchedulesUnchanged)
{
    auto       p        = fx_parameters();
    const auto original = dt::testing::make_schedule(p);
    EXPECT_TRUE(original.principal_exchanges().empty());
    for (const auto& payment : original.payments())
    {
        EXPECT_FALSE(payment.fx_fixing_date_);
    }
    p.fx_resets_.emplace();
    const auto observed = dt::testing::make_schedule(p);
    EXPECT_EQ(observed.adjusted_dates(), original.adjusted_dates());
    EXPECT_TRUE(observed.principal_exchanges().empty());
    ASSERT_EQ(observed.payments().size(), original.payments().size());
    for (std::size_t i = 0; i < observed.payments().size(); ++i)
    {
        EXPECT_EQ(observed.payments()[i].payment_date_, original.payments()[i].payment_date_);
        EXPECT_EQ(
            observed.payments()[i].fx_fixing_date_, original.periods()[i].adjusted_start_date_);
        EXPECT_TRUE(observed.periods()[i].reset_periods_.empty());
    }
    p.principal_exchanges_.emplace();
    EXPECT_TRUE(dt::testing::make_schedule(p).principal_exchanges().empty());
}

TEST(Schedule, KnownInitialNotionalSkipsEntireFirstPaymentGroup)
{
    auto p                                   = fx_parameters();
    p.payments_.emplace().payment_frequency_ = dt::tenor("6M");
    p.fx_resets_.emplace();
    p.initial_notional_known_ = true;
    const auto value          = dt::testing::make_schedule(p);
    ASSERT_EQ(value.payments().size(), 2);
    EXPECT_FALSE(value.payments()[0].fx_fixing_date_);
    EXPECT_EQ(value.payments()[1].fx_fixing_date_, dt::date(2024, 7, 31));
    EXPECT_EQ(value.periods()[0].payment_index_, 0);
    EXPECT_EQ(value.periods()[1].payment_index_, 0);
    EXPECT_EQ(value.periods()[2].payment_index_, 1);
}

TEST(Schedule, InterimPrincipalDatesHaveIndependentOffsetsAndCalendars)
{
    auto p = fx_parameters();
    p.fx_resets_.emplace();
    p.principal_exchanges_.emplace();
    auto& exchanges             = *p.principal_exchanges_;
    exchanges.initial_exchange_ = exchanges.intermediate_exchange_ = exchanges.final_exchange_ =
        true;
    const auto all_days   = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::NONE);
    const auto settlement = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 5, 1}});
    exchanges.intermediate_exchange_roll_convention_ =
        dt::business_day_convention_sequence::compose(
            dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("1B"), all_days),
            dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                dt::business_day_convention_enum::FOLLOWING, settlement));
    const auto value = dt::testing::make_schedule(p);
    ASSERT_EQ(value.principal_exchanges().size(), 8);
    EXPECT_EQ(value.principal_exchanges()[0].payment_date_, dt::date(2024, 1, 31));
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 4, 30));
    EXPECT_EQ(value.principal_exchanges()[1].type_,
        dt::principal_exchange_type_enum::INTERMEDIATE_RETURN);
    EXPECT_EQ(value.principal_exchanges()[1].payment_date_, dt::date(2024, 5, 2));
    EXPECT_EQ(value.principal_exchanges()[1].fx_fixing_date_, dt::date(2024, 1, 31));
    EXPECT_EQ(
        value.principal_exchanges()[2].type_, dt::principal_exchange_type_enum::INTERMEDIATE_RESET);
    EXPECT_EQ(value.principal_exchanges()[2].payment_date_, dt::date(2024, 5, 2));
    EXPECT_EQ(value.principal_exchanges()[2].fx_fixing_date_, dt::date(2024, 4, 30));
    EXPECT_EQ(value.principal_exchanges().back().payment_date_, dt::date(2025, 1, 31));
}

TEST(Schedule, FxConfigurationRequiresPaymentsAndAValidAnchor)
{
    auto p = fx_parameters();
    p.payments_.reset();
    p.fx_resets_.emplace();
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.fx_resets_.reset();
    p.principal_exchanges_.emplace();
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.payments_.emplace();
    p.fx_resets_.emplace();
    p.fx_resets_->fixing_relative_to_ = static_cast<dt::pay_relative_to_enum>(-1);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    // The anchor is validated even when the first (and only) FX reset is skipped.
    p.payments_->payment_term_ = true;
    p.initial_notional_known_  = true;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Schedule, FxAndRateDatesUseIndependentPaymentGroups)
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

    dt::testing::schedule_terms parameters;
    parameters.effective_date_               = dt::date(2024, 1, 31);
    parameters.termination_date_             = dt::date(2025, 1, 31);
    parameters.calculation_period_frequency_ = dt::tenor("1M");
    parameters.roll_convention_              = dt::business_day_convention::from_string("EOM");
    parameters.calculation_period_dates_roll_convention_ = following;
    parameters.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    parameters.payments_               = payments;
    parameters.resets_                 = resets;
    parameters.fx_resets_              = fx;
    parameters.initial_notional_known_ = true;
    parameters.principal_exchanges_    = exchanges;
    const auto value                   = dt::testing::make_schedule(parameters);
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
}  // namespace
