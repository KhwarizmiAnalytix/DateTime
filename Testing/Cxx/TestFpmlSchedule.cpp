// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"
#include "schedule_terms.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "fixture_path.h"

#include "adapters/xml.h"
#include <gtest/gtest.h>

#include <charconv>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace
{
namespace dt  = datetime;
using element = serialization::adapters::xml_element;

const element* find_child(const element& parent, std::string_view name)
{
    for (const auto& nested : parent.children)
    {
        if (nested.name == name)
        {
            return &nested;
        }
    }
    return nullptr;
}

const element& child(const element& parent, const char* name)
{
    const auto* result = find_child(parent, name);
    if (!result)
    {
        throw std::invalid_argument(std::string("Missing FpML element: ") + name);
    }
    return *result;
}

std::string text(const element& value)
{
    if (value.text.empty())
    {
        throw std::invalid_argument("Empty FpML element: " + value.name);
    }
    return value.text;
}

std::string attribute(const element& value, const char* name)
{
    const auto found = value.attributes.find(name);
    if (found == value.attributes.end())
    {
        throw std::invalid_argument(std::string("Missing FpML attribute: ") + name);
    }
    return found->second;
}

int integer(const element& value)
{
    const auto input        = text(value);
    int        result       = 0;
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), result);
    if (error != std::errc{} || end != input.data() + input.size())
    {
        throw std::invalid_argument("Invalid FpML integer");
    }
    return result;
}

bool boolean(const element& value)
{
    const auto input = text(value);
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

dt::tenor frequency(const element& value)
{
    return dt::tenor(
        std::to_string(integer(child(value, "periodMultiplier"))) + text(child(value, "period")));
}

dt::pay_relative_to_enum relative_to(const element& value)
{
    const auto input = text(value);
    if (input == "CalculationPeriodStartDate")
    {
        return dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    }
    if (input == "CalculationPeriodEndDate")
    {
        return dt::pay_relative_to_enum::CALCULATION_PERIOD_END_DATE;
    }
    throw std::invalid_argument("Unsupported FpML relative-to date");
}

std::string read_fixture(const char* name)
{
    const auto    directory = dt::test_support::fpml_fixture_directory();
    std::ifstream input(directory / name);
    if (!input)
    {
        throw std::runtime_error("Cannot open FpML fixture: " + (directory / name).string());
    }
    std::ostringstream output;
    output << input.rdbuf();
    return output.str();
}

struct loaded_leg
{
    std::string                id_;
    std::string                currency_;
    std::optional<std::string> reference_currency_;
    dt::schedule               schedule_;
};

struct date_offset
{
    dt::ptr_const<dt::business_day_convention> shift_;
    dt::ptr_const<dt::business_day_convention> adjustment_;
};

// Test-only adapter for the checked-in parametric FpML examples. XML reading and
// reference resolution stay outside the public DateTime schedule API.
class fpml_fixture
{
public:
    explicit fpml_fixture(std::string_view xml) : document_(serialization::adapters::read_xml(xml))
    {
        if (document_->name != "dataDocument" ||
            document_->namespace_uri != "http://www.fpml.org/FpML-5/confirmation")
        {
            throw std::invalid_argument("Expected FpML confirmation dataDocument");
        }
        index(*document_);
        // Illustrative, explicit calendars, not historical market holiday data.
        calendars_.emplace("FRPA",
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY,
                std::vector<dt::date>{{1995, 6, 14}, {1995, 12, 14}}));
        calendars_.emplace("GBLO",
            dt::util::make_ptr_const<dt::calendar_single>(
                dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{1994, 12, 13}}));
        calendars_.emplace("JPTO",
            dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY,
                std::vector<dt::date>{{2006, 1, 10}, {2006, 4, 11}}));
        calendars_.emplace("USNY",
            dt::util::make_ptr_const<dt::calendar_single>(
                dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2006, 1, 16}}));
    }

    std::vector<loaded_leg> build() const
    {
        std::vector<loaded_leg> result;
        for (const auto& stream : child(child(*document_, "trade"), "swap").children)
        {
            if (stream.name == "swapStream")
            {
                result.push_back(build_leg(stream));
            }
        }
        if (result.empty())
        {
            throw std::invalid_argument("FpML swap has no streams");
        }
        return result;
    }

