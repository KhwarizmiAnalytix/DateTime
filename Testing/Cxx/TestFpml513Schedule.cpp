// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"
#include "schedule_terms.h"
#include "tenor/market_tenor.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

namespace
{
namespace dt = datetime;

auto calendar()
{
    return dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
}

dt::testing::schedule_terms parameters()
{
    dt::testing::schedule_terms result;
    result.effective_date_               = dt::date(2024, 1, 31);
    result.termination_date_             = dt::date(2025, 1, 31);
    result.calculation_period_frequency_ = dt::tenor("3M");
    result.roll_convention_              = dt::business_day_convention::from_string("EOM");
    result.payments_                     = dt::payment_convention{};
    return result;
}

// PRECEDING on the calendar: every business day resets.
dt::ptr_const<dt::business_day_convention> daily_roll()
{
    return dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::PRECEDING, calendar());
}

dt::ptr_const<dt::business_day_convention> cut_off(int days)
{
    return dt::util::make_ptr_const<dt::business_day_convention_offset>(
        dt::tenor(days, dt::tenor_unit_enum::BUSINESS_DAY), calendar());
}

dt::ptr_const<dt::business_day_convention> offset(
    const dt::tenor& amount, const dt::ptr_const<dt::calendar>& days = nullptr)
{
    return dt::util::make_ptr_const<dt::business_day_convention_offset>(amount, days);
}

dt::payment_convention& payment_terms(dt::testing::schedule_terms& parameters)
{
    if (!parameters.payments_)
    {
        throw std::logic_error("Test fixture requires payment terms");
    }
    return *parameters.payments_;
}

TEST(Fpml513Schedule, RelativeDateReferencesResolveForwardChainsAndIndependentCalendars)
{
    const auto                   cal = calendar();
    dt::relative_date_convention effective;
    effective.reference_ = "spotDate";
    effective.offset_roll_convention_ =
        offset(dt::tenor(2, dt::tenor_unit_enum::BUSINESS_DAY), cal);
    dt::relative_date_convention spot;
    spot.reference_              = "tradeDate";
    spot.offset_roll_convention_ = offset(dt::tenor("1D"));
    dt::relative_date_convention termination;
    termination.reference_              = "effectiveDate";
    termination.offset_roll_convention_ = offset(dt::tenor("1Y"));
    dt::testing::schedule_terms p;
    p.effective_date_   = effective;
    p.termination_date_ = termination;
    p.reference_dates_  = {{"spotDate", spot}, {"tradeDate", dt::date(2024, 1, 5)}};
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 9}, {2025, 1, 9}}));
    auto  adjusted = p;
    auto& rule     = std::get<dt::relative_date_convention>(adjusted.effective_date_);
    rule.offset_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    rule.relative_date_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("1B"), cal);
    EXPECT_EQ(
        dt::testing::make_schedule(adjusted).unadjusted_dates().front(), dt::date(2024, 1, 9));
}

TEST(Fpml513Schedule, RelativeDatesResolveMonthlyImmButRejectSettlementAndContractLabels)
{
    dt::relative_date_convention end;
    end.reference_              = "effectiveDate";
    end.offset_roll_convention_ = offset(dt::market_tenor("2IM").get<dt::imm_tenor>().months());
    dt::testing::schedule_terms p;
    p.effective_date_   = dt::date(2027, 1, 31);
    p.termination_date_ = end;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates().back(), dt::date(2027, 3, 31));
    // March 31 rolls to June 20 under IMMCDS. Rolling to March 17 first would give March 20.
    end.offset_roll_convention_ = dt::business_day_convention_sequence::compose(
        end.offset_roll_convention_, dt::business_day_convention::from_string("IMMCDS"));
    p.termination_date_ = end;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates().back(), dt::date(2027, 6, 20));
    for (const auto* label : {"ON", "TN", "SN", "SPOT", "H27"})
    {
        EXPECT_THROW((void)dt::tenor(label), std::invalid_argument) << label;
    }
}

TEST(Fpml513Schedule, RelativeDateErrorsRejectCyclesMissingReferencesAndOverflow)
{
    auto                         p = parameters();
    dt::relative_date_convention rule;
    rule.reference_   = "missing";
    p.effective_date_ = rule;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.reference_dates_["missing"] = rule;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    rule.reference_     = "terminationDate";
    p.effective_date_   = rule;
    rule.reference_     = "effectiveDate";
    p.termination_date_ = rule;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p               = parameters();
    rule.reference_ = "effectiveDate";
    rule.offset_roll_convention_ =
        offset(dt::tenor(std::numeric_limits<int>::max(), dt::tenor_unit_enum::YEAR));
    p.termination_date_ = rule;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    // A business-day offset cannot be built without its calendar.
    EXPECT_THROW(
        (void)offset(dt::tenor(1, dt::tenor_unit_enum::BUSINESS_DAY)), std::invalid_argument);
}

TEST(Fpml513Schedule, RelativeOffsetsReferenceAdjustedEndpointsAndCheckCachedDates)
{
    dt::testing::schedule_terms p;
    p.effective_date_ = dt::date(2024, 6, 29);
    p.effective_date_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, calendar());
    dt::relative_date_convention end;
    end.reference_              = "effectiveDate";
    end.offset_roll_convention_ = offset(dt::tenor("1M"));
    end.adjusted_date_          = dt::date(2024, 8, 1);
    p.termination_date_         = end;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates().back(), dt::date(2024, 8, 1));
    end.adjusted_date_  = dt::date(2024, 7, 29);
    p.termination_date_ = end;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.termination_date_ = dt::tenor("1M");
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates().back(), dt::date(2024, 7, 29));

    dt::relative_date_convention start;
    start.reference_                = "tradeDate";
    start.offset_roll_convention_   = p.effective_date_roll_convention_;
    p.reference_dates_["tradeDate"] = dt::date(2024, 6, 29);
    p.effective_date_               = start;
    p.effective_date_roll_convention_.reset();
    const auto other_calendar = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 7, 1}});
    p.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, other_calendar);
    end.adjusted_date_.reset();
    p.termination_date_ = end;
    EXPECT_EQ(dt::testing::make_schedule(p).adjusted_dates().front(), dt::date(2024, 7, 1));
}

