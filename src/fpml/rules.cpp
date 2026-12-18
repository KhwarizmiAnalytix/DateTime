// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"
#include "detail.h"

#include "business_day_convention/business_day_convention.h"
#include "schedule/schedule.h"

#include <libxml/xmlschemastypes.h>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <set>
#include <vector>

namespace datetime::fpml::detail
{
namespace
{
#include "schema_model.inc"

bool derived(std::string type, std::string_view base)
{
    for (std::size_t i = 0; i < 256 && !type.empty(); ++i)
    {
        if (type == base)
        {
            return true;
        }
        const auto found = base_types().find(type);
        if (found == base_types().end())
        {
            break;
        }
        type = found->second;
    }
    return false;
}
std::string inherited(const std::map<std::string, std::string>& mapping,
    std::string                                                 type,
    std::string_view                                            suffix = {})
{
    for (std::size_t i = 0; i < 256 && !type.empty(); ++i)
    {
        const auto found = mapping.find(type + std::string(suffix));
        if (found != mapping.end())
        {
            return found->second;
        }
        const auto parent = base_types().find(type);
        if (parent == base_types().end())
        {
            break;
        }
        type = parent->second;
    }
    return {};
}
std::map<const xmlNode*, std::string> annotate(const state& state)
{
    std::map<const xmlNode*, std::string> result;
    for (const auto* node : state.nodes_)
    {
        if (!node->ns || !node->ns->href ||
            confirmation_namespace != reinterpret_cast<const char*>(node->ns->href))
        {
            continue;
        }
        const auto name = std::string(reinterpret_cast<const char*>(node->name));
        auto       type = inherited(child_types(), result[node->parent], "/" + name);
        if (type.empty())
        {
            const auto found = global_types().find(name);
            if (found != global_types().end())
            {
                type = found->second;
            }
        }
        auto* explicit_type = xmlGetNsProp(
            node, BAD_CAST "type", BAD_CAST "http://www.w3.org/2001/XMLSchema-instance");
        if (explicit_type)
        {
            const std::string supplied(reinterpret_cast<const char*>(explicit_type));
            xmlFree(explicit_type);
            const auto colon = supplied.find(':');
            const auto prefix =
                colon == std::string::npos ? std::string{} : supplied.substr(0, colon);
            const auto* ns = xmlSearchNs(node->doc,
                const_cast<xmlNode*>(node),
                prefix.empty() ? nullptr : BAD_CAST prefix.c_str());
            if (ns && ns->href && confirmation_namespace == reinterpret_cast<const char*>(ns->href))
            {
                type = supplied.substr(colon == std::string::npos ? 0 : colon + 1);
            }
        }
        result[node] = std::move(type);
    }
    return result;
}

bool xsd_less(const xmlNode* a, const xmlNode* b, bool equal = false, const char* kind = "date")
{
    if (!a || !b)
    {
        return true;  // Optional comparisons apply when both operands exist.
    }
    const auto left = content(a), right = content(b);
    auto*      type =
        xmlSchemaGetPredefinedType(BAD_CAST kind, BAD_CAST "http://www.w3.org/2001/XMLSchema");
    xmlSchemaVal *x = nullptr, *y = nullptr;
    const auto    sx    = xmlSchemaValidatePredefinedType(type, BAD_CAST left.c_str(), &x);
    const auto    sy    = xmlSchemaValidatePredefinedType(type, BAD_CAST right.c_str(), &y);
    const auto    order = sx == 0 && sy == 0 && x && y ? xmlSchemaCompareValues(x, y) : -2;
    xmlSchemaFreeValue(x);
    xmlSchemaFreeValue(y);
    return order == -1 || (equal && order == 0);
}
std::int64_t number(const xmlNode* node)
{
    auto text = content(node);
    if (!text.empty() && text.front() == '+')
    {
        text.erase(0, 1);
    }
    std::int64_t result     = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);
    DATETIME_CHECK_VALUE(error == std::errc{} && end == text.data() + text.size(),
        "Business-rule integer exceeds supported range");
    return result;
}
bool zero(const xmlNode* node)
{
    const auto text = content(node);
    return text.find_first_of("123456789") == std::string::npos;
}
struct interval
{
    std::int64_t count_ = 0;
    std::string  unit_;
};
interval frequency(const xmlNode* node)
{
    if (!node)
    {
        return {};
    }
    interval result{number(path(node, "periodMultiplier")), value(node, "period")};
    if (result.unit_ == "Y" || result.unit_ == "W")
    {
        const auto factor = result.unit_ == "Y" ? 12 : 7;
        DATETIME_CHECK_VALUE(
            result.count_ <= INT64_MAX / factor && result.count_ >= INT64_MIN / factor,
            "Business-rule frequency exceeds supported range");
        result.count_ *= factor;
        result.unit_ = result.unit_ == "Y" ? "M" : "D";
    }
    return result;
}
bool same_frequency(const xmlNode* a, const xmlNode* b)
{
    const auto x = frequency(a), y = frequency(b);
    return x.count_ == y.count_ && x.unit_ == y.unit_;
}
bool exact_multiple(const xmlNode* start, const xmlNode* end, const xmlNode* freq)
{
    if (!start || !end)
    {
        return true;
    }
    const auto a = content(start), b = content(end);
    DATETIME_CHECK_VALUE(a.size() == 10 && b.size() == 10,
        "Frequency alignment requires civil dates without timezones");
    const auto first = date::from_string(a), last = date::from_string(b);
    const auto f = frequency(freq);
    if (f.unit_ == "T")
    {
        return true;
    }
    if (f.count_ <= 0 || !(first < last))
    {
        return false;
    }
    if (f.unit_ == "M")
    {
        const auto months =
            std::int64_t(last.year() - first.year()) * 12 + last.month() - first.month();
        return months > 0 && months % f.count_ == 0 &&
               first.add_months(static_cast<int>(months)) == last;
    }
    return f.unit_ == "D" && (last - first).count() % f.count_ == 0;
}
bool month_multiple(const xmlNode* a, const xmlNode* b)
{
    const auto x = frequency(a), y = frequency(b);
    return x.unit_ != "M" || y.unit_ != "M" ||
           (y.count_ > 0 && x.count_ > 0 && x.count_ % y.count_ == 0);
}
bool different_parties(const xmlNode* node, bool buyer)
{
    const auto* left  = child(node, buyer ? "buyerPartyReference" : "payerPartyReference");
    const auto* right = child(node, buyer ? "sellerPartyReference" : "receiverPartyReference");
    if (!left || !right || attribute(left, "href") != attribute(right, "href"))
    {
        return true;
    }
    const auto* a = child(node, buyer ? "buyerAccountReference" : "payerAccountReference");
    const auto* b = child(node, buyer ? "sellerAccountReference" : "receiverAccountReference");
    return a && b && attribute(a, "href") != attribute(b, "href");
}
bool unique_children(const xmlNode* parent,
    std::string_view                name,
    const char*                     scheme = nullptr,
    std::string_view                nested = {})
{
    std::set<std::pair<std::string, std::string>> seen;
    for (const auto* node = parent->children; node; node = node->next)
    {
        if (!named(node, name))
        {
            continue;
        }
        const auto* item = nested.empty() ? node : path(node, nested);
        if (!item)
        {
            continue;
        }
        if (!seen.emplace(content(item), scheme ? attribute(item, scheme) : "").second)
        {
            return false;
        }
    }
    return true;
}
bool inside(const xmlNode* parent, const xmlNode* node)
{
    for (auto* p = node; p; p = p->parent)
    {
        if (p == parent)
        {
            return true;
        }
    }
    return false;
}
}  // namespace