private:
    void index(const element& node)
    {
        if (const auto id = node.attributes.find("id"); id != node.attributes.end())
        {
            if (!ids_.emplace(id->second, &node).second)
            {
                throw std::invalid_argument("Duplicate FpML id");
            }
        }
        for (const auto& nested : node.children)
        {
            index(nested);
        }
    }

    const element& reference(const element& value, const char* expected) const
    {
        const auto found = ids_.find(attribute(value, "href"));
        if (found == ids_.end() || found->second->name != expected)
        {
            throw std::invalid_argument("Unresolved or wrong-type FpML reference");
        }
        return *found->second;
    }

    dt::ptr_const<dt::calendar> calendar(const element& value) const
    {
        const auto* centers = find_child(value, "businessCenters");
        if (const auto* ref = find_child(value, "businessCentersReference"))
        {
            centers = &reference(*ref, "businessCenters");
        }
        if (!centers)
        {
            return nullptr;
        }
        std::vector<dt::ptr_const<dt::calendar>> selected;
        for (const auto& center : centers->children)
        {
            const auto found = calendars_.find(text(center));
            if (found == calendars_.end())
            {
                throw std::invalid_argument("Unknown FpML business center");
            }
            selected.push_back(found->second);
        }
        if (selected.empty())
        {
            throw std::invalid_argument("Empty FpML business centers");
        }
        if (selected.size() == 1)
        {
            return selected.front();
        }
        return dt::util::make_ptr_const<dt::calendar_sequence>(std::move(selected));
    }

    dt::ptr_const<dt::business_day_convention> adjustment(const element& value) const
    {
        const auto                       name = text(child(value, "businessDayConvention"));
        dt::business_day_convention_enum convention;
        if (name == "NONE")
        {
            convention = dt::business_day_convention_enum::UNADJUSTED;
        }
        else if (name == "MODFOLLOWING")
        {
            convention = dt::business_day_convention_enum::MODIFIED_FOLLOWING;
        }
        else if (name == "FOLLOWING")
        {
            convention = dt::business_day_convention_enum::FOLLOWING;
        }
        else if (name == "PRECEDING")
        {
            convention = dt::business_day_convention_enum::PRECEDING;
        }
        else
        {
            throw std::invalid_argument("Unsupported fixture business day convention");
        }
        return dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            convention, calendar(value));
    }

    date_offset offset(const element& value) const
    {
        if (text(child(value, "period")) != "D")
        {
            throw std::invalid_argument("Expected day offset");
        }
        date_offset result{nullptr, adjustment(value)};
        const auto  count = integer(child(value, "periodMultiplier"));
        if (count == 0)
        {
            return result;
        }
        const auto kind = text(child(value, "dayType"));
        auto       days = calendar(value);
        if (kind == "Calendar")
        {
            days = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::NONE);
        }
        else if (kind != "Business")
        {
            throw std::invalid_argument("Unsupported FpML day type");
        }
        result.shift_ = dt::util::make_ptr_const<dt::business_day_convention_offset>(
            dt::tenor(count, dt::tenor_unit_enum::BUSINESS_DAY), days);
        return result;
    }

    dt::relative_date_convention relative_input(const element& value) const
    {
        dt::relative_date_convention result;
        result.reference_                      = attribute(child(value, "dateRelativeTo"), "href");
        const auto                  unit       = text(child(value, "period"));
        const auto                  multiplier = integer(child(value, "periodMultiplier"));
        const auto*                 day_type   = find_child(value, "dayType");
        dt::tenor                   amount;
        dt::ptr_const<dt::calendar> days;
        if (unit == "D")
        {
            const bool business = day_type && text(*day_type) == "Business";
            if (day_type && !business && text(*day_type) != "Calendar")
            {
                throw std::invalid_argument("Unsupported relative date day type");
            }
            amount = dt::tenor(multiplier,
                business ? dt::tenor_unit_enum::BUSINESS_DAY : dt::tenor_unit_enum::DAY);
            days   = business ? calendar(value) : nullptr;
        }
        else
        {
            amount = frequency(value);
        }
        result.offset_roll_convention_ = dt::business_day_convention_sequence::compose(
            dt::util::make_ptr_const<dt::business_day_convention_offset>(amount, days),
            adjustment(value));
        if (const auto* extra = find_child(value, "relativeDateAdjustments"))
        {
            result.relative_date_roll_convention_ = adjustment(*extra);
        }
        if (const auto* cached = find_child(value, "adjustedDate"))
        {
            result.adjusted_date_ = dt::date::from_string(text(*cached));
        }
        return result;
    }

    dt::adjustable_or_relative_date endpoint(
        const element& dates, const char* absolute, const char* relative) const
    {
        if (const auto* value = find_child(dates, absolute))
        {
            return dt::date::from_string(text(child(*value, "unadjustedDate")));
        }
        return relative_input(child(dates, relative));
    }

    loaded_leg build_leg(const element& stream) const
    {
        const auto& dates   = child(stream, "calculationPeriodDates");
        const auto& periods = child(dates, "calculationPeriodFrequency");
        auto        roll    = text(child(periods, "rollConvention"));
        if (roll.front() >= '0' && roll.front() <= '9')
        {
            roll = "(" + roll + ")";
        }
        const auto& calculation = child(child(stream, "calculationPeriodAmount"), "calculation");
        dt::testing::schedule_terms terms;
        terms.effective_date_   = endpoint(dates, "effectiveDate", "relativeEffectiveDate");
        terms.termination_date_ = endpoint(dates, "terminationDate", "relativeTerminationDate");
        terms.calculation_period_dates_roll_convention_ =
            adjustment(child(dates, "calculationPeriodDatesAdjustments"));
        terms.calculation_period_frequency_ = frequency(periods);
        terms.roll_convention_              = dt::business_day_convention::from_string(roll);
        terms.day_count_fraction_           = dt::util::make_ptr_const<dt::day_count_fraction>(
            dt::from_string(text(child(calculation, "dayCountFraction"))));
        if (const auto* effective = find_child(dates, "effectiveDate"))
        {
            terms.effective_date_roll_convention_ =
                adjustment(child(*effective, "dateAdjustments"));
        }
        if (const auto* termination = find_child(dates, "terminationDate"))
        {
            terms.termination_date_roll_convention_ =
                adjustment(child(*termination, "dateAdjustments"));
        }
        if (find_child(dates, "relativeEffectiveDate") ||
            find_child(dates, "relativeTerminationDate"))
        {
            std::map<std::string, dt::adjustable_or_relative_date> inputs;
            for (const auto& [id, value] : ids_)
            {
                const auto& name = value->name;
                if (name == "tradeDate")
                {
                    inputs.emplace(id, dt::date::from_string(text(*value)));
                }
                else if (name == "relativeEffectiveDate" || name == "relativeTerminationDate")
                {
                    inputs.emplace(id, relative_input(*value));
                }
                else if (name == "effectiveDate" || name == "terminationDate")
                {
                    auto resolved = dt::date::from_string(text(child(*value, "unadjustedDate")));
                    if (const auto* rule = find_child(*value, "dateAdjustments"))
                    {
                        resolved = adjustment(*rule)->adjust(resolved);
                    }
                    inputs.emplace(id, resolved);
                }
            }
            terms.reference_dates_ = std::move(inputs);
        }
        const auto& pay = child(stream, "paymentDates");
        if (&reference(child(pay, "calculationPeriodDatesReference"), "calculationPeriodDates") !=
            &dates)
        {
            throw std::invalid_argument("Payment reference points to another stream");
        }
        dt::payment_convention payments;
        payments.payment_frequency_ = frequency(child(pay, "paymentFrequency"));
        payments.pay_relative_to_   = relative_to(child(pay, "payRelativeTo"));
        dt::ptr_const<dt::business_day_convention> payment_lag;
        if (const auto* lag = find_child(pay, "paymentDaysOffset"))
        {
            const auto parsed = offset(*lag);
            payment_lag =
                dt::business_day_convention_sequence::compose(parsed.shift_, parsed.adjustment_);
        }
        payments.payment_dates_roll_convention_ = dt::business_day_convention_sequence::compose(
            payment_lag, adjustment(child(pay, "paymentDatesAdjustments")));
        terms.payments_                            = payments;
        const auto*                         resets = find_child(stream, "resetDates");
        std::optional<dt::reset_convention> rate_resets;
        if (resets)
        {
            if (&reference(child(*resets, "calculationPeriodDatesReference"),
                    "calculationPeriodDates") != &dates)
            {
                throw std::invalid_argument("Unsupported reset schedule reference/frequency");
            }
            const auto& fixing = child(*resets, "fixingDates");
            if (&reference(child(fixing, "dateRelativeTo"), "resetDates") != resets)
            {
                throw std::invalid_argument("Rate fixing references another reset schedule");
            }
            const auto parsed = offset(fixing);
            rate_resets.emplace();
            rate_resets->reset_relative_to_ = relative_to(child(*resets, "resetRelativeTo"));
            rate_resets->reset_dates_roll_convention_ =
                adjustment(child(*resets, "resetDatesAdjustments"));
            rate_resets->fixing_roll_convention_ =
                dt::business_day_convention_sequence::compose(parsed.shift_, parsed.adjustment_);
            const auto reset_frequency = frequency(child(*resets, "resetFrequency"));
            if (reset_frequency != frequency(periods))
            {
                rate_resets->reset_frequency_ = reset_frequency;
            }
            terms.resets_ = rate_resets;
        }
        dt::principal_exchange_convention exchanges;
        if (const auto* exchange = find_child(stream, "principalExchanges"))
        {
            exchanges.initial_exchange_      = boolean(child(*exchange, "initialExchange"));
            exchanges.intermediate_exchange_ = boolean(child(*exchange, "intermediateExchange"));
            exchanges.final_exchange_        = boolean(child(*exchange, "finalExchange"));
            terms.principal_exchanges_       = exchanges;
        }
        std::string                currency;
        std::optional<std::string> reference_currency;
        if (const auto* linked = find_child(calculation, "fxLinkedNotionalSchedule"))
        {
            const auto& notional =
                reference(child(*linked, "constantNotionalScheduleReference"), "notionalSchedule");
            reference_currency = text(child(child(notional, "notionalStepSchedule"), "currency"));
            currency           = text(child(*linked, "varyingNotionalCurrency"));
            const auto& fixing = child(*linked, "varyingNotionalFixingDates");
            if (!resets || !rate_resets ||
                &reference(child(fixing, "dateRelativeTo"), "resetDates") != resets ||
                payments.payment_frequency_->to_string() != frequency(periods).to_string())
            {
                throw std::invalid_argument("Unsupported FX fixing reference/frequency");
            }
            const auto              parsed = offset(fixing);
            dt::fx_reset_convention fx;
            fx.fixing_relative_to_ = rate_resets->reset_relative_to_;
            std::vector<dt::ptr_const<dt::business_day_convention>> steps{
                rate_resets->reset_dates_roll_convention_};
            if (parsed.shift_)
            {
                steps.push_back(parsed.shift_);
            }
            fx.fixing_roll_convention_ = dt::business_day_convention_sequence::compose(
                dt::util::make_ptr_const<dt::business_day_convention_sequence>(std::move(steps)),
                parsed.adjustment_);
            terms.initial_notional_known_ = find_child(*linked, "initialValue") != nullptr;
            terms.fx_resets_              = fx;
            const auto& interim = child(*linked, "varyingNotionalInterimExchangePaymentDates");
            if (&reference(child(interim, "dateRelativeTo"), "paymentDates") != &pay)
            {
                throw std::invalid_argument("Interim exchanges reference another payment schedule");
            }
            const auto interim_offset = offset(interim);
            exchanges.intermediate_exchange_roll_convention_ =
                dt::business_day_convention_sequence::compose(
                    interim_offset.shift_, interim_offset.adjustment_);
            terms.principal_exchanges_ = exchanges;
        }
        else
        {
            currency = text(child(
                child(child(calculation, "notionalSchedule"), "notionalStepSchedule"), "currency"));
        }
        if (const auto* method = find_child(calculation, "compoundingMethod");
            method && text(*method) != "None")
        {
            terms.compounding_ = true;
            if (const auto* first = find_child(dates, "firstCompoundingPeriodEndDate"))
            {
                terms.first_compounding_period_end_date_ = dt::date::from_string(text(*first));
            }
        }
        return {attribute(dates, "id"),
            currency,
            reference_currency,
            dt::testing::make_schedule(terms)};
    }

    std::unique_ptr<const element>                               document_;
    std::unordered_map<std::string, const element*>              ids_;
    std::unordered_map<std::string, dt::ptr_const<dt::calendar>> calendars_;
};