TEST(Fpml513Schedule, DateControlsRetainChronoRangeWithoutDebugOnlyTenorRestrictions)
{
    auto p              = parameters();
    p.effective_date_   = dt::date(1500, 1, 31);
    p.termination_date_ = dt::date(1501, 1, 31);
    EXPECT_EQ(dt::testing::make_schedule(p).periods().size(), 4);
    dt::relative_date_convention termination;
    termination.reference_              = "effectiveDate";
    termination.offset_roll_convention_ = offset(dt::tenor(1, dt::tenor_unit_enum::YEAR));
    p.termination_date_                 = termination;
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates().back(), dt::date(1501, 1, 31));
}

TEST(Fpml513Schedule, ExplicitCashflowDatesRetainAuthoritativeAdjustedDates)
{
    dt::testing::schedule_terms p;
    p.effective_date_            = dt::date(2024, 1, 1);
    p.termination_date_          = dt::date(2024, 3, 1);
    p.explicit_unadjusted_dates_ = {{2024, 1, 1}, {2024, 1, 20}, {2024, 3, 1}};
    p.explicit_adjusted_dates_   = {{2024, 1, 2}, {2024, 1, 22}, {2024, 3, 1}};
    p.payments_                  = dt::payment_convention{};
    const auto value             = dt::testing::make_schedule(p);
    EXPECT_EQ(value.periods().size(), 2);
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 1, 22));
    auto invalid = p;
    invalid.explicit_adjusted_dates_.pop_back();
    EXPECT_THROW((void)dt::testing::make_schedule(invalid), std::invalid_argument);
    invalid                               = p;
    invalid.explicit_unadjusted_dates_[1] = dt::date(2023, 12, 31);
    EXPECT_THROW((void)dt::testing::make_schedule(invalid), std::invalid_argument);
}

TEST(Fpml513Schedule, ExplicitPaymentStubsGroupWholeAccrualsAtUnadjustedAnchors)
{
    auto p                              = parameters();
    p.effective_date_                   = dt::date(2024, 1, 10);
    p.termination_date_                 = dt::date(2025, 1, 10);
    p.calculation_period_frequency_     = dt::tenor("1M");
    p.first_regular_period_start_date_  = dt::date(2024, 1, 31);
    p.last_regular_period_end_date_     = dt::date(2024, 12, 31);
    payment_terms(p).payment_frequency_ = dt::tenor("3M");
    p.first_payment_date_               = dt::date(2024, 4, 30);
    p.last_regular_payment_date_        = dt::date(2024, 10, 31);
    const auto value                    = dt::testing::make_schedule(p);
    ASSERT_EQ(value.payments().size(), 4);
    EXPECT_EQ(value.payments()[0].period_count_, 4);
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 4, 30));
    EXPECT_EQ(value.payments()[3].payment_date_, dt::date(2025, 1, 10));
    EXPECT_EQ(value.payments()[3].period_count_, 3);
    EXPECT_TRUE(value.periods().front().is_stub_);
    EXPECT_TRUE(value.periods().back().is_stub_);
    EXPECT_FALSE(value.periods()[1].is_stub_);
    p.first_payment_date_ = dt::date(2024, 4, 15);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Fpml513Schedule, ResetValuationAndLastPricingPaymentReferencesAreDistinct)
{
    auto p = parameters();
    p.resets_.emplace();
    p.resets_->reset_relative_to_ = dt::pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    p.resets_->reset_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-1B"), calendar());
    payment_terms(p).pay_relative_to_ = dt::pay_relative_to_enum::RESET_DATE;
    EXPECT_EQ(dt::testing::make_schedule(p).payments()[0].payment_date_, dt::date(2024, 4, 29));
    payment_terms(p).payment_frequency_ = dt::tenor("6M");
    for (const auto basis : {dt::pay_relative_to_enum::RESET_DATE,
             dt::pay_relative_to_enum::VALUATION_DATE,
             dt::pay_relative_to_enum::LAST_PRICING_DATE})
    {
        payment_terms(p).pay_relative_to_ = basis;
        p.payment_reference_dates_        = {{2024, 8, 1}, {2025, 2, 3}};
        const auto value                  = dt::testing::make_schedule(p);
        EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 8, 1));
        EXPECT_EQ(value.payments()[1].payment_date_, dt::date(2025, 2, 3));
    }
    p.payment_reference_dates_.clear();
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Fpml513Schedule, AdvancePaymentStubDatesIdentifyStartsRatherThanGroupEnds)
{
    auto p                              = parameters();
    p.termination_date_                 = dt::date(2024, 11, 15);
    p.calculation_period_frequency_     = dt::tenor("1M");
    p.last_regular_period_end_date_     = dt::date(2024, 10, 31);
    payment_terms(p).payment_frequency_ = dt::tenor("3M");
    payment_terms(p).pay_relative_to_   = dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    p.first_payment_date_               = dt::date(2024, 1, 31);
    p.last_regular_payment_date_        = dt::date(2024, 7, 31);
    const auto value                    = dt::testing::make_schedule(p);
    ASSERT_EQ(value.payments().size(), 4);
    EXPECT_EQ(value.payments()[0].payment_date_, dt::date(2024, 1, 31));
    EXPECT_EQ(value.payments()[2].payment_date_, dt::date(2024, 7, 31));
    EXPECT_EQ(value.payments()[3].payment_date_, dt::date(2024, 10, 31));
    EXPECT_EQ(value.payments()[3].period_count_, 1);
}

