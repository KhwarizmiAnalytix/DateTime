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

dt::date fx_unpack(int value)
{
    return {value / 10000, value / 100 % 100, value % 100};
}

std::optional<dt::date> fx_optional_date(int value)
{
    return value == 0 ? std::nullopt : std::optional<dt::date>(fx_unpack(value));
}

TEST(StrataReference, FxResetSchedules)
{
    const auto accrual_cal = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 4, 1}});
    const auto payment_cal = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 5, 2}, {2024, 7, 2}});
    const auto fx_cal = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::FRIDAY_SATURDAY, std::vector<dt::date>{{2024, 1, 29}, {2024, 4, 29}});
    const auto all_days = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::NONE);
    std::optional<dt::schedule> value;
    std::string_view            case_name;
    std::size_t                 checked_accruals  = 0;
    std::size_t                 checked_payments  = 0;
    std::size_t                 checked_exchanges = 0;
    std::size_t                 checked_cases     = 0;
    auto                        check_coverage    = [&]()
    {
        SCOPED_TRACE(case_name);
        if (value)
        {
            EXPECT_EQ(checked_accruals, value->periods().size());
            EXPECT_EQ(checked_payments, value->payments().size());
            EXPECT_EQ(checked_exchanges, value->principal_exchanges().size());
        }
    };
    auto begin_case = [&](std::string_view          name,
                          int                       start,
                          int                       end,
                          const char*               accrual,
                          std::string_view          payment,
                          dt::stub_period_type_enum stub,
                          bool                      end_fixing,
                          int                       lag,
                          bool                      business_days,
                          bool                      known,
                          int                       flags,
                          bool                      pay_at_start,
                          bool                      fx)
    {
        check_coverage();
        case_name = name;
        SCOPED_TRACE(case_name);
        auto p                          = fx_parameters();
        p.effective_date_               = fx_unpack(start);
        p.termination_date_             = fx_unpack(end);
        p.calculation_period_frequency_ = dt::tenor(accrual);
        p.stub_period_type_             = stub;
        p.calculation_period_dates_adjustments_ =
            dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                dt::business_day_convention_enum::FOLLOWING, accrual_cal);
        if (payment == "T")
        {
            p.payments_->term_ = true;
        }
        else
        {
            p.payments_->payment_frequency_ = dt::tenor(std::string(payment));
        }
        p.payments_->pay_relative_to_ =
            pay_at_start ? dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                         : dt::pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
        p.payments_->payment_days_offset_ =
            dt::util::make_ptr_const<dt::business_day_convention_shift>(2, payment_cal);
        p.resets_.emplace();
        p.resets_->fixing_dates_ =
            dt::util::make_ptr_const<dt::business_day_convention_shift>(-1, accrual_cal);
        if (fx)
        {
            p.fx_resets_.emplace();
            p.fx_resets_->fixing_relative_to_ =
                end_fixing ? dt::pay_relative_to_enum::CALCULATION_PERIOD_END_DATE
                           : dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
            p.fx_resets_->fixing_days_offset_ = dt::business_day_convention_sequence::compose(
                dt::util::make_ptr_const<dt::business_day_convention_shift>(
                    lag, business_days ? fx_cal : all_days),
                dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                    dt::business_day_convention_enum::FOLLOWING, fx_cal));
            p.fx_resets_->initial_notional_known_ = known;
        }
        p.principal_exchanges_.emplace();
        p.principal_exchanges_->initial_exchange_      = (flags & 1) != 0;
        p.principal_exchanges_->intermediate_exchange_ = (flags & 2) != 0;
        p.principal_exchanges_->final_exchange_        = (flags & 4) != 0;
        value.emplace(p);
        checked_accruals = checked_payments = checked_exchanges = 0;
        ++checked_cases;
    };
    auto check_accrual = [&](std::size_t index, int start, int end, int fixing)
    {
        SCOPED_TRACE(case_name);
        SCOPED_TRACE(index);
        ASSERT_TRUE(value);
        ASSERT_LT(index, value->periods().size());
        const auto& period = value->periods()[index];
        EXPECT_EQ(period.adjusted_start_date_, fx_unpack(start));
        EXPECT_EQ(period.adjusted_end_date_, fx_unpack(end));
        EXPECT_EQ(period.fixing_date_, fx_optional_date(fixing));
        EXPECT_EQ(index, checked_accruals++);
    };
    auto check_payment = [&](std::size_t index,
                             std::size_t first,
                             std::size_t count,
                             int         payment,
                             int         reset,
                             int         fixing)
    {
        SCOPED_TRACE(case_name);
        SCOPED_TRACE(index);
        ASSERT_TRUE(value);
        ASSERT_LT(index, value->payments().size());
        const auto& period = value->payments()[index];
        EXPECT_EQ(period.first_period_, first);
        EXPECT_EQ(period.period_count_, count);
        EXPECT_EQ(period.payment_date_, fx_unpack(payment));
        EXPECT_EQ(period.fx_reset_date_, fx_optional_date(reset));
        EXPECT_EQ(period.fx_fixing_date_, fx_optional_date(fixing));
        for (std::size_t i = first; i < first + count; ++i)
        {
            ASSERT_LT(i, value->periods().size());
            EXPECT_EQ(value->periods()[i].payment_index_, index);
        }
        EXPECT_EQ(index, checked_payments++);
    };
    auto check_exchange = [&](std::size_t                      index,
                              std::size_t                      payment_index,
                              dt::principal_exchange_type_enum type,
                              int                              payment,
                              int                              fixing)
    {
        SCOPED_TRACE(case_name);
        SCOPED_TRACE(index);
        ASSERT_TRUE(value);
        ASSERT_LT(index, value->principal_exchanges().size());
        const auto& event = value->principal_exchanges()[index];
        EXPECT_EQ(event.payment_index_, payment_index);
        EXPECT_EQ(event.type_, type);
        EXPECT_EQ(event.payment_date_, fx_unpack(payment));
        EXPECT_EQ(event.fx_fixing_date_, fx_optional_date(fixing));
        EXPECT_EQ(index, checked_exchanges++);
    };