void check_dates(const loaded_leg& leg,
    const std::vector<dt::date>&   boundaries,
    const std::vector<dt::date>&   rate_fixings = {},
    const std::vector<dt::date>&   fx_fixings   = {})
{
    SCOPED_TRACE(leg.id_);
    const auto& value = leg.schedule_;
    ASSERT_EQ(value.periods().size() + 1, boundaries.size());
    ASSERT_EQ(value.payments().size(), value.periods().size());
    ASSERT_TRUE(rate_fixings.empty() || rate_fixings.size() == value.periods().size());
    ASSERT_TRUE(fx_fixings.empty() || fx_fixings.size() == value.payments().size());
    for (std::size_t i = 0; i < value.periods().size(); ++i)
    {
        SCOPED_TRACE(i);
        EXPECT_EQ(value.periods()[i].adjusted_start_date_, boundaries[i]);
        EXPECT_EQ(value.periods()[i].adjusted_end_date_, boundaries[i + 1]);
        EXPECT_EQ(value.periods()[i].payment_index_, i);
        EXPECT_EQ(value.payments()[i].payment_date_, boundaries[i + 1]);
        const auto& resets = value.periods()[i].reset_periods_;
        ASSERT_EQ(resets.empty(), rate_fixings.empty());
        if (!resets.empty())
        {
            EXPECT_EQ(resets.front().fixing_date_, rate_fixings[i]);
        }
        EXPECT_EQ(value.payments()[i].fx_fixing_date_,
            fx_fixings.empty() ? std::nullopt : std::optional<dt::date>(fx_fixings[i]));
    }
}