TEST(Fpml513Schedule, DailyObservationsCarryWeekendWeightsAndCutOffOnlyAtPaymentEnd)
{
    auto p                          = parameters();
    p.effective_date_               = dt::date(2024, 1, 8);
    p.termination_date_             = dt::date(2024, 1, 22);
    p.calculation_period_frequency_ = dt::tenor("1W");
    p.roll_convention_.reset();
    payment_terms(p).payment_term_ = true;
    p.resets_.emplace();
    p.resets_->reset_frequency_       = dt::tenor("1D");
    p.resets_->reset_roll_convention_ = daily_roll();
    p.resets_->fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), calendar());
    p.initial_fixing_date_                   = dt::date(2024, 1, 4);
    p.resets_->rate_cut_off_roll_convention_ = cut_off(-2);
    const auto  value                        = dt::testing::make_schedule(p);
    const auto& first                        = value.periods()[0].reset_periods_;
    const auto& second                       = value.periods()[1].reset_periods_;
    ASSERT_EQ(first.size(), 5);
    ASSERT_EQ(second.size(), 5);
    EXPECT_EQ(first.front().fixing_date_, dt::date(2024, 1, 4));
    EXPECT_EQ(first.back().fixing_date_, dt::date(2024, 1, 10));
    EXPECT_EQ((first.back().end_date_ - first.back().start_date_).count(), 3);
    EXPECT_EQ(second[3].reset_date_, dt::date(2024, 1, 18));
    EXPECT_EQ(second[4].reset_date_, dt::date(2024, 1, 19));
    EXPECT_EQ(second[3].fixing_date_, dt::date(2024, 1, 16));
    EXPECT_EQ(second[4].fixing_date_, dt::date(2024, 1, 16));
}

TEST(Fpml513Schedule, InitialFixingRuleAndTermResetAreAppliedOnceForTheLeg)
{
    auto p = parameters();
    p.resets_.emplace();
    p.resets_->term_ = true;
    p.resets_->initial_fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-3B"), calendar());
    const auto value = dt::testing::make_schedule(p);
    ASSERT_EQ(value.periods().size(), 4);
    for (const auto& period : value.periods())
    {
        ASSERT_EQ(period.reset_periods_.size(), 1);
        EXPECT_EQ(period.reset_periods_.front().reset_date_, dt::date(2024, 1, 31));
        EXPECT_EQ(period.reset_periods_.front().fixing_date_, dt::date(2024, 1, 26));
    }
    p.resets_->term_            = false;
    p.resets_->reset_frequency_ = dt::tenor("1M");
    EXPECT_EQ(dt::testing::make_schedule(p).periods()[0].reset_periods_.size(), 3);
    EXPECT_EQ(dt::testing::make_schedule(p).periods()[1].reset_periods_.front().fixing_date_,
        dt::date(2024, 4, 30));
}

TEST(Fpml513Schedule, WeeklyResetsUseTheRequestedWeekdayAndResolvedAuctionDates)
{
    auto p                          = parameters();
    p.effective_date_               = dt::date(2024, 1, 8);
    p.termination_date_             = dt::date(2024, 1, 22);
    p.calculation_period_frequency_ = dt::tenor("2W");
    p.roll_convention_.reset();
    p.resets_.emplace();
    p.resets_->reset_frequency_       = dt::tenor("1W");
    p.resets_->reset_roll_convention_ = dt::business_day_convention::from_string("(NEXT_TUE)");
    const auto weekly                 = dt::testing::make_schedule(p);
    ASSERT_EQ(weekly.periods()[0].reset_periods_.size(), 3);
    EXPECT_EQ(weekly.periods()[0].reset_periods_[0].reset_date_, dt::date(2024, 1, 2));
    EXPECT_EQ(weekly.periods()[0].reset_periods_[1].reset_date_, dt::date(2024, 1, 9));
    p.resets_->reset_roll_convention_.reset();
    p.explicit_reset_dates_ = {{2024, 1, 8}, {2024, 1, 16}};
    const auto auctions     = dt::testing::make_schedule(p);
    ASSERT_EQ(auctions.periods()[0].reset_periods_.size(), 2);
    EXPECT_EQ(auctions.periods()[0].reset_periods_[1].reset_date_, dt::date(2024, 1, 16));
}

TEST(Fpml513Schedule, MonthlyResetGridPreservesMonthEndsAcrossAccrualsAndSharesCoarserFixings)
{
    auto p = parameters();
    p.resets_.emplace();
    p.resets_->reset_frequency_ = dt::tenor("1M");
    const auto monthly          = dt::testing::make_schedule(p);
    for (const auto& period : monthly.periods())
    {
        EXPECT_EQ(period.reset_periods_.size(), 3);
    }
    EXPECT_EQ(monthly.periods()[1].reset_periods_[1].reset_date_, dt::date(2024, 5, 31));
    p.resets_->reset_frequency_ = dt::tenor("6M");
    p.initial_fixing_date_      = dt::date(2024, 1, 20);
    const auto coarser          = dt::testing::make_schedule(p);
    EXPECT_EQ(coarser.periods()[0].reset_periods_.front().fixing_date_, dt::date(2024, 1, 20));
    EXPECT_EQ(coarser.periods()[1].reset_periods_.front().fixing_date_, dt::date(2024, 1, 20));
    EXPECT_EQ(coarser.periods()[2].reset_periods_.front().fixing_date_, dt::date(2024, 7, 31));
}

