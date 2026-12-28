// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"
#include "detail.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar_sequence.h"
#include "fpml/conventions.h"
#include "schedule/schedule.h"

#include <algorithm>
#include <cstdint>
#include <set>

namespace datetime::fpml::detail
{
namespace
{
bool boolean(const xmlNode* node)
{
    const auto input = content(node);
    if (input == "true" || input == "1")
    {
        return true;
    }
    if (input == "false" || input == "0")
    {
        return false;
    }
    DATETIME_THROW_VALUE("Invalid FpML boolean");
}
std::optional<tenor> frequency(const xmlNode* node)
{
    const auto unit  = value(node, "period");
    const auto count = integer(required(node, "periodMultiplier"));
    if (unit == "T")
    {
        DATETIME_CHECK_VALUE(count == 1, "FpML term frequency requires multiplier 1");
        return std::nullopt;
    }
    DATETIME_CHECK_VALUE(count > 0, "FpML frequency must be positive");
    return tenor(std::to_string(count) + unit);
}
pay_relative_to_enum relative_to(std::string_view input)
{
    if (input == "CalculationPeriodStartDate")
    {
        return pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    }
    if (input == "CalculationPeriodEndDate")
    {
        return pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    }
    if (input == "ResetDate")
    {
        return pay_relative_to_enum::RESET_DATE;
    }
    if (input == "ValuationDate")
    {
        return pay_relative_to_enum::VALUATION_DATE;
    }
    if (input == "LastPricingDate")
    {
        return pay_relative_to_enum::LAST_PRICING_DATE;
    }
    DATETIME_THROW_VALUE("Unsupported FpML date basis");
}

// FpML RollConventionEnum FRN, TBILL or SFE. FRN and TBILL need their resolved
// calendar; report a missing one as malformed input, like the other FpML checks.
ptr_const<business_day_convention> fpml_roll_convention(
    const std::string& roll, const ptr_const<calendar>& days)
{
    const auto convention = roll == "FRN"     ? business_day_convention_enum::FRN
                            : roll == "TBILL" ? business_day_convention_enum::TBILL
                                              : business_day_convention_enum::SFE;
    DATETIME_CHECK_VALUE(
        !business_day_convention_from_convention::requires_calendar(convention) || days,
        "FRN and TBILL rolls require their resolved business calendar");
    return util::make_ptr_const<business_day_convention_from_convention>(convention, days);
}

class market_roll final : public business_day_convention
{
public:
    market_roll(bool australian, ptr_const<calendar> first, ptr_const<calendar> second)
        : business_day_convention(std::move(first)), second_(std::move(second)),
          australian_(australian)
    {
    }
    date adjust(const date& input) const override
    {
        if (australian_)
        {
            return holidays_->previous_business_day(input.nth_weekday(2, std::chrono::Friday) - 1);
        }
        const auto london =
            holidays_->add_business_days(input.nth_weekday(3, std::chrono::Wednesday), -2);
        return second_->previous_business_day(london);
    }

private:
    ptr_const<calendar> second_;
    bool                australian_;
};

class reader
{
public:
    explicit reader(const state& input) : state_(input) {}