void check_constant_principal(const loaded_leg& leg)
{
    const auto& value = leg.schedule_;
    ASSERT_EQ(value.principal_exchanges().size(), 2);
    EXPECT_EQ(value.principal_exchanges().front().type_, dt::principal_exchange_type_enum::INITIAL);
    EXPECT_EQ(value.principal_exchanges().front().payment_date_, value.adjusted_dates().front());
    EXPECT_EQ(value.principal_exchanges().back().type_, dt::principal_exchange_type_enum::FINAL);
    EXPECT_EQ(value.principal_exchanges().back().payment_date_, value.adjusted_dates().back());
    for (const auto& event : value.principal_exchanges())
    {
        EXPECT_FALSE(event.fx_fixing_date_);
    }
}

std::string replace_once(std::string input, const std::string& before, const std::string& after)
{
    const auto position = input.find(before);
    if (position == std::string::npos)
    {
        throw std::logic_error("Fixture mutation target not found");
    }
    input.replace(position, before.size(), after);
    return input;
}

TEST(FpmlSchedule, BuildsVanillaAndCrossCurrencySwapsFromXml)
{
    {
        SCOPED_TRACE("vanilla swap");
        const auto legs = fpml_fixture(read_fixture("ird-ex01-vanilla-swap.xml")).build();
        ASSERT_EQ(legs.size(), 2);
        EXPECT_EQ(legs[0].currency_, "EUR");
        EXPECT_EQ(legs[1].currency_, "EUR");
        check_dates(legs[0],
            {{1994, 12, 14},
                {1995, 6, 15},
                {1995, 12, 15},
                {1996, 6, 14},
                {1996, 12, 16},
                {1997, 6, 16},
                {1997, 12, 15},
                {1998, 6, 15},
                {1998, 12, 14},
                {1999, 6, 14},
                {1999, 12, 14}},
            {{1994, 12, 9},
                {1995, 6, 13},
                {1995, 12, 13},
                {1996, 6, 12},
                {1996, 12, 12},
                {1997, 6, 12},
                {1997, 12, 11},
                {1998, 6, 11},
                {1998, 12, 10},
                {1999, 6, 10}});
        check_dates(legs[1],
            {{1994, 12, 14},
                {1995, 12, 15},
                {1996, 12, 16},
                {1997, 12, 15},
                {1998, 12, 14},
                {1999, 12, 14}});
        EXPECT_DOUBLE_EQ(legs[0].schedule_.periods().front().year_fraction_, 183.0 / 360.0);
        EXPECT_DOUBLE_EQ(legs[1].schedule_.periods().front().year_fraction_, 361.0 / 360.0);
        for (const auto& leg : legs)
        {
            EXPECT_TRUE(leg.schedule_.principal_exchanges().empty());
        }
    }

    {
        SCOPED_TRACE("cross-currency swap");
        const auto legs = fpml_fixture(read_fixture("ird-ex06-xccy-swap.xml")).build();
        ASSERT_EQ(legs.size(), 2);
        EXPECT_EQ(legs[0].currency_, "USD");
        EXPECT_EQ(legs[1].currency_, "JPY");
        check_dates(legs[0],
            {{1994, 12, 14},
                {1995, 6, 14},
                {1995, 12, 14},
                {1996, 6, 14},
                {1996, 12, 16},
                {1997, 6, 16},
                {1997, 12, 15},
                {1998, 6, 15},
                {1998, 12, 14},
                {1999, 6, 14},
                {1999, 12, 14}},
            {{1994, 12, 9},
                {1995, 6, 12},
                {1995, 12, 12},
                {1996, 6, 12},
                {1996, 12, 12},
                {1997, 6, 12},
                {1997, 12, 11},
                {1998, 6, 11},
                {1998, 12, 10},
                {1999, 6, 10}});
        check_dates(legs[1],
            {{1994, 12, 14},
                {1995, 12, 14},
                {1996, 12, 16},
                {1997, 12, 15},
                {1998, 12, 14},
                {1999, 12, 14}});
        EXPECT_DOUBLE_EQ(legs[0].schedule_.periods().front().year_fraction_, 182.0 / 360.0);
        EXPECT_DOUBLE_EQ(legs[1].schedule_.periods().front().year_fraction_, 1.0);
        for (const auto& leg : legs)
        {
            check_constant_principal(leg);
        }
    }
}