TEST(Fpml513Schedule, MultiDayAndMultiWeekObservationPhaseDoesNotRestartAtAccrualBoundaries)
{
    auto p                          = parameters();
    p.effective_date_               = dt::date(2024, 1, 8);
    p.termination_date_             = dt::date(2024, 2, 5);
    p.calculation_period_frequency_ = dt::tenor("1W");
    p.roll_convention_.reset();
    p.resets_.emplace();
    p.resets_->reset_frequency_       = dt::tenor("2W");
    p.resets_->reset_roll_convention_ = dt::business_day_convention::from_string("(NEXT_TUE)");
    const auto weekly                 = dt::testing::make_schedule(p);
    EXPECT_EQ(weekly.periods()[0].reset_periods_.front().reset_date_, dt::date(2024, 1, 2));
    EXPECT_EQ(weekly.periods()[1].reset_periods_.front().reset_date_, dt::date(2024, 1, 2));
    EXPECT_EQ(weekly.periods()[1].reset_periods_.back().reset_date_, dt::date(2024, 1, 16));
    p.resets_->reset_frequency_       = dt::tenor("2D");
    p.resets_->reset_roll_convention_ = daily_roll();
    const auto daily                  = dt::testing::make_schedule(p);
    EXPECT_EQ(daily.periods()[1].reset_periods_.front().reset_date_, dt::date(2024, 1, 12));
    EXPECT_EQ(daily.periods()[1].reset_periods_[1].reset_date_, dt::date(2024, 1, 16));
}

TEST(Fpml513Schedule, InvalidObservationTermsAndAggregateWorkLimitsAreRejected)
{
    auto p = parameters();
    p.resets_.emplace();
    p.resets_->reset_frequency_ = dt::tenor("1D");
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.resets_->reset_roll_convention_ = daily_roll();
    p.max_periods_                    = 4;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.resets_->reset_frequency_ = dt::tenor("1W");
    p.max_periods_              = 100000;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    for (const auto* not_weekly : {"NONE", "EOM", "IMM", "(15)"})
    {
        p.resets_->reset_roll_convention_ = dt::business_day_convention::from_string(not_weekly);
        EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument) << not_weekly;
    }
    p.resets_->reset_roll_convention_ = dt::business_day_convention::from_string("(NEXT_MON)");
    EXPECT_NO_THROW((void)dt::testing::make_schedule(p));
    p.resets_->reset_frequency_ = dt::tenor("1M");
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.resets_->reset_frequency_              = dt::tenor("1W");
    p.resets_->rate_cut_off_roll_convention_ = cut_off(2);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.resets_->rate_cut_off_roll_convention_.reset();
    p.initial_fixing_date_ = dt::date(2024, 1, 20);
    p.resets_->initial_fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), calendar());
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.initial_fixing_date_.reset();
    p.resets_->initial_fixing_roll_convention_.reset();
    p.resets_->rate_cut_off_roll_convention_ = cut_off(-1000);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Fpml513Schedule, CalculationPeriodFxResetsRemainIndependentOfGroupedPayments)
{
    auto p                              = parameters();
    payment_terms(p).payment_frequency_ = dt::tenor("6M");
    p.fx_resets_.emplace();
    p.fx_resets_->frequency_  = dt::fx_reset_frequency_enum::CALCULATION_PERIOD;
    p.initial_notional_known_ = true;
    p.principal_exchanges_.emplace();
    p.principal_exchanges_->initial_exchange_      = true;
    p.principal_exchanges_->intermediate_exchange_ = true;
    p.principal_exchanges_->final_exchange_        = true;
    const auto value                               = dt::testing::make_schedule(p);
    ASSERT_EQ(value.payments().size(), 2);
    ASSERT_EQ(value.principal_exchanges().size(), 8);
    EXPECT_FALSE(value.periods()[0].fx_fixing_date_);
    EXPECT_EQ(value.periods()[1].fx_fixing_date_, dt::date(2024, 4, 30));
    EXPECT_FALSE(value.payments()[0].fx_fixing_date_);
    EXPECT_EQ(value.principal_exchanges()[2].calculation_period_index_, 1);
    EXPECT_EQ(value.principal_exchanges()[2].payment_index_, 0);
    EXPECT_EQ(value.principal_exchanges()[2].payment_date_, dt::date(2024, 4, 30));
    EXPECT_EQ(value.principal_exchanges()[2].fx_fixing_date_, dt::date(2024, 4, 30));
}