#define STRATA_FX_INPUT(name,                                                                      \
    start,                                                                                         \
    end,                                                                                           \
    accrual,                                                                                       \
    payment,                                                                                       \
    stub,                                                                                          \
    end_fixing,                                                                                    \
    lag,                                                                                           \
    business,                                                                                      \
    known,                                                                                         \
    flags,                                                                                         \
    pay_start,                                                                                     \
    fx)                                                                                            \
    begin_case(#name,                                                                              \
        start,                                                                                     \
        end,                                                                                       \
        accrual,                                                                                   \
        payment,                                                                                   \
        dt::stub_period_type_enum::stub,                                                           \
        end_fixing,                                                                                \
        lag,                                                                                       \
        business,                                                                                  \
        known,                                                                                     \
        flags,                                                                                     \
        pay_start,                                                                                 \
        fx);
#define STRATA_FX_ACCRUAL(name, index, start, end, fixing) check_accrual(index, start, end, fixing);
#define STRATA_FX_PAYMENT(name, index, first, count, payment, reset, fixing)                       \
    check_payment(index, first, count, payment, reset, fixing);
#define STRATA_FX_EXCHANGE(name, index, period, type, payment, fixing)                             \
    check_exchange(index, period, dt::principal_exchange_type_enum::type, payment, fixing);
#include "../Reference/strata/fixtures/fx_schedules.inc"
#undef STRATA_FX_EXCHANGE
#undef STRATA_FX_PAYMENT
#undef STRATA_FX_ACCRUAL
#undef STRATA_FX_INPUT
    check_coverage();
    EXPECT_GT(checked_cases, 0);
}
}  // namespace