TEST(FpmlSchedule, Official513RelativeDateCompoundingExample)
{
    const auto legs = fpml_fixture(read_fixture("ird-ex30-fpml-5-13.xml")).build();
    ASSERT_EQ(legs.size(), 2);
    const auto& fixed    = legs[0].schedule_;
    const auto& floating = legs[1].schedule_;
    EXPECT_EQ(fixed.unadjusted_dates(),
        (std::vector<dt::date>{
            {2005, 8, 2}, {2006, 2, 2}, {2006, 8, 2}, {2007, 2, 2}, {2007, 8, 2}}));
    ASSERT_EQ(floating.periods().size(), 8);
    ASSERT_EQ(floating.payments().size(), 4);
    ASSERT_EQ(floating.compounding_periods().size(), 8);
    std::size_t observations = 0;
    for (const auto& period : floating.periods())
    {
        EXPECT_EQ(period.reset_periods_.size(), 3);
        observations += period.reset_periods_.size();
    }
    EXPECT_EQ(observations, 24);
    EXPECT_EQ(floating.periods().front().reset_periods_[0].fixing_date_, dt::date(2005, 7, 29));
    EXPECT_EQ(floating.periods().front().reset_periods_[2].reset_date_, dt::date(2005, 10, 3));
    EXPECT_EQ(floating.periods().front().reset_periods_[2].fixing_date_, dt::date(2005, 9, 29));
    EXPECT_EQ(floating.payments().front().payment_date_, dt::date(2006, 2, 2));
    EXPECT_EQ(floating.payments().back().payment_date_, dt::date(2007, 8, 2));
}