TEST(Fpml513Schedule, NonFxNotionalChangesAndEndpointSettlementRulesGeneratePrincipalDates)
{
    auto p                              = parameters();
    payment_terms(p).payment_frequency_ = dt::tenor("6M");
    p.principal_exchanges_.emplace();
    auto& principal                  = *p.principal_exchanges_;
    principal.initial_exchange_      = true;
    principal.intermediate_exchange_ = true;
    principal.final_exchange_        = true;
    p.notional_change_dates_         = {{2024, 7, 31}};
    p.initial_exchange_date_         = dt::date(2024, 2, 1);
    p.final_exchange_date_           = dt::date(2025, 2, 3);
    principal.initial_exchange_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("1B"), calendar());
    principal.final_exchange_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("1B"), calendar());
    const auto value = dt::testing::make_schedule(p);
    ASSERT_EQ(value.principal_exchanges().size(), 4);
    EXPECT_EQ(value.principal_exchanges()[0].payment_date_, dt::date(2024, 2, 2));
    EXPECT_EQ(value.principal_exchanges()[1].payment_date_, dt::date(2024, 7, 31));
    EXPECT_EQ(value.principal_exchanges()[1].calculation_period_index_, 1);
    EXPECT_EQ(value.principal_exchanges()[2].calculation_period_index_, 2);
    EXPECT_EQ(value.principal_exchanges()[3].payment_date_, dt::date(2025, 2, 4));
    p.notional_change_dates_ = {{2024, 8, 1}};
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Fpml513Schedule, CompoundingDatesHonorInitialBoundaryRollAndDayCount)
{
    auto p                               = parameters();
    p.termination_date_                  = dt::date(2024, 7, 31);
    payment_terms(p).payment_term_       = true;
    p.compounding_                       = true;
    p.compounding_frequency_             = dt::tenor("1M");
    p.first_compounding_period_end_date_ = dt::date(2024, 2, 29);
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    const auto value = dt::testing::make_schedule(p);
    ASSERT_EQ(value.compounding_periods().size(), 6);
    EXPECT_EQ(value.compounding_periods()[0].unadjusted_end_date_, dt::date(2024, 2, 29));
    EXPECT_EQ(value.compounding_periods()[1].unadjusted_end_date_, dt::date(2024, 3, 31));
    EXPECT_EQ(value.compounding_periods()[5].unadjusted_end_date_, dt::date(2024, 7, 31));
    EXPECT_DOUBLE_EQ(value.compounding_periods()[1].year_fraction_, 31.0 / 360.0);
    p.compounding_ = false;
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    p.compounding_                       = true;
    p.first_compounding_period_end_date_ = dt::date(2024, 8, 1);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Fpml513Schedule, IcmaUsesNominalCouponsForRegularShortAndLongStubPeriods)
{
    auto p = parameters();
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::from_string("ACT/ACT.ICMA"));
    EXPECT_DOUBLE_EQ(dt::testing::make_schedule(p).periods()[0].year_fraction_, 0.25);
    p.effective_date_   = dt::date(2023, 11, 15);
    p.termination_date_ = dt::date(2024, 7, 31);
    p.stub_period_type_ = dt::stub_period_type_enum::LONG_INITIAL;
    const auto initial  = dt::testing::make_schedule(p);
    ASSERT_EQ(initial.periods().size(), 2);
    EXPECT_DOUBLE_EQ(initial.periods()[0].year_fraction_, 77.0 / (92.0 * 4.0) + 0.25);
    p.effective_date_   = dt::date(2024, 1, 31);
    p.termination_date_ = dt::date(2024, 5, 15);
    p.stub_period_type_ = dt::stub_period_type_enum::SHORT_FINAL;
    const auto final    = dt::testing::make_schedule(p);
    EXPECT_DOUBLE_EQ(final.periods()[1].year_fraction_, 15.0 / (92.0 * 4.0));
    EXPECT_THROW(
        (void)p.day_count_fraction_->fraction(dt::date(2024, 1, 31), dt::date(2024, 4, 30)),
        std::invalid_argument);
}

TEST(Fpml513Schedule, DayCountContextDistinguishesAnnualLeapDaysAndFebruaryMaturity)
{
    auto p                          = parameters();
    p.effective_date_               = dt::date(2024, 2, 29);
    p.termination_date_             = dt::date(2025, 2, 28);
    p.calculation_period_frequency_ = dt::tenor("1Y");
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_365L);
    EXPECT_DOUBLE_EQ(dt::testing::make_schedule(p).periods()[0].year_fraction_, 1.0);
    p.effective_date_   = dt::date(2023, 2, 28);
    p.termination_date_ = dt::date(2024, 2, 29);
    EXPECT_DOUBLE_EQ(dt::testing::make_schedule(p).periods()[0].year_fraction_, 1.0);
    p.effective_date_               = dt::date(2023, 8, 31);
    p.calculation_period_frequency_ = dt::tenor("6M");
    p.day_count_fraction_           = dt::util::make_ptr_const<dt::day_count_fraction>(
        dt::day_count_fraction_enum::B_30E_360_ISDA);
    EXPECT_DOUBLE_EQ(dt::testing::make_schedule(p).periods()[0].year_fraction_, 179.0 / 360.0);
    EXPECT_DOUBLE_EQ(
        p.day_count_fraction_->fraction(dt::date(2023, 8, 31), dt::date(2024, 2, 29)), 0.5);
    dt::day_count_context context;
    context.maturity_date_ = dt::date(2024, 2, 29);
    EXPECT_DOUBLE_EQ(
        p.day_count_fraction_->fraction(dt::date(2024, 2, 29), dt::date(2024, 2, 29), context),
        0.0);
}

