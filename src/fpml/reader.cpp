/* SPDX-License-Identifier: GPL-3.0-or-later OR Commercial */
#include "detail.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "business_day_convention/business_day_convention_shift.h"
#include "calendar/calendar_sequence.h"
#include "schedule/schedule.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <set>

namespace datetime::fpml::detail
{
namespace
{
int integer(const xmlNode* node)
{
    auto input = content(node);
    if (!input.empty() && input.front() == '+')
    {
        input.erase(0, 1);
    }
    int result              = 0;
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), result);
    if (error != std::errc{} || end != input.data() + input.size())
    {
        throw std::invalid_argument("FpML integer exceeds supported range");
    }
    return result;
}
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
    throw std::invalid_argument("Invalid FpML boolean");
}
date date_value(const xmlNode* node)
{
    const auto input = content(node);
    // DateTime represents civil dates, not XML Schema dates with timezones or BCE years.
    if (input.size() != 10 || input[4] != '-' || input[7] != '-')
    {
        throw std::invalid_argument("Schedule requires an ISO civil date without a timezone");
    }
    const auto result = date::from_string(input);
    if (!result.ymd().ok())
    {
        throw std::invalid_argument("Invalid FpML civil date");
    }
    return result;
}
std::optional<tenor> frequency(const xmlNode* node)
{
    const auto unit  = value(node, "period");
    const auto count = integer(required(node, "periodMultiplier"));
    if (unit == "T")
    {
        if (count != 1)
        {
            throw std::invalid_argument("FpML term frequency requires multiplier 1");
        }
        return std::nullopt;
    }
    if (count <= 0)
    {
        throw std::invalid_argument("FpML frequency must be positive");
    }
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
    throw std::invalid_argument("Unsupported FpML date basis");
}

class offset_rule final : public business_day_convention
{
public:
    offset_rule(tenor amount, ptr_const<calendar> days)
        : business_day_convention(std::move(days)), amount_(amount)
    {
    }
    date adjust(const date& input) const override
    {
        if (amount_.unit() == tenor_unit_enum::BUSINESS_DAY)
        {
            if (!holidays_)
            {
                throw std::invalid_argument("Business offset needs calendars");
            }
            return holidays_->add_business_days(input, amount_.n());
        }
        const auto n = std::int64_t(amount_.n());
        if (amount_.is_month_based_interval())
        {
            const auto months = n * (amount_.unit() == tenor_unit_enum::YEAR ? 12 : 1);
            const auto target = std::int64_t(input.year()) * 12 + input.month() - 1 + months;
            if (target < -32767LL * 12 || target > 32767LL * 12 + 11)
            {
                throw std::invalid_argument("Date offset exceeds supported range");
            }
            return input.add_months(static_cast<int>(months));
        }
        const auto days = n * (amount_.unit() == tenor_unit_enum::WEEK ? 7 : 1);
        if (days < (date(-32767, 1, 1) - input).count() ||
            days > (date(32767, 12, 31) - input).count())
        {
            throw std::invalid_argument("Date offset exceeds supported range");
        }
        return input + date::days{days};
    }

private:
    tenor amount_;
};