const std::vector<dt::date>& mtm_boundaries()
{
    static const std::vector<dt::date> dates{{2006, 1, 11},
        {2006, 4, 12},
        {2006, 7, 11},
        {2006, 10, 11},
        {2007, 1, 11},
        {2007, 4, 11},
        {2007, 7, 11},
        {2007, 10, 11},
        {2008, 1, 11},
        {2008, 4, 11},
        {2008, 7, 11},
        {2008, 10, 13},
        {2009, 1, 12},
        {2009, 4, 13},
        {2009, 7, 13},
        {2009, 10, 12},
        {2010, 1, 11},
        {2010, 4, 12},
        {2010, 7, 12},
        {2010, 10, 11},
        {2011, 1, 11}};
    return dates;
}
const std::vector<dt::date>& mtm_rate_fixings()
{
    static const std::vector<dt::date> dates{{2006, 1, 9},
        {2006, 4, 10},
        {2006, 7, 7},
        {2006, 10, 9},
        {2007, 1, 9},
        {2007, 4, 9},
        {2007, 7, 9},
        {2007, 10, 9},
        {2008, 1, 9},
        {2008, 4, 9},
        {2008, 7, 9},
        {2008, 10, 9},
        {2009, 1, 8},
        {2009, 4, 9},
        {2009, 7, 9},
        {2009, 10, 8},
        {2010, 1, 7},
        {2010, 4, 8},
        {2010, 7, 8},
        {2010, 10, 7}};
    return dates;
}
const std::vector<dt::date>& mtm_fx_fixings()
{
    static const std::vector<dt::date> dates{{2006, 1, 6},
        {2006, 4, 7},
        {2006, 7, 7},
        {2006, 10, 9},
        {2007, 1, 9},
        {2007, 4, 9},
        {2007, 7, 9},
        {2007, 10, 9},
        {2008, 1, 9},
        {2008, 4, 9},
        {2008, 7, 9},
        {2008, 10, 9},
        {2009, 1, 8},
        {2009, 4, 9},
        {2009, 7, 9},
        {2009, 10, 8},
        {2010, 1, 7},
        {2010, 4, 8},
        {2010, 7, 8},
        {2010, 10, 7}};
    return dates;
}