TEST(Fpml513Schedule, RepeatedResetAnchorsKeepInitialFixing)
{
    for (bool advance : {true, false})
    {
        auto  p                  = parameters();
        auto& reset              = p.resets_.emplace();
        reset.reset_relative_to_ = advance ? dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                                           : dt::pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
        p.explicit_reset_dates_  = {{2024, 1, 31}, {2024, 8, 1}, {2025, 1, 31}};
        p.initial_fixing_date_   = dt::date(2024, 1, 29);
        const auto schedule      = dt::testing::make_schedule(p);
        ASSERT_EQ(schedule.periods().size(), 4U);
        EXPECT_EQ(
            schedule.periods()[1].reset_periods_.front().fixing_date_, p.initial_fixing_date_);
        const auto& split = schedule.periods()[2].reset_periods_;
        ASSERT_EQ(split.size(), 2U);
        EXPECT_EQ(split[0].reset_date_, p.explicit_reset_dates_[advance ? 0 : 1]);
        EXPECT_EQ(split[1].reset_date_, p.explicit_reset_dates_[advance ? 1 : 2]);
        EXPECT_EQ(split[0].fixing_date_, *p.initial_fixing_date_);
        EXPECT_EQ(split[1].fixing_date_, split[1].reset_date_);
    }
}

TEST(Fpml513Schedule, SuppliedIcmaGridValidatesUnusedTailAndSlicesOverlaps)
{
    auto p = parameters();
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_ACT_ICMA);
    auto& context              = p.day_count_context_.emplace();
    context.coupons_per_year_  = 2.0;
    context.reference_periods_ = {{{2023, 12, 1}, {2024, 6, 1, 18, 0, 0}},
        {{2024, 6, 1}, {2024, 12, 1}},
        {{2024, 12, 1}, {2025, 6, 1}}};
    const auto s               = dt::testing::make_schedule(p);
    ASSERT_EQ(s.periods().size(), 4U);
    for (const auto& period : s.periods())
    {
        EXPECT_DOUBLE_EQ(period.year_fraction_,
            p.day_count_fraction_->fraction(
                period.adjusted_start_date_, period.adjusted_end_date_, context));
    }
    context.reference_periods_.emplace_back(dt::date(2025, 6, 2), dt::date(2025, 12, 1));
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
    context.reference_periods_.resize(2);
    EXPECT_THROW((void)dt::testing::make_schedule(p), std::invalid_argument);
}

TEST(Fpml513Schedule, ExplicitIcmaContextSupportsTermAndRejectsGaps)
{
    dt::day_count_context context;
    context.coupons_per_year_  = 2.0;
    context.reference_periods_ = {{{2024, 1, 31}, {2024, 7, 31}}, {{2024, 7, 31}, {2025, 1, 31}}};
    dt::testing::schedule_terms p;
    p.effective_date_   = dt::date(2024, 2, 29);
    p.termination_date_ = dt::date(2024, 8, 31);
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_ACT_ICMA);
    p.day_count_context_ = context;
    EXPECT_DOUBLE_EQ(dt::testing::make_schedule(p).periods()[0].year_fraction_,
        153.0 / (182.0 * 2.0) + 31.0 / (184.0 * 2.0));
    context.reference_periods_[1].first = dt::date(2024, 8, 1);
    auto invalid                        = p;
    invalid.day_count_context_          = context;
    EXPECT_THROW((void)dt::testing::make_schedule(invalid), std::invalid_argument);
}

TEST(Fpml513Schedule, FpmlRollsPreserveStrictNzdSfeFrnAndTreasuryRules)
{
    using rule     = dt::business_day_convention_enum;
    const auto nzd = dt::business_day_convention::from_string("IMMNZD");
    EXPECT_EQ(nzd->adjust(dt::date(2021, 6, 1)), dt::date(2021, 6, 16));
    const dt::business_day_convention_from_convention sfe(rule::SFE);
    EXPECT_EQ(sfe.adjust(dt::date(2024, 3, 1)), dt::date(2024, 3, 8));
    auto p                          = parameters();
    p.effective_date_               = dt::date(2024, 1, 31);
    p.termination_date_             = dt::date(2024, 4, 30);
    p.calculation_period_frequency_ = dt::tenor("1M");
    p.roll_convention_ = dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        rule::FRN, calendar());
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 31}, {2024, 2, 29}, {2024, 3, 29}, {2024, 4, 30}}));
    p.effective_date_               = dt::date(2024, 1, 8);
    p.termination_date_             = dt::date(2024, 1, 22);
    p.calculation_period_frequency_ = dt::tenor("1W");
    const auto ny                   = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 1, 15}});
    p.roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(rule::TBILL, ny);
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 8}, {2024, 1, 16}, {2024, 1, 22}}));
    p.calculation_period_frequency_ = dt::tenor("2W");
    p.roll_convention_.reset();
    p.resets_.emplace();
    p.resets_->reset_frequency_ = dt::tenor("1W");
    p.resets_->reset_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(rule::TBILL, ny);
    const auto value = dt::testing::make_schedule(p);
    ASSERT_EQ(value.periods()[0].reset_periods_.size(), 2);
    EXPECT_EQ(value.periods()[0].reset_periods_[1].reset_date_, dt::date(2024, 1, 16));
    EXPECT_THROW(
        (void)dt::business_day_convention_from_convention(rule::FRN), std::invalid_argument);
    dt::calendar_registry::register_calendar("FPML513", calendar());
    EXPECT_EQ(
        dt::business_day_convention::from_string("NEAREST,FPML513")->adjust(dt::date(2024, 1, 6)),
        dt::date(2024, 1, 5));
}
using rule = dt::business_day_convention_enum;
using bdc  = dt::business_day_convention_from_convention;

dt::tenor months(int n)
{
    return dt::tenor(n, dt::tenor_unit_enum::MONTH);
}

dt::tenor weeks(int n)
{
    return dt::tenor(n, dt::tenor_unit_enum::WEEK);
}

auto treasury_calendar()
{
    // 15 January 2024 (Martin Luther King Day) is a Monday holiday.
    return dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2024, 1, 15}});
}