void business_rules(const state& state, validation_report& report)
{
    const auto            types = annotate(state);
    std::set<std::string> evaluated;
    report.coding_schemes_complete_ = true;
    auto check = [&](const char* id, const xmlNode* node, bool condition, const char* message)
    {
        evaluated.insert(id);
        if (!condition)
        {
            report.diagnostics_.push_back(
                problem(validation_layer::BUSINESS_RULES, id, node, message));
        }
    };
    const std::map<std::string, std::string> reference_ids = {{"AssetReference", "ref-1"},
        {"FixedRateReference", "ref-2"},
        {"ProtectionTermsReference", "ref-3"},
        {"SettlementTermsReference", "ref-4"},
        {"InterestLegCalculationPeriodDatesReference", "ref-7"},
        {"CalculationPeriodDatesReference", "ref-8"},
        {"InterestRateStreamReference", "ref-9"},
        {"PaymentCalculationPeriod", "ref-10"},
        {"PaymentDatesReference", "ref-11"},
        {"ResetDatesReference", "ref-12"},
        {"CreditEventsReference", "ref-13"},
        {"AccountReference", "ref-25"},
        {"BusinessCentersReference", "ref-26"},
        {"BusinessDayAdjustmentsReference", "ref-27"},
        {"LegalEntityReference", "ref-28"},
        {"PartyReference", "ref-29"},
        {"ProductReference", "ref-32"},
        {"RateReference", "ref-33"},
        {"ScheduleReference", "ref-34"},
        {"SpreadScheduleReference", "ref-35"}};
    // Each node is tested against dozens of rule types. Resolve its base
    // chain once, borrowing names from the annotation map and static schema.
    std::vector<std::string_view> ancestry;
    for (const auto& [node, type] : types)
    {
        if (type.empty())
        {
            continue;
        }
        try
        {
            ancestry.clear();
            for (const auto* current = &type; !current->empty() && ancestry.size() < 256;)
            {
                ancestry.push_back(*current);
                const auto parent = base_types().find(*current);
                if (parent == base_types().end())
                {
                    break;
                }
                current = &parent->second;
            }
            const auto is_type = [&](std::string_view base)
            { return std::find(ancestry.begin(), ancestry.end(), base) != ancestry.end(); };
            const auto scheme = inherited(scheme_types(), type);
            if (!scheme.empty())
            {
                const auto separator        = scheme.find('|');
                const auto scheme_attribute = scheme.substr(0, separator);
                auto       uri              = attribute(node, scheme_attribute.c_str());
                if (uri.empty())
                {
                    uri = scheme.substr(separator + 1);
                }
                const auto          code = content(node);
                std::optional<bool> accepted;
                if (state.options_.coding_scheme_validator_)
                {
                    accepted = state.options_.coding_scheme_validator_(uri, code);
                }
                if (!accepted)
                {
                    report.coding_schemes_complete_ = false;
                    report.incomplete_checks_.push_back(problem(validation_layer::CODING_SCHEMES,
                        "coding-scheme-unavailable",
                        node,
                        "No authoritative code validation for " + uri));
                }
                else if (!*accepted)
                {
                    report.diagnostics_.push_back(problem(validation_layer::CODING_SCHEMES,
                        "invalid-code",
                        node,
                        std::string("Code is not valid in scheme ")
                            .append(uri)
                            .append(": ")
                            .append(code)));
                }
            }
            const auto expected = inherited(reference_types(), type);
            const auto href     = attribute(node, "href");
            if (!expected.empty() && !href.empty())
            {
                const auto target = state.ids_.find(href);
                const auto rule   = reference_ids.find(type);
                const auto id     = rule == reference_ids.end() ? "typed-reference" : rule->second;
                const auto target_type =
                    target == state.ids_.end() ? types.end() : types.find(target->second);
                evaluated.insert(id);
                if (target_type == types.end() || !derived(target_type->second, expected))
                {
                    report.diagnostics_.push_back(problem(validation_layer::REFERENCES,
                        id,
                        node,
                        "Reference target must have type " + expected));
                }
            }
            if (is_type("BusinessDayAdjustments") || is_type("BusinessDateRange"))
            {
                const auto convention = value(node, "businessDayConvention");
                const bool centers =
                    child(node, "businessCenters") || child(node, "businessCentersReference");
                check(is_type("BusinessDateRange") ? "shared-9" : "shared-1",
                    node,
                    centers == (convention != "NONE" && convention != "NotApplicable"),
                    "Business centers must exist exactly when a business-day convention applies");
            }
            if (is_type("RelativeDateOffset"))
            {
                check("shared-4",
                    node,
                    value(node, "dayType") != "Business" ||
                        value(node, "businessDayConvention") == "NONE",
                    "Business-day relative offsets require businessDayConvention NONE");
            }
            if (is_type("Offset"))
            {
                check("shared-15",
                    node,
                    bool(child(node, "dayType")) ==
                        (value(node, "period") == "D" &&
                            number(path(node, "periodMultiplier")) != 0),
                    "dayType must exist exactly for a nonzero D offset");
            }
            if (child(node, "payerPartyReference") && child(node, "receiverPartyReference"))
            {
                check("shared-5",
                    node,
                    different_parties(node, false),
                    "Payer and receiver must identify different parties or accounts");
            }
            if (child(node, "buyerPartyReference") && child(node, "sellerPartyReference"))
            {
                check("shared-29",
                    node,
                    different_parties(node, true),
                    "Buyer and seller must identify different parties or accounts");
            }
            if (is_type("AmericanExercise") || is_type("BermudaExercise"))
            {
                check(is_type("AmericanExercise") ? "shared-6" : "shared-7",
                    node,
                    xsd_less(path(node, "earliestExerciseTime/hourMinuteTime"),
                        path(node, "latestExerciseTime/hourMinuteTime"),
                        false,
                        "time"),
                    "Earliest exercise time must precede latest exercise time");
            }
            if (is_type("DateRange"))
            {
                check("shared-8",
                    node,
                    xsd_less(child(node, "unadjustedFirstDate"), child(node, "unadjustedLastDate")),
                    "First date must precede last date");
            }
            if (is_type("CalculationAgent"))
            {
                std::set<std::string> parties;
                bool                  unique = true;
                for (const auto* c = node->children; c; c = c->next)
                {
                    if (named(c, "calculationAgentPartyReference"))
                    {
                        unique &= parties.insert(attribute(c, "href")).second;
                    }
                }
                check("shared-10", node, unique, "Calculation agents must be unique");
            }
            if (named(node, "calculationAgentPartyReference"))
            {
                const auto found = state.ids_.find(href);
                check("shared-14",
                    node,
                    found != state.ids_.end() && named(found->second, "party"),
                    "Calculation agent must reference a party");
            }
            if (is_type("Trade"))
            {
                // Walk just this trade. The document can contain many sibling
                // trades and references must resolve inside their own trade.
                bool        has_range         = false;
                bool        references_inside = true;
                const auto* descendant        = node;
                while (descendant)
                {
                    has_range |= named(descendant, "businessDateRange");
                    if (named(descendant, "businessCentersReference"))
                    {
                        const auto target = state.ids_.find(attribute(descendant, "href"));
                        references_inside &= target != state.ids_.end() &&
                                             named(target->second, "businessCenters") &&
                                             inside(node, target->second);
                    }
                    if (descendant->children)
                    {
                        descendant = descendant->children;
                        continue;
                    }
                    while (descendant != node && !descendant->next)
                    {
                        descendant = descendant->parent;
                    }
                    descendant = descendant == node ? nullptr : descendant->next;
                }
                if (has_range)
                {
                    check("shared-11",
                        node,
                        references_inside,
                        "Business-center references in a date-range trade must target centers in "
                        "that trade");
                }
            }
            if (is_type("Document"))
            {
                std::set<std::pair<std::string, std::string>> parties, accounts;
                std::set<std::string>                         names;
                bool unique_parties = true, unique_accounts = true, unique_names = true;
                for (auto* owner = node->children; owner; owner = owner->next)
                {
                    if (!named(owner, "party") && !named(owner, "account"))
                    {
                        continue;
                    }
                    for (auto* item = owner->children; item; item = item->next)
                    {
                        if (named(item, "partyName"))
                        {
                            unique_names &= names.insert(content(item)).second;
                        }
                        if (named(item, "partyId"))
                        {
                            unique_parties &=
                                parties.emplace(content(item), attribute(item, "partyIdScheme"))
                                    .second;
                        }
                        if (named(item, "accountId"))
                        {
                            unique_accounts &=
                                accounts.emplace(content(item), attribute(item, "accountIdScheme"))
                                    .second;
                        }
                    }
                }
                check("shared-18",
                    node,
                    unique_parties && unique_names,
                    "Party identifiers and names must be unique");
                check("shared-19",
                    node,
                    unique_accounts,
                    "Account identifiers must be unique within their scheme");
            }
            if (is_type("CashSettlementReferenceBanks"))
            {
                check("shared-23",
                    node,
                    unique_children(
                        node, "referenceBank", "referenceBankIdScheme", "referenceBankId") &&
                        unique_children(node, "referenceBank", nullptr, "referenceBankName"),
                    "Reference-bank identifiers and names must be unique");
            }
            if (is_type("AdjustableDates"))
            {
                check("shared-20",
                    node,
                    unique_children(node, "unadjustedDate"),
                    "Unadjusted dates must be unique");
            }
            if (is_type("BusinessCenters"))
            {
                check("shared-21",
                    node,
                    unique_children(node, "businessCenter", "businessCenterScheme"),
                    "Business centers must be unique");
            }
            if (is_type("RoutingIds"))
            {
                check("shared-24",
                    node,
                    unique_children(node, "routingId", "routingIdCodeScheme"),
                    "Routing IDs must be unique");
            }
            if (is_type("Schedule") || is_type("NonNegativeSchedule"))
            {
                check("shared-25",
                    node,
                    unique_children(node, "step", nullptr, "stepDate"),
                    "Schedule step dates must be unique");
                check(is_type("NonNegativeSchedule") ? "ird-61" : "ird-25",
                    node,
                    child(node, "step") || !zero(child(node, "initialValue")),
                    "A schedule without steps cannot have zero initial value");
            }
            if (is_type("Bond"))
            {
                check("shared-26",
                    node,
                    !child(node, "parValue") || child(node, "currency"),
                    "Bond parValue requires currency");
            }
            if (is_type("InterestRateStream"))
            {
                const auto* calc     = path(node, "calculationPeriodAmount/calculation");
                const auto* floating = child(calc, "floatingRateCalculation");
                const auto* resets   = child(node, "resetDates");
                check("ird-1",
                    node,
                    bool(resets) == bool((floating && !child(floating, "calculationParameters")) ||
                                         child(calc, "inflationRateCalculation")),
                    "Reset dates must match the floating/inflation calculation requirements");
                check("ird-2",
                    node,
                    month_multiple(path(node, "paymentDates/paymentFrequency"),
                        path(node, "calculationPeriodDates/calculationPeriodFrequency")),
                    "Payment frequency must be an integral multiple of calculation frequency");
                const auto matches = value(node, "cashflows/cashflowsMatchParameters");
                if (resets && (matches.empty() || matches == "true" || matches == "1"))
                {
                    check("ird-5",
                        node,
                        month_multiple(
                            path(node, "calculationPeriodDates/calculationPeriodFrequency"),
                            child(resets, "resetFrequency")),
                        "Calculation frequency must be an integral multiple of reset frequency");
                }
                check("ird-6",
                    node,
                    xsd_less(path(node, "calculationPeriodDates/effectiveDate/unadjustedDate"),
                        path(node, "paymentDates/firstPaymentDate")),
                    "First payment must follow effective date");
                check("ird-7",
                    node,
                    bool(child(calc, "compoundingMethod")) !=
                        same_frequency(path(node, "paymentDates/paymentFrequency"),
                            path(node, "calculationPeriodDates/calculationPeriodFrequency")),
                    "compoundingMethod must exist exactly when calculation/payment frequencies "
                    "differ");
                check("ird-8",
                    node,
                    different_parties(node, false),
                    "Payer and receiver must differ");
                check("ird-9",
                    node,
                    !child(calc, "compoundingMethod") || resets,
                    "Compounding requires reset dates");
                if (resets)
                {
                    check("ird-59",
                        node,
                        attribute(path(resets, "calculationPeriodDatesReference"), "href") ==
                            attribute(child(node, "calculationPeriodDates"), "id"),
                        "Reset dates must reference calculation dates in the same stream");
                }
                if (matches.empty() || matches == "true" || matches == "1")
                {
                    std::vector<std::pair<const char*, const xmlNode*>> anchors = {
                        {"ird-3", path(node, "paymentDates/firstPaymentDate")},
                        {"ird-4", path(node, "paymentDates/lastRegularPaymentDate")}};
                    const std::vector<std::pair<const char*, const char*>> step_schedules = {
                        {"ird-50",
                            "calculationPeriodAmount/calculation/notionalSchedule/"
                            "notionalStepSchedule"},
                        {"ird-51", "calculationPeriodAmount/calculation/fixedRateSchedule"},
                        {"ird-52",
                            "calculationPeriodAmount/calculation/floatingRateCalculation/"
                            "capRateSchedule"},
                        {"ird-53",
                            "calculationPeriodAmount/calculation/floatingRateCalculation/"
                            "floorRateSchedule"},
                        {"ird-54", "calculationPeriodAmount/knownAmountSchedule"}};
                    for (const auto& [id, expression] : step_schedules)
                    {
                        const auto* terms = path(node, expression);
                        if (!terms)
                        {
                            continue;
                        }
                        for (const auto* step = terms->children; step; step = step->next)
                        {
                            if (named(step, "step"))
                            {
                                anchors.emplace_back(id, child(step, "stepDate"));
                            }
                        }
                    }
                    std::erase_if(anchors, [](const auto& a) { return a.second == nullptr; });
                    if (!anchors.empty())
                    {
                        const auto grid = implied_grid(state, node);
                        for (const auto& [id, anchor] : anchors)
                        {
                            const auto text = content(anchor);
                            DATETIME_CHECK_VALUE(text.size() == 10,
                                "Grid validation requires civil dates without timezones");
                            check(id,
                                anchor,
                                std::binary_search(
                                    grid.begin(), grid.end(), date::from_string(text)),
                                "Date must be an unadjusted calculation-period boundary");
                        }
                    }
                }
            }
            if (is_type("CalculationPeriodDates"))
            {
                const auto* effective   = path(node, "effectiveDate/unadjustedDate");
                const auto* termination = path(node, "terminationDate/unadjustedDate");
                const auto* first       = child(node, "firstRegularPeriodStartDate");
                const auto* last        = child(node, "lastRegularPeriodEndDate");
                const auto* start       = path(node, "firstPeriodStartDate/unadjustedDate");
                check("ird-14",
                    node,
                    xsd_less(effective, termination),
                    "Termination must follow effective date");
                check("ird-16",
                    node,
                    xsd_less(first, termination),
                    "Termination must follow first regular start");
                check("ird-17",
                    node,
                    xsd_less(last, termination),
                    "Termination must follow last regular end");
                check("ird-18",
                    node,
                    xsd_less(first, last),
                    "Last regular end must follow first regular start");
                check("ird-20",
                    node,
                    xsd_less(effective, last),
                    "Last regular end must follow effective date");
                check("ird-21",
                    node,
                    xsd_less(start, effective),
                    "First period start must precede effective date");
                check("ird-22",
                    node,
                    xsd_less(start, first),
                    "First period start must precede first regular start");
                const auto interval = value(node, "calculationPeriodFrequency/period");
                const auto roll     = value(node, "calculationPeriodFrequency/rollConvention");
                if ((interval == "M" || interval == "Y") && !roll.empty() &&
                    ((roll.front() >= '0' && roll.front() <= '9') || roll == "EOM"))
                {
                    auto aligned = [&](const xmlNode* item)
                    {
                        if (!item)
                        {
                            return true;
                        }
                        const auto text = content(item);
                        DATETIME_CHECK_VALUE(
                            text.size() == 10, "Roll validation requires civil date");
                        const auto d = date::from_string(text);
                        const auto expected =
                            roll == "EOM"
                                ? 31
                                : number(path(node, "calculationPeriodFrequency/rollConvention"));
                        return d.day() == std::min<std::int64_t>(expected, d.end_of_month().day());
                    };
                    check("ird-10",
                        node,
                        aligned(first ? first : effective),
                        "First regular start does not match roll convention");
                    check("ird-11",
                        node,
                        aligned(last ? last : termination),
                        "Last regular end does not match roll convention");
                }
            }
            if (is_type("StubCalculationPeriodAmount"))
            {
                const auto* ref   = path(node, "calculationPeriodDatesReference");
                const auto  found = state.ids_.find(attribute(ref, "href"));
                const auto* dates = found == state.ids_.end() ? nullptr : found->second;
                check("ird-23",
                    node,
                    !child(node, "initialStub") || child(dates, "firstRegularPeriodStartDate"),
                    "Initial stub requires a first regular start");
                check("ird-24",
                    node,
                    bool(child(node, "finalStub")) ==
                        bool(child(dates, "lastRegularPeriodEndDate")),
                    "Final stub and last regular end must occur together");
            }
            if (is_type("Calculation"))
            {
                check("ird-29",
                    node,
                    !child(node, "compoundingMethod") || !child(node, "fixedRateSchedule"),
                    "Fixed rate calculation cannot have compoundingMethod");
            }
            if (is_type("CalculationPeriod"))
            {
                check("ird-30",
                    node,
                    child(node, "unadjustedStartDate") || child(node, "adjustedStartDate"),
                    "Calculation start date is required");
                check("ird-31",
                    node,
                    child(node, "unadjustedEndDate") || child(node, "adjustedEndDate"),
                    "Calculation end date is required");
            }
            if (is_type("Fra"))
            {
                check("ird-33",
                    node,
                    xsd_less(child(node, "adjustedEffectiveDate"),
                        child(node, "adjustedTerminationDate")),
                    "FRA termination must follow effective date");
            }
            if (is_type("PaymentCalculationPeriod"))
            {
                check("ird-34",
                    node,
                    child(node, "unadjustedPaymentDate") || child(node, "adjustedPaymentDate"),
                    "Payment date is required");
            }
            if (is_type("PaymentDates"))
            {
                check("ird-35",
                    node,
                    xsd_less(
                        child(node, "firstPaymentDate"), child(node, "lastRegularPaymentDate")),
                    "First payment must precede last regular payment");
                if (child(node, "firstPaymentDate") && child(node, "lastRegularPaymentDate"))
                {
                    check("ird-36",
                        node,
                        exact_multiple(child(node, "firstPaymentDate"),
                            child(node, "lastRegularPaymentDate"),
                            child(node, "paymentFrequency")),
                        "Payment stub anchors must be separated by an integral number of payment "
                        "periods");
                }
            }
            if (is_type("ResetFrequency"))
            {
                check("ird-49",
                    node,
                    bool(child(node, "weeklyRollConvention")) == (value(node, "period") == "W"),
                    "Weekly reset roll must exist exactly for W frequency");
            }
            if (is_type("CalculationPeriodFrequency"))
            {
                const auto period = value(node, "period"), roll = value(node, "rollConvention");
                const std::set<std::string> weekly = {
                    "NONE", "SFE", "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
                if (period == "M" || period == "Y")
                {
                    check("ird-57",
                        node,
                        !weekly.contains(roll),
                        "Monthly/yearly frequencies cannot use NONE, SFE or weekday rolls");
                }
                if (period == "W")
                {
                    check("ird-58",
                        node,
                        weekly.contains(roll),
                        "Weekly frequency requires NONE, SFE or a weekday roll");
                }
                if (period == "T")
                {
                    check("ird-60", node, roll == "NONE", "Term frequency requires NONE roll");
                }
            }
            if (is_type("MandatoryEarlyTermination"))
            {
                check("ird-27",
                    node,
                    !path(node, "cashSettlement/cashSettlementPaymentDate"),
                    "Mandatory early termination cannot specify cash settlement payment date");
                const auto* ref =
                    path(node, "cashSettlement/cashSettlementValuationDate/dateRelativeTo");
                if (ref)
                {
                    check("ref-38",
                        node,
                        attribute(ref, "href") ==
                                attribute(
                                    path(node, "mandatoryEarlyTerminationDate/unadjustedDate"),
                                    "id") ||
                            attribute(ref, "href") ==
                                attribute(
                                    path(node, "mandatoryEarlyTerminationDate/adjustedDate"), "id"),
                        "Valuation date must reference the termination date");
                }
            }
            if (is_type("EarlyTerminationEvent"))
            {
                check("ird-39",
                    node,
                    xsd_less(child(node, "adjustedExerciseDate"),
                        child(node, "adjustedEarlyTerminationDate"),
                        true),
                    "Exercise must not follow termination");
                check("ird-40",
                    node,
                    xsd_less(child(node, "adjustedExerciseDate"),
                        child(node, "adjustedCashSettlementValuationDate"),
                        true),
                    "Exercise must not follow valuation");
                check("ird-41",
                    node,
                    xsd_less(child(node, "adjustedCashSettlementValuationDate"),
                        child(node, "adjustedCashSettlementPaymentDate"),
                        true),
                    "Valuation must not follow payment");
            }
            if (is_type("ExtensionEvent"))
            {
                check("ird-42",
                    node,
                    xsd_less(child(node, "adjustedExerciseDate"),
                        child(node, "adjustedExtendedTerminationDate")),
                    "Exercise must precede extended termination");
            }
            if (is_type("FxLinkedNotionalAmount"))
            {
                bool present = false;
                for (auto* c = node->children; c; c = c->next)
                {
                    present |= c->type == XML_ELEMENT_NODE;
                }
                check("ird-43", node, present, "FX-linked notional must contain an element");
            }
            if (is_type("MandatoryEarlyTerminationAdjustedDates"))
            {
                check("ird-44",
                    node,
                    xsd_less(child(node, "adjustedEarlyTerminationDate"),
                        child(node, "adjustedCashSettlementValuationDate"),
                        true) &&
                        xsd_less(child(node, "adjustedCashSettlementValuationDate"),
                            child(node, "adjustedCashSettlementPaymentDate"),
                            true),
                    "Termination, valuation and payment must be ordered");
            }
            if (is_type("OptionalEarlyTermination"))
            {
                const auto* ref =
                    path(node, "cashSettlement/cashSettlementValuationDate/dateRelativeTo");
                if (ref)
                {
                    check("ird-46",
                        node,
                        attribute(ref, "href") ==
                            attribute(path(node, "cashSettlement/cashSettlementPaymentDate"), "id"),
                        "Valuation must reference payment date");
                }
            }
            if (is_type("OptionalEarlyTermination") || is_type("Swaption"))
            {
                const auto* ref = path(
                    node, "cashSettlement/cashSettlementPaymentDate/relativeDate/dateRelativeTo");
                if (ref)
                {
                    const auto id = attribute(ref, "href");
                    check(is_type("Swaption") ? "ird-48" : "ird-47",
                        node,
                        id == attribute(child(node, "americanExercise"), "id") ||
                            id == attribute(child(node, "bermudaExercise"), "id") ||
                            id == attribute(child(node, "europeanExercise"), "id"),
                        "Settlement payment must reference the exercise");
                }
            }
        }
        catch (const std::exception& error)
        {
            report.coding_schemes_complete_ = false;
            report.diagnostics_.push_back(problem(validation_layer::BUSINESS_RULES,
                "rule-evaluation-incomplete",
                node,
                error.what()));
        }
    }
    report.evaluated_rule_ids_.assign(evaluated.begin(), evaluated.end());
    // Other product and business-process rules are not certified
    // by this implementation. Never equate absence of known failures with full validity.
    report.business_rules_complete_ = false;
    report.incomplete_checks_.push_back({validation_layer::BUSINESS_RULES,
        "business-rule-coverage",
        "",
        "Complete cross-product and business-process rule coverage is not implemented",
        0});
}
}  // namespace datetime::fpml::detail