TEST(FpmlSchedule, BuildsFxResetSchedulesWithAndWithoutKnownInitialNotional)
{
    {
        SCOPED_TRACE("FX-reset schedule without known initial notional");
        const auto legs = fpml_fixture(read_fixture("ird-ex25-fxnotional-swap.xml")).build();
        ASSERT_EQ(legs.size(), 2);
        EXPECT_EQ(legs[0].currency_, "JPY");
        EXPECT_EQ(legs[1].currency_, "USD");
        EXPECT_EQ(legs[1].reference_currency_, "JPY");
        check_dates(legs[0],
            {{2006, 1, 11},
                {2006, 7, 11},
                {2007, 1, 11},
                {2007, 7, 11},
                {2008, 1, 11},
                {2008, 7, 11},
                {2009, 1, 12},
                {2009, 7, 13},
                {2010, 1, 11},
                {2010, 7, 12},
                {2011, 1, 11}});
        check_constant_principal(legs[0]);
        check_dates(legs[1], mtm_boundaries(), mtm_rate_fixings(), mtm_fx_fixings());
        EXPECT_DOUBLE_EQ(legs[0].schedule_.periods().front().year_fraction_, 181.0 / 365.0);
        EXPECT_DOUBLE_EQ(legs[1].schedule_.periods().front().year_fraction_, 91.0 / 360.0);
        const auto& events = legs[1].schedule_.principal_exchanges();
        ASSERT_EQ(events.size(), 40);
        for (std::size_t i = 0; i < 20; ++i)
        {
            SCOPED_TRACE(i);
            const auto& start = events[2 * i];
            const auto& end   = events[2 * i + 1];
            EXPECT_EQ(start.type_,
                i == 0 ? dt::principal_exchange_type_enum::INITIAL
                       : dt::principal_exchange_type_enum::INTERMEDIATE_RESET);
            EXPECT_EQ(end.type_,
                i == 19 ? dt::principal_exchange_type_enum::FINAL
                        : dt::principal_exchange_type_enum::INTERMEDIATE_RETURN);
            EXPECT_EQ(start.payment_index_, i);
            EXPECT_EQ(end.payment_index_, i);
            EXPECT_EQ(start.payment_date_, mtm_boundaries()[i]);
            EXPECT_EQ(end.payment_date_, mtm_boundaries()[i + 1]);
            EXPECT_EQ(start.fx_fixing_date_, mtm_fx_fixings()[i]);
            EXPECT_EQ(end.fx_fixing_date_, mtm_fx_fixings()[i]);
        }
    }

    {
        SCOPED_TRACE("FX-reset schedule with known initial notional");
        const auto xml  = replace_once(read_fixture("ird-ex25-fxnotional-swap.xml"),
            "<varyingNotionalCurrency>",
            "<initialValue>8500000</initialValue><varyingNotionalCurrency>");
        const auto legs = fpml_fixture(xml).build();
        ASSERT_EQ(legs.size(), 2);
        const auto& leg = legs[1].schedule_;
        ASSERT_EQ(leg.payments().size(), 20);
        ASSERT_EQ(leg.principal_exchanges().size(), 40);
        EXPECT_FALSE(leg.payments()[0].fx_fixing_date_);
        EXPECT_EQ(leg.payments()[1].fx_fixing_date_, dt::date(2006, 4, 7));
        EXPECT_EQ(leg.periods()[0].reset_periods_.front().fixing_date_, dt::date(2006, 1, 9));
        EXPECT_FALSE(leg.principal_exchanges()[0].fx_fixing_date_);
        EXPECT_FALSE(leg.principal_exchanges()[1].fx_fixing_date_);
        EXPECT_EQ(leg.principal_exchanges()[2].fx_fixing_date_, dt::date(2006, 4, 7));
    }
}