    ptr_const<calendar> center(const std::string& code) const
    {
        const auto found = state_.options_.calendars_.find(code);
        DATETIME_CHECK_VALUE(found != state_.options_.calendars_.end() && found->second,
            "No holiday calendar supplied for FpML business center {}",
            code);
        return found->second;
    }
    // Business center codes of @p node, following businessCentersReference.
    std::vector<std::string> centers(const xmlNode* node) const
    {
        auto* found = child(node, "businessCenters");
        if (const auto* ref = child(node, "businessCentersReference"))
        {
            found = resolve(state_, ref, "businessCenters");
        }
        std::vector<std::string> codes;
        for (auto* c = found ? found->children : nullptr; c; c = c->next)
        {
            if (named(c, "businessCenter"))
            {
                codes.push_back(content(c));
            }
        }
        DATETIME_CHECK_VALUE(!found || !codes.empty(), "Empty FpML business centers");
        return codes;
    }
    ptr_const<calendar> calendar_for(const xmlNode* node) const
    {
        const auto codes = centers(node);
        return codes.empty() ? nullptr
                             : business_centers_calendar(codes, state_.options_.calendars_);
    }
    ptr_const<business_day_convention> adjustment_roll_convention(const xmlNode* node) const
    {
        if (!node)
        {
            return nullptr;
        }
        if (const auto* ref = child(node, "dateAdjustmentsReference"))
        {
            node = resolve(state_, ref);
        }
        business_day_adjustments section;
        section.business_day_convention_ = value(node, "businessDayConvention");
        section.business_centers_        = centers(node);
        return to_business_day_convention(section, state_.options_.calendars_);
    }
    // The Offset-based section at @p node, with its business center references resolved.
    date_offset offset_section(const xmlNode* node) const
    {
        date_offset result;
        result.period_multiplier_                    = integer(required(node, "periodMultiplier"));
        result.period_                               = value(node, "period");
        result.day_type_                             = value(node, "dayType");
        result.adjustments_.business_day_convention_ = value(node, "businessDayConvention");
        result.adjustments_.business_centers_        = centers(node);
        if (const auto* extra = child(node, "relativeDateAdjustments"))
        {
            result.relative_date_adjustments_ =
                business_day_adjustments{value(extra, "businessDayConvention"), centers(extra), {}};
        }
        if (const auto* ref = child(node, "dateRelativeTo"))
        {
            result.date_relative_to_ = attribute(ref, "href");
        }
        const auto amount = offset_tenor(result);
        const auto work =
            std::int64_t(amount.n()) < 0 ? -std::int64_t(amount.n()) : std::int64_t(amount.n());
        DATETIME_CHECK_VALUE(amount.unit() != tenor_unit_enum::BUSINESS_DAY ||
                                 !(static_cast<std::uint64_t>(work) > state_.options_.max_periods_),
            "Business-day offset exceeds configured work limit");
        return result;
    }
    tenor offset_amount(const xmlNode* node) const { return offset_tenor(offset_section(node)); }
    // @p centers_from supplies the business centers of a plain Offset, which has none.
    ptr_const<business_day_convention> offset_roll_convention(
        const xmlNode* node, const xmlNode* centers_from = nullptr) const
    {
        if (!node)
        {
            return nullptr;
        }
        auto section = offset_section(node);
        if (centers_from)
        {
            section.adjustments_.business_centers_ = centers(centers_from);
        }
        return to_business_day_convention(section, state_.options_.calendars_);
    }
    date resolved_date(const xmlNode* node, std::set<const xmlNode*>& visiting) const
    {
        DATETIME_CHECK_VALUE(node && visiting.insert(node).second && !(visiting.size() > 256),
            "Missing, cyclic or excessive FpML date reference chain");
        date result;
        if (const auto* ref = child(node, "dateRelativeTo"))
        {
            result = resolved_date(resolve(state_, ref), visiting);
            // Includes relativeDateAdjustments.
            result = offset_roll_convention(node)->adjust(result);
        }
        else if (const auto* unadjusted = child(node, "unadjustedDate"))
        {
            result = date_value(unadjusted);
            if (const auto* rule = child(node, "dateAdjustments"))
            {
                result = adjustment_roll_convention(rule)->adjust(result);
            }
            else if (child(node, "dateAdjustmentsReference"))
            {
                result = adjustment_roll_convention(node)->adjust(result);
            }
        }
        else
        {
            result = date_value(node);
        }
        {
            const auto* cached = child(node, "adjustedDate");
            DATETIME_CHECK_VALUE(!cached || date_value(cached) == result,
                "FpML cached adjusted date disagrees with resolved date");
        }
        visiting.erase(node);
        return result;
    }
    date resolved_date(const xmlNode* node) const
    {
        std::set<const xmlNode*> visiting;
        return resolved_date(node, visiting);
    }
    relative_date_convention relative_input(const xmlNode* node) const
    {
        relative_date_convention result;
        result.reference_              = attribute(required(node, "dateRelativeTo"), "href");
        const auto amount              = offset_amount(node);
        result.offset_roll_convention_ = business_day_convention_sequence::compose(
            util::make_ptr_const<business_day_convention_offset>(amount,
                amount.unit() == tenor_unit_enum::BUSINESS_DAY ? calendar_for(node) : nullptr),
            adjustment_roll_convention(node));
        result.relative_date_roll_convention_ =
            adjustment_roll_convention(child(node, "relativeDateAdjustments"));
        if (const auto* cached = child(node, "adjustedDate"))
        {
            result.adjusted_date_ = date_value(cached);
        }
        return result;
    }
    swap_leg leg(const xmlNode* stream) const
    {
        const auto* dates   = required(stream, "calculationPeriodDates");
        const auto* periods = required(dates, "calculationPeriodFrequency");
        const auto* calc    = required(stream, "calculationPeriodAmount/calculation");
        swap_leg    result;
        auto&       period_rules                   = result.calculation_period_convention_;
        auto&       stated_dates                   = result.schedule_dates_;
        result.max_periods_                        = state_.options_.max_periods_;
        period_rules.calculation_period_frequency_ = frequency(periods);
        period_rules.calculation_period_dates_roll_convention_ =
            adjustment_roll_convention(required(dates, "calculationPeriodDatesAdjustments"));
        for (bool termination : {false, true})
        {
            const auto* absolute = child(dates, termination ? "terminationDate" : "effectiveDate");
            auto&       destination =
                termination ? stated_dates.termination_date_ : stated_dates.effective_date_;
            if (absolute)
            {
                destination = date_value(required(absolute, "unadjustedDate"));
                (termination ? period_rules.termination_date_roll_convention_
                             : period_rules.effective_date_roll_convention_) =
                    adjustment_roll_convention(required(absolute, "dateAdjustments"));
                (void)resolved_date(absolute);
            }
            else
            {
                const auto* relative = required(
                    dates, termination ? "relativeTerminationDate" : "relativeEffectiveDate");
                destination            = relative_input(relative);
                const auto* referenced = resolve(state_, required(relative, "dateRelativeTo"));
                stated_dates.reference_dates_[attribute(referenced, "id")] =
                    resolved_date(referenced);
            }
        }
        const auto roll = value(periods, "rollConvention");
        if (roll == "FRN" || roll == "TBILL" || roll == "SFE")
        {
            period_rules.roll_convention_ = fpml_roll_convention(roll,
                roll == "TBILL" ? center("USNY")
                : roll == "FRN" ? calendar_for(child(dates, "calculationPeriodDatesAdjustments"))
                                : nullptr);
        }
        else if (roll == "IMMAUD")
        {
            period_rules.roll_convention_ =
                util::make_ptr_const<market_roll>(true, center("AUSY"), nullptr);
        }
        else if (roll == "IMMCAD")
        {
            period_rules.roll_convention_ = util::make_ptr_const<market_roll>(false,
                center("GBLO"),
                util::make_ptr_const<calendar_sequence>(
                    std::vector<ptr_const<calendar>>{center("CATO"), center("CAMO")}));
        }
        else
        {
            period_rules.roll_convention_ = business_day_convention::from_string(
                !roll.empty() && roll.front() >= '0' && roll.front() <= '9' ? "(" + roll + ")"
                                                                            : roll);
        }
        const std::map<std::string, stub_period_type_enum> stubs = {
            {"ShortInitial", stub_period_type_enum::SHORT_INITIAL},
            {"LongInitial", stub_period_type_enum::LONG_INITIAL},
            {"ShortFinal", stub_period_type_enum::SHORT_FINAL},
            {"LongFinal", stub_period_type_enum::LONG_FINAL}};
        if (const auto* stub = child(dates, "stubPeriodType"))
        {
            period_rules.stub_period_type_ = stubs.at(content(stub));
        }
        if (const auto* first = child(dates, "firstPeriodStartDate"))
        {
            stated_dates.first_period_start_date_ = date_value(required(first, "unadjustedDate"));
            period_rules.first_period_start_date_roll_convention_ =
                adjustment_roll_convention(required(first, "dateAdjustments"));
        }
        if (const auto* first = child(dates, "firstRegularPeriodStartDate"))
        {
            stated_dates.first_regular_period_start_date_ = date_value(first);
        }
        if (const auto* last = child(dates, "lastRegularPeriodEndDate"))
        {
            stated_dates.last_regular_period_end_date_ = date_value(last);
        }
        // BUS/252 counts business days, so it needs a calendar. FpML names none for the day
        // count: use the business centers of the calculation period dates adjustments, the
        // calendar that decides which days of the period are business days.
        const auto fraction_type = day_count_fraction_from_fpml(value(calc, "dayCountFraction"));
        ptr_const<calendar> fraction_calendar;
        if (fraction_type == day_count_fraction_enum::BUS_252)
        {
            fraction_calendar = calendar_for(child(dates, "calculationPeriodDatesAdjustments"));
            DATETIME_CHECK_VALUE(fraction_calendar != nullptr,
                "BUS/252 requires business centers in calculationPeriodDatesAdjustments");
        }
        result.day_count_fraction_ =
            util::make_ptr_const<day_count_fraction>(fraction_type, std::move(fraction_calendar));
        const auto* pay = required(stream, "paymentDates");
        {
            const auto* ref = child(pay, "calculationPeriodDatesReference");
            DATETIME_CHECK_VALUE(!ref || resolve(state_, ref) == dates,
                "Payment calculation-period reference crosses streams");
        }
        payment_convention payments;
        payments.payment_frequency_             = frequency(required(pay, "paymentFrequency"));
        payments.payment_term_                  = !payments.payment_frequency_;
        payments.pay_relative_to_               = relative_to(value(pay, "payRelativeTo"));
        payments.payment_dates_roll_convention_ = business_day_convention_sequence::compose(
            offset_roll_convention(
                child(pay, "paymentDaysOffset"), required(pay, "paymentDatesAdjustments")),
            adjustment_roll_convention(required(pay, "paymentDatesAdjustments")));
        if (const auto* first = child(pay, "firstPaymentDate"))
        {
            stated_dates.first_payment_date_ = date_value(first);
        }
        if (const auto* last = child(pay, "lastRegularPaymentDate"))
        {
            stated_dates.last_regular_payment_date_ = date_value(last);
        }
        DATETIME_CHECK_VALUE(
            !child(pay, "valuationDatesReference") &&
                payments.pay_relative_to_ != pay_relative_to_enum::VALUATION_DATE &&
                payments.pay_relative_to_ != pay_relative_to_enum::LAST_PRICING_DATE,
            "Valuation/pricing payment anchors require a resolved external schedule");
        result.payment_convention_ = payments;
        const auto* resets         = child(stream, "resetDates");
        if (resets)
        {
            DATETIME_CHECK_VALUE(
                resolve(state_, required(resets, "calculationPeriodDatesReference")) == dates,
                "Reset calculation-period reference crosses streams");
            reset_convention terms;
            const auto       basis = value(resets, "resetRelativeTo");
            if (!basis.empty())
            {
                terms.reset_relative_to_ = relative_to(basis);
            }
            const auto* freq       = required(resets, "resetFrequency");
            terms.reset_frequency_ = frequency(freq);
            terms.term_            = !terms.reset_frequency_;
            terms.reset_dates_roll_convention_ =
                adjustment_roll_convention(required(resets, "resetDatesAdjustments"));
            const auto* adjustments = child(resets, "resetDatesAdjustments");
            if (terms.reset_frequency_ && terms.reset_frequency_->unit() == tenor_unit_enum::DAY)
            {
                terms.reset_roll_convention_ =
                    util::make_ptr_const<business_day_convention_from_convention>(
                        business_day_convention_enum::PRECEDING, calendar_for(adjustments));
            }
            const auto weekly = value(freq, "weeklyRollConvention");
            if (!weekly.empty())
            {
                const std::vector<std::string> days = {
                    "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
                if (weekly == "TBILL")
                {
                    terms.reset_roll_convention_ =
                        util::make_ptr_const<business_day_convention_from_convention>(
                            business_day_convention_enum::TBILL, center("USNY"));
                }
                else
                {
                    DATETIME_CHECK_VALUE(std::find(days.begin(), days.end(), weekly) != days.end(),
                        "Unknown FpML weekly reset roll");
                    terms.reset_roll_convention_ =
                        business_day_convention::from_string("(NEXT_" + weekly + ")");
                }
            }
            const auto* fixing = required(resets, "fixingDates");
            DATETIME_CHECK_VALUE(resolve(state_, required(fixing, "dateRelativeTo")) == resets,
                "Fixing dates must reference their reset schedule");
            terms.fixing_roll_convention_ = offset_roll_convention(fixing);
            if (const auto* initial = child(resets, "initialFixingDate"))
            {
                if (resolve(state_, required(initial, "dateRelativeTo")) == resets)
                {
                    DATETIME_CHECK_VALUE(!child(initial, "adjustedDate"),
                        "Cached initial fixing on a schedule reference requires a resolved date");
                    terms.initial_fixing_roll_convention_ = offset_roll_convention(initial);
                }
                else
                {
                    stated_dates.initial_fixing_date_ = resolved_date(initial);
                }
            }
            if (const auto* cutoff = child(resets, "rateCutOffDaysOffset"))
            {
                const auto amount = offset_amount(cutoff);
                DATETIME_CHECK_VALUE(
                    amount.unit() == tenor_unit_enum::BUSINESS_DAY && !(amount.n() >= 0),
                    "Rate cutoff requires a negative business-day offset");
                // Its business centers are those of resetDatesAdjustments (FpML ResetDates).
                terms.rate_cut_off_roll_convention_ = offset_roll_convention(cutoff, adjustments);
            }
            result.reset_convention_ = terms;
        }
        {
            const auto* ref = child(pay, "resetDatesReference");
            DATETIME_CHECK_VALUE(
                !ref || resolve(state_, ref) == resets, "Payment reset reference crosses streams");
        }
        principal_exchange_convention exchanges;
        if (const auto* terms = child(stream, "principalExchanges"))
        {
            exchanges.initial_exchange_      = boolean(required(terms, "initialExchange"));
            exchanges.final_exchange_        = boolean(required(terms, "finalExchange"));
            exchanges.intermediate_exchange_ = boolean(required(terms, "intermediateExchange"));
            result.principal_exchange_convention_ = exchanges;
        }
        std::string currency;
        if (const auto* linked = child(calc, "fxLinkedNotionalSchedule"))
        {
            currency           = value(linked, "varyingNotionalCurrency");
            const auto* fixing = required(linked, "varyingNotionalFixingDates");
            DATETIME_CHECK_VALUE(resets && result.reset_convention_ &&
                                     resolve(state_, required(fixing, "dateRelativeTo")) == resets,
                "FX fixing dates require their stream's reset reference");
            fx_reset_convention fx;
            fx.frequency_              = fx_reset_frequency_enum::CALCULATION_PERIOD;
            fx.fixing_relative_to_     = result.reset_convention_->reset_relative_to_;
            fx.fixing_roll_convention_ = util::make_ptr_const<business_day_convention_sequence>(
                std::vector<ptr_const<business_day_convention>>{
                    result.reset_convention_->reset_dates_roll_convention_,
                    offset_roll_convention(fixing)});
            result.initial_notional_known_ = child(linked, "initialValue") != nullptr;
            result.fx_reset_convention_    = fx;
            const auto* interim = required(linked, "varyingNotionalInterimExchangePaymentDates");
            DATETIME_CHECK_VALUE(resolve(state_, required(interim, "dateRelativeTo")) == pay,
                "FX interim exchange dates require their payment reference");
            DATETIME_CHECK_VALUE(
                payments.payment_frequency_ == period_rules.calculation_period_frequency_ &&
                    !payments.payment_term_,
                "FX interim payment-relative offsets require matching calculation/payment "
                "frequencies");
            exchanges.intermediate_exchange_roll_convention_ = offset_roll_convention(interim);
            result.principal_exchange_convention_            = exchanges;
        }
        else
        {
            const auto* notional = required(calc, "notionalSchedule/notionalStepSchedule");
            currency             = value(notional, "currency");
            std::vector<date> changes;
            for (auto* step = notional->children; step; step = step->next)
            {
                if (named(step, "step"))
                {
                    changes.push_back(date_value(required(step, "stepDate")));
                }
            }
            if (result.principal_exchange_convention_)
            {
                stated_dates.notional_change_dates_ = std::move(changes);
            }
        }
        const auto method   = value(calc, "compoundingMethod");
        result.compounding_ = !method.empty() && method != "None";
        if (const auto* first = child(dates, "firstCompoundingPeriodEndDate"))
        {
            stated_dates.first_compounding_period_end_date_ = date_value(first);
        }
        {
            const auto* flows = child(stream, "cashflows");
            DATETIME_CHECK_VALUE(!flows || boolean(required(flows, "cashflowsMatchParameters")),
                "Explicit nonmatching cashflows require an explicit cashflow importer");
        }
        result.id_       = attribute(stream, "id");
        result.currency_ = std::move(currency);
        const auto part  = [](const auto& rules) { return rules ? &*rules : nullptr; };
        // Validate the complete date mapping before returning it.
        (void)schedule(period_rules,
            stated_dates,
            result.day_count_fraction_.get(),
            part(result.payment_convention_),
            part(result.reset_convention_),
            part(result.fx_reset_convention_),
            part(result.principal_exchange_convention_),
            result.initial_notional_known_,
            false,
            false,
            result.compounding_,
            std::nullopt,
            result.max_periods_);
        return result;
    }

private:
    const state& state_;
};
}  // namespace

std::vector<swap_leg> read_legs(const state& state)
{
    const reader          parser(state);
    std::vector<swap_leg> result;
    // Preserve document order (the indexing traversal itself is depth-first reversed).
    for (auto it = state.nodes_.rbegin(); it != state.nodes_.rend(); ++it)
    {
        if (named(*it, "swapStream"))
        {
            result.push_back(parser.leg(*it));
        }
    }
    DATETIME_CHECK_VALUE(!result.empty(), "FpML document has no swap streams");
    return result;
}

std::vector<date> implied_grid(const state& state, const xmlNode* stream)
{
    const reader                  parser(state);
    const auto*                   dates          = required(stream, "calculationPeriodDates");
    const auto*                   frequency_node = required(dates, "calculationPeriodFrequency");
    calculation_period_convention period_rules;
    schedule_dates                stated_dates;
    period_rules.calculation_period_frequency_ = frequency(frequency_node);
    const auto* effective                      = path(dates, "effectiveDate/unadjustedDate");
    const auto* termination                    = path(dates, "terminationDate/unadjustedDate");
    stated_dates.effective_date_ =
        effective ? date_value(effective)
                  : parser.resolved_date(required(dates, "relativeEffectiveDate"));
    stated_dates.termination_date_ =
        termination ? date_value(termination)
                    : parser.resolved_date(required(dates, "relativeTerminationDate"));
    const auto roll = value(frequency_node, "rollConvention");
    if (roll == "FRN" || roll == "TBILL" || roll == "SFE")
    {
        period_rules.roll_convention_ = fpml_roll_convention(roll,
            roll == "TBILL" ? parser.center("USNY")
            : roll == "FRN" ? parser.calendar_for(child(dates, "calculationPeriodDatesAdjustments"))
                            : nullptr);
    }
    else if (roll == "IMMAUD")
    {
        period_rules.roll_convention_ =
            util::make_ptr_const<market_roll>(true, parser.center("AUSY"), nullptr);
    }
    else if (roll == "IMMCAD")
    {
        period_rules.roll_convention_ = util::make_ptr_const<market_roll>(false,
            parser.center("GBLO"),
            util::make_ptr_const<calendar_sequence>(
                std::vector<ptr_const<calendar>>{parser.center("CATO"), parser.center("CAMO")}));
    }
    else
    {
        period_rules.roll_convention_ = business_day_convention::from_string(
            !roll.empty() && roll.front() >= '0' && roll.front() <= '9' ? "(" + roll + ")" : roll);
    }
    if (const auto* first = child(dates, "firstRegularPeriodStartDate"))
    {
        stated_dates.first_regular_period_start_date_ = date_value(first);
    }
    if (const auto* last = child(dates, "lastRegularPeriodEndDate"))
    {
        stated_dates.last_regular_period_end_date_ = date_value(last);
    }
    const auto                                         stub  = value(dates, "stubPeriodType");
    const std::map<std::string, stub_period_type_enum> stubs = {
        {"ShortInitial", stub_period_type_enum::SHORT_INITIAL},
        {"LongInitial", stub_period_type_enum::LONG_INITIAL},
        {"ShortFinal", stub_period_type_enum::SHORT_FINAL},
        {"LongFinal", stub_period_type_enum::LONG_FINAL}};
    if (!stub.empty())
    {
        period_rules.stub_period_type_ = stubs.at(stub);
    }
    auto result = schedule::generate_unadjusted_dates(
        period_rules, stated_dates, state.options_.max_periods_);
    const auto first = stated_dates.first_regular_period_start_date_.value_or(
        std::get<date>(stated_dates.effective_date_));
    const auto last = stated_dates.last_regular_period_end_date_.value_or(
        std::get<date>(stated_dates.termination_date_));
    std::erase_if(result, [&](const auto& d) { return d < first || d > last; });
    return result;
}
}  // namespace datetime::fpml::detail