// FpML RollConventionEnum FRN, TBILL or SFE. FRN and TBILL need their resolved
// calendar; report a missing one as malformed input, like the other FpML checks.
ptr_const<business_day_convention> fpml_roll(
    const std::string& roll, const ptr_const<calendar>& days)
{
    const auto convention = roll == "FRN"     ? business_day_convention_enum::FRN
                            : roll == "TBILL" ? business_day_convention_enum::TBILL
                                              : business_day_convention_enum::SFE;
    if (business_day_convention_from_convention::requires_calendar(convention) && !days)
    {
        throw std::invalid_argument("FRN and TBILL rolls require their resolved business calendar");
    }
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
        if (found == state_.options_.calendars_.end() || !found->second)
        {
            throw std::invalid_argument(
                "No holiday calendar supplied for FpML business center " + code);
        }
        return found->second;
    }
    ptr_const<calendar> calendar_for(const xmlNode* node) const
    {
        auto* centers = child(node, "businessCenters");
        if (const auto* ref = child(node, "businessCentersReference"))
        {
            centers = resolve(state_, ref, "businessCenters");
        }
        if (!centers)
        {
            return nullptr;
        }
        std::vector<ptr_const<calendar>> days;
        for (auto* c = centers->children; c; c = c->next)
        {
            if (named(c, "businessCenter"))
            {
                days.push_back(center(content(c)));
            }
        }
        if (days.empty())
        {
            throw std::invalid_argument("Empty FpML business centers");
        }
        return days.size() == 1 ? days.front()
                                : util::make_ptr_const<calendar_sequence>(std::move(days));
    }
    ptr_const<business_day_convention> adjustment(const xmlNode* node) const
    {
        if (!node)
        {
            return nullptr;
        }
        if (const auto* ref = child(node, "dateAdjustmentsReference"))
        {
            node = resolve(state_, ref);
        }
        auto name = value(node, "businessDayConvention");
        if (name.empty())
        {
            throw std::invalid_argument("Missing FpML business day convention");
        }
        const std::map<std::string, business_day_convention_enum> conventions = {
            {"NONE", business_day_convention_enum::UNADJUSTED},
            {"FOLLOWING", business_day_convention_enum::FOLLOWING},
            {"PRECEDING", business_day_convention_enum::PRECEDING},
            {"MODFOLLOWING", business_day_convention_enum::MODIFIED_FOLLOWING},
            {"MODPRECEDING", business_day_convention_enum::MODIFIED_PRECEDING},
            {"NEAREST", business_day_convention_enum::NEAREST_FOLLOWING}};
        const auto found = conventions.find(name);
        if (found == conventions.end())
        {
            throw std::invalid_argument("Unknown FpML business day convention");
        }
        auto days = calendar_for(node);
        if (!days && name != "NONE")
        {
            throw std::invalid_argument("Adjusted dates require explicit calendars");
        }
        return util::make_ptr_const<business_day_convention_from_convention>(
            found->second, std::move(days));
    }
    tenor offset_amount(const xmlNode* node) const
    {
        const auto count = integer(required(node, "periodMultiplier"));
        const auto unit  = value(node, "period");
        if (unit == "D")
        {
            const auto kind = value(node, "dayType");
            if (kind != "Business" && kind != "Calendar" && !(count == 0 && kind.empty()))
            {
                throw std::invalid_argument("Nonzero day offset requires an explicit dayType");
            }
            const auto work = count < 0 ? -std::int64_t(count) : std::int64_t(count);
            if (kind == "Business" &&
                static_cast<std::uint64_t>(work) > state_.options_.max_periods_)
            {
                throw std::invalid_argument("Business-day offset exceeds configured work limit");
            }
            return tenor(
                count, kind == "Business" ? tenor_unit_enum::BUSINESS_DAY : tenor_unit_enum::DAY);
        }
        if (unit != "W" && unit != "M" && unit != "Y")
        {
            throw std::invalid_argument("Unsupported FpML offset unit");
        }
        return tenor(std::to_string(count) + unit);
    }
    ptr_const<business_day_convention> offset(const xmlNode* node, bool adjust) const
    {
        if (!node)
        {
            return nullptr;
        }
        const auto                                      amount = offset_amount(node);
        std::vector<ptr_const<business_day_convention>> steps;
        steps.push_back(util::make_ptr_const<offset_rule>(
            amount, amount.unit() == tenor_unit_enum::BUSINESS_DAY ? calendar_for(node) : nullptr));
        if (adjust)
        {
            steps.push_back(adjustment(node));
        }
        return util::make_ptr_const<business_day_convention_sequence>(std::move(steps));
    }
    date resolved_date(const xmlNode* node, std::set<const xmlNode*>& visiting) const
    {
        if (!node || !visiting.insert(node).second || visiting.size() > 256)
        {
            throw std::invalid_argument("Missing, cyclic or excessive FpML date reference chain");
        }
        date result;
        if (const auto* ref = child(node, "dateRelativeTo"))
        {
            result = resolved_date(resolve(state_, ref), visiting);
            result = offset(node, true)->adjust(result);
            if (const auto* extra = child(node, "relativeDateAdjustments"))
            {
                result = adjustment(extra)->adjust(result);
            }
        }
        else if (const auto* unadjusted = child(node, "unadjustedDate"))
        {
            result = date_value(unadjusted);
            if (const auto* rule = child(node, "dateAdjustments"))
            {
                result = adjustment(rule)->adjust(result);
            }
            else if (child(node, "dateAdjustmentsReference"))
            {
                result = adjustment(node)->adjust(result);
            }
        }
        else
        {
            result = date_value(node);
        }
        if (const auto* cached = child(node, "adjustedDate");
            cached && date_value(cached) != result)
        {
            throw std::invalid_argument("FpML cached adjusted date disagrees with resolved date");
        }
        visiting.erase(node);
        return result;
    }
    date resolved_date(const xmlNode* node) const
    {
        std::set<const xmlNode*> visiting;
        return resolved_date(node, visiting);
    }
    relative_date_offset relative_input(const xmlNode* node) const
    {
        relative_date_offset result;
        result.reference_ = attribute(required(node, "dateRelativeTo"), "href");
        result.offset_    = offset_amount(node);
        if (result.offset_.unit() == tenor_unit_enum::BUSINESS_DAY)
        {
            result.calendar_ = calendar_for(node);
        }
        result.date_adjustments_          = adjustment(node);
        result.relative_date_adjustments_ = adjustment(child(node, "relativeDateAdjustments"));
        if (const auto* cached = child(node, "adjustedDate"))
        {
            result.adjusted_date_ = date_value(cached);
        }
        return result;
    }
    swap_leg leg(const xmlNode* stream) const
    {
        const auto*         dates   = required(stream, "calculationPeriodDates");
        const auto*         periods = required(dates, "calculationPeriodFrequency");
        const auto*         calc    = required(stream, "calculationPeriodAmount/calculation");
        schedule_parameters p;
        p.max_periods_                  = state_.options_.max_periods_;
        p.calculation_period_frequency_ = frequency(periods);
        p.calculation_period_dates_adjustments_ =
            adjustment(required(dates, "calculationPeriodDatesAdjustments"));
        for (bool termination : {false, true})
        {
            const auto* absolute = child(dates, termination ? "terminationDate" : "effectiveDate");
            auto&       destination = termination ? p.termination_date_ : p.effective_date_;
            if (absolute)
            {
                destination = date_value(required(absolute, "unadjustedDate"));
                (termination ? p.termination_date_adjustments_ : p.effective_date_adjustments_) =
                    adjustment(required(absolute, "dateAdjustments"));
                (void)resolved_date(absolute);
            }
            else
            {
                const auto* relative = required(
                    dates, termination ? "relativeTerminationDate" : "relativeEffectiveDate");
                destination            = relative_input(relative);
                const auto* referenced = resolve(state_, required(relative, "dateRelativeTo"));
                p.reference_dates_[attribute(referenced, "id")] = resolved_date(referenced);
            }
        }
        const auto roll = value(periods, "rollConvention");
        if (roll == "FRN" || roll == "TBILL" || roll == "SFE")
        {
            p.roll_convention_ = fpml_roll(roll,
                roll == "TBILL" ? center("USNY")
                : roll == "FRN" ? calendar_for(child(dates, "calculationPeriodDatesAdjustments"))
                                : nullptr);
        }
        else if (roll == "IMMAUD")
        {
            p.roll_convention_ = util::make_ptr_const<market_roll>(true, center("AUSY"), nullptr);
        }
        else if (roll == "IMMCAD")
        {
            p.roll_convention_ = util::make_ptr_const<market_roll>(false,
                center("GBLO"),
                util::make_ptr_const<calendar_sequence>(
                    std::vector<ptr_const<calendar>>{center("CATO"), center("CAMO")}));
        }
        else
        {
            p.roll_convention_ = business_day_convention::from_string(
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
            p.stub_period_type_ = stubs.at(content(stub));
        }
        if (const auto* first = child(dates, "firstPeriodStartDate"))
        {
            p.first_period_start_date_             = date_value(required(first, "unadjustedDate"));
            p.first_period_start_date_adjustments_ = adjustment(required(first, "dateAdjustments"));
        }
        if (const auto* first = child(dates, "firstRegularPeriodStartDate"))
        {
            p.first_regular_period_start_date_ = date_value(first);
        }
        if (const auto* last = child(dates, "lastRegularPeriodEndDate"))
        {
            p.last_regular_period_end_date_ = date_value(last);
        }
        p.day_count_fraction_ =
            util::make_ptr_const<day_count_fraction>(from_string(value(calc, "dayCountFraction")));
        const auto* pay = required(stream, "paymentDates");
        if (const auto* ref = child(pay, "calculationPeriodDatesReference");
            ref && resolve(state_, ref) != dates)
        {
            throw std::invalid_argument("Payment calculation-period reference crosses streams");
        }
        payment_dates payments;
        payments.payment_frequency_   = frequency(required(pay, "paymentFrequency"));
        payments.term_                = !payments.payment_frequency_;
        payments.pay_relative_to_     = relative_to(value(pay, "payRelativeTo"));
        payments.payment_days_offset_ = business_day_convention_sequence::compose(
            offset(child(pay, "paymentDaysOffset"), false),
            adjustment(required(pay, "paymentDatesAdjustments")));
        if (const auto* first = child(pay, "firstPaymentDate"))
        {
            payments.first_payment_date_ = date_value(first);
        }
        if (const auto* last = child(pay, "lastRegularPaymentDate"))
        {
            payments.last_regular_payment_date_ = date_value(last);
        }
        if (child(pay, "valuationDatesReference") ||
            payments.pay_relative_to_ == pay_relative_to_enum::VALUATION_DATE ||
            payments.pay_relative_to_ == pay_relative_to_enum::LAST_PRICING_DATE)
        {
            throw std::invalid_argument(
                "Valuation/pricing payment anchors require a resolved external schedule");
        }
        p.payments_        = payments;
        const auto* resets = child(stream, "resetDates");
        if (resets)
        {
            if (resolve(state_, required(resets, "calculationPeriodDatesReference")) != dates)
            {
                throw std::invalid_argument("Reset calculation-period reference crosses streams");
            }
            reset_dates terms;
            const auto  basis = value(resets, "resetRelativeTo");
            if (!basis.empty())
            {
                terms.reset_relative_to_ = relative_to(basis);
            }
            const auto* freq               = required(resets, "resetFrequency");
            terms.reset_frequency_         = frequency(freq);
            terms.term_                    = !terms.reset_frequency_;
            terms.reset_dates_adjustments_ = adjustment(required(resets, "resetDatesAdjustments"));
            terms.reset_calendar_          = calendar_for(child(resets, "resetDatesAdjustments"));
            const auto weekly              = value(freq, "weeklyRollConvention");
            if (!weekly.empty())
            {
                const std::vector<std::string> days = {
                    "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
                if (weekly == "TBILL")
                {
                    terms.weekly_tbill_   = true;
                    terms.reset_calendar_ = center("USNY");
                }
                else
                {
                    const auto found = std::find(days.begin(), days.end(), weekly);
                    if (found == days.end())
                    {
                        throw std::invalid_argument("Unknown FpML weekly reset roll");
                    }
                    terms.weekly_roll_day_ = static_cast<unsigned>(found - days.begin() + 1);
                }
            }
            const auto* fixing = required(resets, "fixingDates");
            if (resolve(state_, required(fixing, "dateRelativeTo")) != resets)
            {
                throw std::invalid_argument("Fixing dates must reference their reset schedule");
            }
            terms.fixing_dates_ = offset(fixing, true);
            if (const auto* initial = child(resets, "initialFixingDate"))
            {
                if (resolve(state_, required(initial, "dateRelativeTo")) == resets)
                {
                    if (child(initial, "adjustedDate"))
                    {
                        throw std::invalid_argument("Cached initial fixing on a schedule reference "
                                                    "requires a resolved date");
                    }
                    terms.initial_fixing_dates_ = offset(initial, true);
                }
                else
                {
                    terms.initial_fixing_date_ = resolved_date(initial);
                }
            }
            if (const auto* cutoff = child(resets, "rateCutOffDaysOffset"))
            {
                const auto amount = offset_amount(cutoff);
                if (amount.unit() != tenor_unit_enum::BUSINESS_DAY || amount.n() >= 0)
                {
                    throw std::invalid_argument(
                        "Rate cutoff requires a negative business-day offset");
                }
                terms.rate_cut_off_days_offset_ = amount.n();
            }
            p.resets_ = terms;
        }
        if (const auto* ref = child(pay, "resetDatesReference");
            ref && resolve(state_, ref) != resets)
        {
            throw std::invalid_argument("Payment reset reference crosses streams");
        }
        principal_exchange_dates exchanges;
        if (const auto* terms = child(stream, "principalExchanges"))
        {
            exchanges.initial_exchange_      = boolean(required(terms, "initialExchange"));
            exchanges.final_exchange_        = boolean(required(terms, "finalExchange"));
            exchanges.intermediate_exchange_ = boolean(required(terms, "intermediateExchange"));
            p.principal_exchanges_           = exchanges;
        }
        std::string currency;
        if (const auto* linked = child(calc, "fxLinkedNotionalSchedule"))
        {
            currency           = value(linked, "varyingNotionalCurrency");
            const auto* fixing = required(linked, "varyingNotionalFixingDates");
            if (!resets || !p.resets_ ||
                resolve(state_, required(fixing, "dateRelativeTo")) != resets)
            {
                throw std::invalid_argument(
                    "FX fixing dates require their stream's reset reference");
            }
            fx_reset_dates fx;
            fx.frequency_          = fx_reset_frequency_enum::CALCULATION_PERIOD;
            fx.fixing_relative_to_ = p.resets_->reset_relative_to_;
            fx.fixing_days_offset_ = util::make_ptr_const<business_day_convention_sequence>(
                std::vector<ptr_const<business_day_convention>>{
                    p.resets_->reset_dates_adjustments_, offset(fixing, true)});
            fx.initial_notional_known_ = child(linked, "initialValue") != nullptr;
            p.fx_resets_               = fx;
            const auto* interim = required(linked, "varyingNotionalInterimExchangePaymentDates");
            if (resolve(state_, required(interim, "dateRelativeTo")) != pay)
            {
                throw std::invalid_argument(
                    "FX interim exchange dates require their payment reference");
            }
            if (payments.payment_frequency_ != p.calculation_period_frequency_ || payments.term_)
            {
                throw std::invalid_argument("FX interim payment-relative offsets require matching "
                                            "calculation/payment frequencies");
            }
            exchanges.intermediate_exchange_days_offset_ = offset(interim, true);
            p.principal_exchanges_                       = exchanges;
        }
        else
        {
            const auto* notional = required(calc, "notionalSchedule/notionalStepSchedule");
            currency             = value(notional, "currency");
            for (auto* step = notional->children; step; step = step->next)
            {
                if (named(step, "step"))
                {
                    exchanges.notional_change_dates_.push_back(
                        date_value(required(step, "stepDate")));
                }
            }
            if (p.principal_exchanges_)
            {
                p.principal_exchanges_ = exchanges;
            }
        }
        const auto method = value(calc, "compoundingMethod");
        p.compounding_    = !method.empty() && method != "None";
        if (const auto* first = child(dates, "firstCompoundingPeriodEndDate"))
        {
            p.first_compounding_period_end_date_ = date_value(first);
        }
        if (const auto* flows = child(stream, "cashflows");
            flows && !boolean(required(flows, "cashflowsMatchParameters")))
        {
            throw std::invalid_argument(
                "Explicit nonmatching cashflows require an explicit cashflow importer");
        }
        (void)schedule(p);  // Validate the complete date mapping before returning it.
        return {attribute(stream, "id"), std::move(currency), std::move(p)};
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
    if (result.empty())
    {
        throw std::invalid_argument("FpML document has no swap streams");
    }
    return result;
}

std::vector<date> implied_grid(const state& state, const xmlNode* stream)
{
    const reader        parser(state);
    const auto*         dates          = required(stream, "calculationPeriodDates");
    const auto*         frequency_node = required(dates, "calculationPeriodFrequency");
    schedule_parameters p;
    p.max_periods_                  = state.options_.max_periods_;
    p.calculation_period_frequency_ = frequency(frequency_node);
    const auto* effective           = path(dates, "effectiveDate/unadjustedDate");
    const auto* termination         = path(dates, "terminationDate/unadjustedDate");
    p.effective_date_               = effective ? date_value(effective)
                                                : parser.resolved_date(required(dates, "relativeEffectiveDate"));
    p.termination_date_             = termination
                                          ? date_value(termination)
                                          : parser.resolved_date(required(dates, "relativeTerminationDate"));
    const auto roll                 = value(frequency_node, "rollConvention");
    if (roll == "FRN" || roll == "TBILL" || roll == "SFE")
    {
        p.roll_convention_ = fpml_roll(roll,
            roll == "TBILL" ? parser.center("USNY")
            : roll == "FRN" ? parser.calendar_for(child(dates, "calculationPeriodDatesAdjustments"))
                            : nullptr);
    }
    else if (roll == "IMMAUD")
    {
        p.roll_convention_ =
            util::make_ptr_const<market_roll>(true, parser.center("AUSY"), nullptr);
    }
    else if (roll == "IMMCAD")
    {
        p.roll_convention_ = util::make_ptr_const<market_roll>(false,
            parser.center("GBLO"),
            util::make_ptr_const<calendar_sequence>(
                std::vector<ptr_const<calendar>>{parser.center("CATO"), parser.center("CAMO")}));
    }
    else
    {
        p.roll_convention_ = business_day_convention::from_string(
            !roll.empty() && roll.front() >= '0' && roll.front() <= '9' ? "(" + roll + ")" : roll);
    }
    if (const auto* first = child(dates, "firstRegularPeriodStartDate"))
    {
        p.first_regular_period_start_date_ = date_value(first);
    }
    if (const auto* last = child(dates, "lastRegularPeriodEndDate"))
    {
        p.last_regular_period_end_date_ = date_value(last);
    }
    const auto                                         stub  = value(dates, "stubPeriodType");
    const std::map<std::string, stub_period_type_enum> stubs = {
        {"ShortInitial", stub_period_type_enum::SHORT_INITIAL},
        {"LongInitial", stub_period_type_enum::LONG_INITIAL},
        {"ShortFinal", stub_period_type_enum::SHORT_FINAL},
        {"LongFinal", stub_period_type_enum::LONG_FINAL}};
    if (!stub.empty())
    {
        p.stub_period_type_ = stubs.at(stub);
    }
    auto       result = schedule(p).unadjusted_dates();
    const auto first =
        p.first_regular_period_start_date_.value_or(std::get<date>(p.effective_date_));
    const auto last = p.last_regular_period_end_date_.value_or(std::get<date>(p.termination_date_));
    std::erase_if(result, [&](const auto& d) { return d < first || d > last; });
    return result;
}
}  // namespace datetime::fpml::detail