TEST(FpmlSchedule, RejectsMalformedOrUnsupportedFpmlInput)
{
    {
        SCOPED_TRACE("malformed or unsupported XML");
        EXPECT_THROW((void)fpml_fixture("<dataDocument>"), serialization::serialization_error);
        const auto original        = read_fixture("ird-ex01-vanilla-swap.xml");
        const auto wrong_namespace = replace_once(
            original, "xmlns=\"http://www.fpml.org/FpML-5/confirmation\"", "xmlns=\"urn:unknown\"");
        EXPECT_THROW((void)fpml_fixture(wrong_namespace).build(), std::invalid_argument);
        const auto wrong_calendar = replace_once(original,
            "<businessCenter>FRPA</businessCenter>",
            "<businessCenter>UNKNOWN</businessCenter>");
        EXPECT_THROW((void)fpml_fixture(wrong_calendar).build(), std::invalid_argument);
    }

    {
        SCOPED_TRACE("broken or wrong-type references");
        const auto fx_original = read_fixture("ird-ex25-fxnotional-swap.xml");
        for (const auto* href : {"missingNotional", "floatingPaymentDates"})
        {
            const auto xml = replace_once(
                fx_original, "href=\"notionalScheduleJPY\"", "href=\"" + std::string(href) + "\"");
            EXPECT_THROW((void)fpml_fixture(xml).build(), std::invalid_argument);
        }
        const auto wrong_fixing = replace_once(fx_original,
            "<dateRelativeTo href=\"floatingResetDates\" />",
            "<dateRelativeTo href=\"fixedCalcPeriodDates\" />");
        EXPECT_THROW((void)fpml_fixture(wrong_fixing).build(), std::invalid_argument);
    }
}
}  // namespace
