// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "business_day_convention/business_day_convention_shift.h"
#include "calendar/calendar_single.h"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string_view>

namespace
{
namespace dt = datetime;

dt::schedule_parameters fx_parameters()
{
    dt::schedule_parameters p;
    p.effective_date_               = dt::date(2024, 1, 31);
    p.termination_date_             = dt::date(2025, 1, 31);
    p.calculation_period_frequency_ = dt::tenor("3M");
    p.roll_convention_              = dt::business_day_convention::from_string("EOM");
    p.payments_.emplace();
    return p;
}

TEST(Schedule, OptionalFxDatesLeaveVanillaSchedulesUnchanged)
{
    auto               p = fx_parameters();
    const dt::schedule original(p);
    EXPECT_TRUE(original.principal_exchanges().empty());
    for (const auto& payment : original.payments())
    {
        EXPECT_FALSE(payment.fx_reset_date_);
        EXPECT_FALSE(payment.fx_fixing_date_);
    }
    p.fx_resets_.emplace();
    const dt::schedule observed(p);
    EXPECT_EQ(observed.adjusted_dates(), original.adjusted_dates());
    EXPECT_TRUE(observed.principal_exchanges().empty());
    ASSERT_EQ(observed.payments().size(), original.payments().size());
    for (std::size_t i = 0; i < observed.payments().size(); ++i)
    {
        EXPECT_EQ(observed.payments()[i].payment_date_, original.payments()[i].payment_date_);
        EXPECT_EQ(
            observed.payments()[i].fx_reset_date_, original.periods()[i].adjusted_start_date_);
        EXPECT_EQ(observed.payments()[i].fx_fixing_date_, observed.payments()[i].fx_reset_date_);
        EXPECT_FALSE(observed.periods()[i].fixing_date_);
    }
    p.principal_exchanges_.emplace();
    EXPECT_TRUE(dt::schedule(p).principal_exchanges().empty());
}

TEST(Schedule, KnownInitialNotionalSkipsEntireFirstPaymentGroup)
{
    auto p                                   = fx_parameters();
    p.payments_.emplace().payment_frequency_ = dt::tenor("6M");
    p.fx_resets_.emplace();
    p.fx_resets_->initial_notional_known_ = true;
    const dt::schedule value(p);
    ASSERT_EQ(value.payments().size(), 2);
    EXPECT_FALSE(value.payments()[0].fx_reset_date_);
    EXPECT_FALSE(value.payments()[0].fx_fixing_date_);
    EXPECT_EQ(value.payments()[1].fx_reset_date_, dt::date(2024, 7, 31));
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
    exchanges.intermediate_exchange_days_offset_ = dt::business_day_convention_sequence::compose(
        dt::util::make_ptr_const<dt::business_day_convention_shift>(1, all_days),
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, settlement));
    const dt::schedule value(p);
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
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.fx_resets_.reset();
    p.principal_exchanges_.emplace();
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    p.payments_.emplace();
    p.fx_resets_.emplace();
    p.fx_resets_->fixing_relative_to_ = static_cast<dt::pay_relative_to_enum>(-1);
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
    // The anchor is validated even when the first (and only) FX reset is skipped.
    p.payments_->term_                    = true;
    p.fx_resets_->initial_notional_known_ = true;
    EXPECT_THROW((void)dt::schedule(p), std::invalid_argument);
}
}  // namespace