TEST(Fpml513Schedule, RollNextKeepsFrnMonthEndAndFallsBackOneMonth)
{
    const bdc frn(rule::FRN, calendar());
    // ISDA 2000 4.11(iii): a last business day stays on the last business day.
    EXPECT_EQ(frn.next(dt::date(2024, 1, 31), months(1)), dt::date(2024, 2, 29));
    EXPECT_EQ(frn.next(dt::date(2024, 2, 29), months(1)), dt::date(2024, 3, 29));
    EXPECT_EQ(frn.next(dt::date(2024, 6, 28), months(1)), dt::date(2024, 7, 31));
    EXPECT_EQ(frn.next(dt::date(2024, 4, 30), months(1)), dt::date(2024, 5, 31));
    EXPECT_EQ(frn.next(dt::date(2024, 2, 29), dt::tenor("1Y")), dt::date(2025, 2, 28));
    // Mid-month dates follow MODIFIED_FOLLOWING on the stepped date.
    EXPECT_EQ(frn.next(dt::date(2024, 1, 15), months(1)), dt::date(2024, 2, 15));
    // MODIFIED_FOLLOWING has no month-end rule: 30 May, not 31 May.
    const bdc modified(rule::MODIFIED_FOLLOWING, calendar());
    EXPECT_EQ(modified.next(dt::date(2024, 4, 30), months(1)), dt::date(2024, 5, 30));
    EXPECT_EQ(frn.adjust(dt::date(2024, 6, 29)), modified.adjust(dt::date(2024, 6, 29)));

    // xbench compares with Strata the rules that fall back to one month for a shorter step.
    // IMMCDS rolls forward on its own, so no fallback is needed.
    const bdc cds(rule::IMMCDS);
    EXPECT_EQ(cds.next(dt::date(2024, 3, 20), weeks(1)), dt::date(2024, 6, 20));

    const bdc tbill(rule::TBILL, treasury_calendar());
    EXPECT_EQ(tbill.next(dt::date(2024, 1, 8), weeks(1)), dt::date(2024, 1, 16));
    EXPECT_EQ(tbill.next(dt::date(2024, 1, 16), weeks(1)), dt::date(2024, 1, 22));

    EXPECT_THROW((void)frn.next(dt::date(2024, 1, 31), months(0)), std::invalid_argument);
    EXPECT_THROW((void)frn.next(dt::date(2024, 1, 31), months(-1)), std::invalid_argument);
    EXPECT_THROW(
        (void)frn.next(dt::date(2024, 1, 31), dt::tenor(2, dt::tenor_unit_enum::BUSINESS_DAY)),
        std::invalid_argument);
    EXPECT_THROW((void)frn.next(dt::date(32767, 12, 1), months(1)), std::invalid_argument);
}

TEST(Fpml513Schedule, RollPreviousKeepsFrnMonthEndAndFallsBackOneMonth)
{
    const bdc frn(rule::FRN, calendar());
    EXPECT_EQ(frn.previous(dt::date(2024, 3, 29), months(1)), dt::date(2024, 2, 29));
    EXPECT_EQ(frn.previous(dt::date(2024, 2, 29), months(1)), dt::date(2024, 1, 31));
    EXPECT_EQ(frn.previous(dt::date(2024, 5, 31), months(1)), dt::date(2024, 4, 30));
    EXPECT_EQ(frn.previous(dt::date(2024, 6, 28), months(1)), dt::date(2024, 5, 31));
    EXPECT_EQ(frn.previous(dt::date(2025, 2, 28), dt::tenor("1Y")), dt::date(2024, 2, 29));
    EXPECT_EQ(frn.previous(dt::date(2024, 3, 15), months(1)), dt::date(2024, 2, 15));
    // MODIFIED_FOLLOWING walking back from June's last business day: 28 May.
    const bdc modified(rule::MODIFIED_FOLLOWING, calendar());
    EXPECT_EQ(modified.previous(dt::date(2024, 6, 28), months(1)), dt::date(2024, 5, 28));

    // IMMCDS only rolls forward, so it cannot walk back by less than a
    // quarter: reject it rather than return a date that is not earlier.
    const bdc cds(rule::IMMCDS);
    EXPECT_THROW((void)cds.previous(dt::date(2024, 3, 20), weeks(1)), std::invalid_argument);

    const bdc tbill(rule::TBILL, treasury_calendar());
    EXPECT_EQ(tbill.previous(dt::date(2024, 1, 22), weeks(1)), dt::date(2024, 1, 16));
    EXPECT_EQ(tbill.previous(dt::date(2024, 1, 16), weeks(1)), dt::date(2024, 1, 8));

    EXPECT_THROW((void)frn.previous(dt::date(2024, 3, 29), months(0)), std::invalid_argument);
    EXPECT_THROW((void)frn.previous(dt::date(2024, 3, 29), months(-1)), std::invalid_argument);
    EXPECT_THROW(
        (void)frn.previous(dt::date(2024, 3, 29), dt::tenor(2, dt::tenor_unit_enum::BUSINESS_DAY)),
        std::invalid_argument);
    EXPECT_THROW((void)frn.previous(dt::date(-32767, 1, 15), months(1)), std::invalid_argument);
}

TEST(Fpml513Schedule, RollAdvanceDispatchesBySignToNextOrPrevious)
{
    const bdc frn(rule::FRN, calendar());
    const bdc imm(rule::IMM);
    for (const auto& start : {dt::date(2024, 1, 31), dt::date(2024, 3, 15), dt::date(2024, 6, 28)})
    {
        EXPECT_EQ(frn.advance(start, months(3)), frn.next(start, months(3)));
        EXPECT_EQ(frn.advance(start, months(-3)), frn.previous(start, months(3)));
        EXPECT_EQ(imm.advance(start, weeks(2)), imm.next(start, weeks(2)));
        EXPECT_EQ(imm.advance(start, weeks(-2)), imm.previous(start, weeks(2)));
    }
    EXPECT_THROW((void)frn.advance(dt::date(2024, 1, 31), months(0)), std::invalid_argument);
    EXPECT_THROW((void)frn.advance(dt::date(2024, 1, 31), months(std::numeric_limits<int>::min())),
        std::invalid_argument);
    EXPECT_THROW(
        (void)bdc(rule::IMMCDS).advance(dt::date(2024, 3, 20), weeks(-1)), std::invalid_argument);
}

TEST(Fpml513Schedule, FrnRollThroughTheBaseInterfaceKeepsTheMonthEndRule)
{
    const auto frn      = dt::util::make_ptr_const<bdc>(rule::FRN, calendar());
    const auto modified = dt::util::make_ptr_const<bdc>(rule::MODIFIED_FOLLOWING, calendar());
    const dt::ptr_const<dt::business_day_convention> base = frn;

    // Virtual dispatch: a last-business-day start stays on the month end.
    EXPECT_EQ(base->roll(dt::date(2024, 4, 30), months(1)), dt::date(2024, 5, 31));
    EXPECT_EQ(base->roll(dt::date(2024, 6, 28), months(1)), dt::date(2024, 7, 31));
    EXPECT_EQ(base->roll(dt::date(2024, 6, 28), months(3)), dt::date(2024, 9, 30));
    EXPECT_EQ(base->roll(dt::date(2024, 1, 31), months(1)), dt::date(2024, 2, 29));
    EXPECT_EQ(base->roll(dt::date(2024, 2, 29), dt::tenor("1Y")), dt::date(2025, 2, 28));
    EXPECT_EQ(base->roll(dt::date(2024, 5, 31), months(-1)), dt::date(2024, 4, 30));
    EXPECT_EQ(base->roll(dt::date(2024, 6, 28), months(-1)), dt::date(2024, 5, 31));
    for (const auto& start : {dt::date(2024, 1, 15), dt::date(2024, 4, 30), dt::date(2024, 6, 28)})
    {
        EXPECT_EQ(base->roll(start, months(2)), frn->advance(start, months(2)));
        EXPECT_EQ(base->roll(start, months(-2)), frn->advance(start, months(-2)));
    }

    // A mid-month start is plain MODIFIED_FOLLOWING, as before the override.
    EXPECT_EQ(base->roll(dt::date(2024, 1, 15), months(1)), dt::date(2024, 2, 15));
    EXPECT_EQ(base->roll(dt::date(2024, 3, 30), months(-1)),
        modified->roll(dt::date(2024, 3, 30), months(-1)));
    // MODIFIED_FOLLOWING itself has no month-end rule.
    EXPECT_EQ(modified->roll(dt::date(2024, 4, 30), months(1)), dt::date(2024, 5, 30));

    // D, BD, W and zero tenors keep the base behaviour for FRN.
    const dt::date month_end(2024, 4, 30);
    EXPECT_EQ(base->roll(month_end, dt::tenor(0, dt::tenor_unit_enum::MONTH)), month_end);
    EXPECT_EQ(base->roll(month_end, dt::tenor("4D")), dt::date(2024, 5, 4));
    EXPECT_EQ(base->roll(month_end, dt::tenor(2, dt::tenor_unit_enum::BUSINESS_DAY)),
        dt::date(2024, 5, 2));
    EXPECT_EQ(base->roll(month_end, weeks(1)), modified->roll(month_end, weeks(1)));
    EXPECT_EQ(base->roll(month_end, weeks(1)), dt::date(2024, 5, 7));

    EXPECT_THROW((void)base->roll(dt::date(32767, 12, 1), months(1)), std::invalid_argument);
}

TEST(Fpml513Schedule, MergedRollCalendarsAndOrdinaryConventionsKeepTheGrid)
{
    EXPECT_THROW((void)bdc(rule::TBILL), std::invalid_argument);
    EXPECT_TRUE(bdc::requires_calendar(rule::FRN));
    EXPECT_TRUE(bdc::requires_calendar(rule::TBILL));
    EXPECT_FALSE(bdc::requires_calendar(rule::SFE));

    // Ordinary conventions of the merged class keep the anchor-based grid and
    // are not subject to the FpML roll/frequency compatibility check.
    auto p                          = parameters();
    p.effective_date_               = dt::date(2024, 1, 8);
    p.termination_date_             = dt::date(2024, 1, 22);
    p.calculation_period_frequency_ = dt::tenor("1W");
    p.roll_convention_              = dt::util::make_ptr_const<bdc>(rule::FOLLOWING, calendar());
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 8}, {2024, 1, 15}, {2024, 1, 22}}));

    // A backward FRN schedule chains through previous() from the end date.
    p.effective_date_               = dt::date(2024, 1, 31);
    p.termination_date_             = dt::date(2024, 4, 30);
    p.calculation_period_frequency_ = dt::tenor("1M");
    p.stub_period_type_             = dt::stub_period_type_enum::SHORT_INITIAL;
    p.roll_convention_              = dt::util::make_ptr_const<bdc>(rule::FRN, calendar());
    EXPECT_EQ(dt::testing::make_schedule(p).unadjusted_dates(),
        (std::vector<dt::date>{{2024, 1, 31}, {2024, 2, 29}, {2024, 3, 29}, {2024, 4, 30}}));
}
}  // namespace
