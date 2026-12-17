// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "fpml/conventions.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar_sequence.h"
#include "common/datetime_macros.h"
#include "detail.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iterator>
#include <stdexcept>

namespace datetime::fpml
{
namespace
{
template <typename E> struct code
{
    std::string_view fpml_;
    E                value_;
};

// FpML 5.13 BusinessDayConventionEnum, except NotApplicable.
constexpr code<business_day_convention_enum> business_day_codes[] = {
    {"NONE", business_day_convention_enum::UNADJUSTED},
    {"FOLLOWING", business_day_convention_enum::FOLLOWING},
    {"PRECEDING", business_day_convention_enum::PRECEDING},
    {"MODFOLLOWING", business_day_convention_enum::MODIFIED_FOLLOWING},
    {"MODPRECEDING", business_day_convention_enum::MODIFIED_PRECEDING},
    {"NEAREST", business_day_convention_enum::NEAREST_FOLLOWING},
    {"FRN", business_day_convention_enum::FRN},
};

// FpML day-count-fraction coding scheme. The first entry for a value is the
// one written; later entries for the same value are read-only aliases.
constexpr code<day_count_fraction_enum> day_count_codes[] = {
    {"1/1", day_count_fraction_enum::B_1_1},
    {"30/360", day_count_fraction_enum::B_30_360},
    {"30E/360", day_count_fraction_enum::B_30E_360},
    {"30E/360.ISDA", day_count_fraction_enum::B_30E_360_ISDA},
    {"ACT/360", day_count_fraction_enum::ACT_360},
    {"ACT/365.FIXED", day_count_fraction_enum::ACT_365},
    {"ACT/365L", day_count_fraction_enum::ACT_365L},
    {"ACT/ACT.AFB", day_count_fraction_enum::ACT_ACT_AFB},
    {"ACT/ACT.ICMA", day_count_fraction_enum::ACT_ACT_ICMA},
    {"ACT/ACT.ISMA", day_count_fraction_enum::ACT_ACT_ICMA},
    {"ACT/ACT.ISDA", day_count_fraction_enum::ACT_ACT},
    {"BUS/252", day_count_fraction_enum::BUS_252},
    // Legacy enum value that computes 30E/360 (Eurobond); written, never read.
    {"30E/360", day_count_fraction_enum::ISMA},
};

template <typename E, std::size_t N>
const code<E>* by_fpml(const code<E> (&table)[N], std::string_view fpml)
{
    const auto* found = std::find_if(
        std::begin(table), std::end(table), [fpml](const auto& e) { return e.fpml_ == fpml; });
    return found == std::end(table) ? nullptr : found;
}

template <typename E, std::size_t N> const code<E>* by_value(const code<E> (&table)[N], E value)
{
    const auto* found = std::find_if(
        std::begin(table), std::end(table), [value](const auto& e) { return e.value_ == value; });
    return found == std::end(table) ? nullptr : found;
}

// FpML confirmation namespace, or none for a section copied out of a document.
bool fpml_element(const xmlNode* node)
{
    return node && node->type == XML_ELEMENT_NODE &&
           (!node->ns || (node->ns->href && detail::confirmation_namespace ==
                                                reinterpret_cast<const char*>(node->ns->href)));
}
std::string_view local_name(const xmlNode* node)
{
    return reinterpret_cast<const char*>(node->name);
}

// Default document work limit, applied to standalone sections too.
constexpr int max_business_days = 100000;

// Child elements of a section. Every field of these FpML types occurs at most once.
std::vector<const xmlNode*> fields(const xmlNode* root)
{
    DATETIME_CHECK_VALUE(fpml_element(root), "FpML section must be in the FpML namespace");
    std::vector<const xmlNode*> result;
    for (const auto* field = root->children; field; field = field->next)
    {
        if (field->type != XML_ELEMENT_NODE)
        {
            continue;
        }
        DATETIME_CHECK_VALUE(fpml_element(field), "FpML section must be in the FpML namespace");
        const auto name = local_name(field);
        DATETIME_CHECK_VALUE(std::none_of(result.begin(),
                                 result.end(),
                                 [name](const xmlNode* seen) { return local_name(seen) == name; }),
            "Repeated FpML element '{}'",
            name);
        result.push_back(field);
    }
    return result;
}

[[noreturn]] void unexpected(const xmlNode* field)
{
    DATETIME_CHECK_VALUE(false, "Unexpected FpML element '{}'", local_name(field));
    DATETIME_THROW_LOGIC("unreachable");
}

// Reads businessDayConvention, businessCenters or businessCentersReference into
// @p result; false for any other field.
bool adjustment_field(const xmlNode* field, business_day_adjustments& result)
{
    const auto name = local_name(field);
    if (name == "businessDayConvention")
    {
        result.business_day_convention_ = detail::content(field);
        DATETIME_CHECK_VALUE(
            !result.business_day_convention_.empty(), "Missing FpML business day convention");
        return true;
    }
    if (name == "businessCentersReference")
    {
        result.business_centers_reference_ = detail::attribute(field, "href");
        DATETIME_CHECK_VALUE(!result.business_centers_reference_.empty(),
            "FpML businessCentersReference requires an href");
    }
    else if (name == "businessCenters")
    {
        for (const auto* center = field->children; center; center = center->next)
        {
            if (center->type != XML_ELEMENT_NODE)
            {
                continue;
            }
            DATETIME_CHECK_VALUE(fpml_element(center) && local_name(center) == "businessCenter",
                "Unexpected FpML element '{}' in businessCenters",
                local_name(center));
            auto code = detail::content(center);
            DATETIME_CHECK_VALUE(!code.empty(), "Empty FpML business center");
            result.business_centers_.push_back(std::move(code));
        }
        DATETIME_CHECK_VALUE(!result.business_centers_.empty(), "Empty FpML business centers");
    }
    else
    {
        return false;
    }
    DATETIME_CHECK_VALUE(
        result.business_centers_.empty() || result.business_centers_reference_.empty(),
        "FpML businessCenters and businessCentersReference are exclusive");
    return true;
}

business_day_adjustments adjustments_from(const xmlNode* root)
{
    business_day_adjustments result;
    for (const auto* field : fields(root))
    {
        if (!adjustment_field(field, result))
        {
            unexpected(field);
        }
    }
    DATETIME_CHECK_VALUE(
        !result.business_day_convention_.empty(), "Missing FpML business day convention");
    return result;
}

// A standalone section is a few hundred bytes; the limit only bounds hostile input.
std::unique_ptr<xmlDoc, detail::doc_deleter> parse_section(std::string_view xml)
{
    return detail::parse_xml(xml, std::size_t{64} * 1024);
}

// FpML Offset applied as a shift: business days on a calendar, otherwise
// calendar days, weeks, months or years.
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
            DATETIME_CHECK_VALUE(holidays_, "Business offset needs calendars");
            return holidays_->add_business_days(input, amount_.n());
        }
        const auto n = std::int64_t(amount_.n());
        if (amount_.is_month_based_interval())
        {
            const auto months = n * (amount_.unit() == tenor_unit_enum::YEAR ? 12 : 1);
            const auto target = std::int64_t(input.year()) * 12 + input.month() - 1 + months;
            DATETIME_CHECK_VALUE(target >= -32767LL * 12 && target <= 32767LL * 12 + 11,
                "Date offset exceeds supported range");
            return input.add_months(static_cast<int>(months));
        }
        const auto days = n * (amount_.unit() == tenor_unit_enum::WEEK ? 7 : 1);
        DATETIME_CHECK_VALUE(days >= (date(-32767, 1, 1) - input).count() &&
                                 days <= (date(32767, 12, 31) - input).count(),
            "Date offset exceeds supported range");
        return input + date::days{days};
    }

private:
    tenor amount_;
};
}  // namespace

business_day_convention_enum business_day_convention_from_fpml(std::string_view code)
{
    DATETIME_CHECK_VALUE(code != "NotApplicable",
        "FpML business day convention NotApplicable defers to adjustments defined elsewhere");
    const auto* found = by_fpml(business_day_codes, code);
    DATETIME_CHECK_VALUE(found != nullptr, "Unknown FpML business day convention '{}'", code);
    return found->value_;
}

// cppcheck-suppress unusedFunction ; exported API used by tests outside the analysis scope
std::string_view to_fpml(business_day_convention_enum convention)
{
    const auto* found = by_value(business_day_codes, convention);
    DATETIME_CHECK_VALUE(found != nullptr,
        "Business day convention {} has no FpML BusinessDayConventionEnum code",
        static_cast<int>(convention));
    return found->fpml_;
}

day_count_fraction_enum day_count_fraction_from_fpml(std::string_view code)
{
    const auto* found = by_fpml(day_count_codes, code);
    DATETIME_CHECK_VALUE(found != nullptr, "Unknown FpML day count fraction '{}'", code);
    return found->value_;
}

std::string_view to_fpml(day_count_fraction_enum fraction)
{
    const auto* found = by_value(day_count_codes, fraction);
    DATETIME_CHECK_VALUE(found != nullptr,
        "Day count fraction {} has no FpML day-count-fraction code",
        static_cast<int>(fraction));
    return found->fpml_;
}

// cppcheck-suppress unusedFunction ; exported API used by tests outside the analysis scope
business_day_adjustments read_business_day_adjustments(std::string_view xml)
{
    const auto doc = parse_section(xml);
    return adjustments_from(xmlDocGetRootElement(doc.get()));
}

// cppcheck-suppress unusedFunction ; exported API used by tests outside the analysis scope
date_offset read_date_offset(std::string_view xml)
{
    const auto  doc = parse_section(xml);
    date_offset result;
    bool        multiplier = false;
    for (const auto* field : fields(xmlDocGetRootElement(doc.get())))
    {
        const auto name = local_name(field);
        if (name == "periodMultiplier")
        {
            result.period_multiplier_ = detail::integer(field);
            multiplier                = true;
        }
        else if (name == "period")
        {
            result.period_ = detail::content(field);
        }
        else if (name == "dayType")
        {
            result.day_type_ = detail::content(field);
        }
        else if (name == "dateRelativeTo")
        {
            result.date_relative_to_ = detail::attribute(field, "href");
            DATETIME_CHECK_VALUE(
                !result.date_relative_to_.empty(), "FpML dateRelativeTo requires an href");
        }
        else if (name == "relativeDateAdjustments")
        {
            result.relative_date_adjustments_ = adjustments_from(field);
        }
        // A cached result, and the FxFixingDate anchors: they say which date the
        // offset starts from, not how it moves.
        else if (name == "adjustedDate" || name == "dateRelativeToPaymentDates" ||
                 name == "dateRelativeToCalculationPeriodDates")
        {
        }
        else if (!adjustment_field(field, result.adjustments_))
        {
            unexpected(field);
        }
    }
    DATETIME_CHECK_VALUE(
        multiplier && !result.period_.empty(), "FpML offset requires periodMultiplier and period");
    const auto amount = detail::offset_tenor(result);
    DATETIME_CHECK_VALUE(amount.unit() != tenor_unit_enum::BUSINESS_DAY ||
                             (amount.n() <= max_business_days && amount.n() >= -max_business_days),
        "Business-day offset exceeds configured work limit");
    return result;
}

// cppcheck-suppress unusedFunction ; exported API used by tests outside the analysis scope
adjustable_date read_adjustable_date(std::string_view xml)
{
    const auto      doc = parse_section(xml);
    adjustable_date result;
    bool            unadjusted = false;
    bool            rule       = false;
    for (const auto* field : fields(xmlDocGetRootElement(doc.get())))
    {
        const auto name = local_name(field);
        if (name == "unadjustedDate")
        {
            result.unadjusted_date_ = detail::date_value(field);
            unadjusted              = true;
        }
        else if (name == "dateAdjustments")
        {
            result.date_adjustments_ = adjustments_from(field);
            rule                     = true;
        }
        else if (name == "dateAdjustmentsReference")
        {
            result.date_adjustments_reference_ = detail::attribute(field, "href");
            DATETIME_CHECK_VALUE(!result.date_adjustments_reference_.empty(),
                "FpML dateAdjustmentsReference requires an href");
        }
        else if (name != "adjustedDate")  // a cached result
        {
            unexpected(field);
        }
    }
    DATETIME_CHECK_VALUE(unadjusted, "FpML adjustable date requires unadjustedDate");
    DATETIME_CHECK_VALUE(rule != !result.date_adjustments_reference_.empty(),
        "FpML adjustable date requires exactly one of dateAdjustments and "
        "dateAdjustmentsReference");
    return result;
}

ptr_const<business_day_convention> to_business_day_convention(
    const business_day_adjustments&                   adjustments,
    const std::map<std::string, ptr_const<calendar>>& calendars)
{
    DATETIME_CHECK_VALUE(
        !adjustments.business_day_convention_.empty(), "Missing FpML business day convention");
    const auto convention = business_day_convention_from_fpml(adjustments.business_day_convention_);
    DATETIME_CHECK_VALUE(
        adjustments.business_centers_reference_.empty() || adjustments.business_centers_.empty(),
        "FpML businessCenters and businessCentersReference are exclusive");
    DATETIME_CHECK_VALUE(adjustments.business_centers_reference_.empty(),
        "Resolve FpML businessCentersReference '{}' into business_centers_ before conversion",
        adjustments.business_centers_reference_);
    auto days = adjustments.business_centers_.empty()
                    ? nullptr
                    : detail::business_centers_calendar(adjustments.business_centers_, calendars);
    DATETIME_CHECK_VALUE(days || convention == business_day_convention_enum::UNADJUSTED,
        "Adjusted dates require explicit calendars");
    return util::make_ptr_const<business_day_convention_from_convention>(
        convention, std::move(days));
}

ptr_const<business_day_convention> to_business_day_convention(
    const date_offset& offset, const std::map<std::string, ptr_const<calendar>>& calendars)
{
    const auto  amount   = detail::offset_tenor(offset);
    const auto& rule     = offset.adjustments_;
    const bool  business = amount.unit() == tenor_unit_enum::BUSINESS_DAY;
    DATETIME_CHECK_VALUE(rule.business_centers_reference_.empty(),
        "Resolve FpML businessCentersReference '{}' into business_centers_ before conversion",
        rule.business_centers_reference_);
    DATETIME_CHECK_VALUE(!business || rule.business_day_convention_.empty() ||
                             rule.business_day_convention_ == "NONE",
        "Business-day relative offsets require businessDayConvention NONE");
    DATETIME_CHECK_VALUE(!business || !rule.business_centers_.empty(),
        "Business-day offsets require business centers");
    std::vector<ptr_const<business_day_convention>> steps;
    steps.push_back(util::make_ptr_const<offset_rule>(amount,
        business ? detail::business_centers_calendar(rule.business_centers_, calendars) : nullptr));
    if (!rule.business_day_convention_.empty())
    {
        steps.push_back(to_business_day_convention(rule, calendars));
    }
    if (offset.relative_date_adjustments_)
    {
        steps.push_back(to_business_day_convention(*offset.relative_date_adjustments_, calendars));
    }
    return util::make_ptr_const<business_day_convention_sequence>(std::move(steps));
}

ptr_const<business_day_convention> to_business_day_convention(
    const adjustable_date& value, const std::map<std::string, ptr_const<calendar>>& calendars)
{
    DATETIME_CHECK_VALUE(value.date_adjustments_reference_.empty(),
        "Resolve FpML dateAdjustmentsReference '{}' into date_adjustments_ before conversion",
        value.date_adjustments_reference_);
    return to_business_day_convention(value.date_adjustments_, calendars);
}

// cppcheck-suppress unusedFunction ; exported API used by tests outside the analysis scope
date to_adjusted_date(
    const adjustable_date& value, const std::map<std::string, ptr_const<calendar>>& calendars)
{
    return to_business_day_convention(value, calendars)->adjust(value.unadjusted_date_);
}
}  // namespace datetime::fpml

namespace datetime::fpml::detail
{
ptr_const<calendar> business_centers_calendar(const std::vector<std::string>& codes,
    const std::map<std::string, ptr_const<calendar>>&                         calendars)
{
    DATETIME_CHECK_VALUE(!codes.empty(), "Empty FpML business centers");
    std::vector<ptr_const<calendar>> days;
    days.reserve(codes.size());
    for (const auto& code : codes)
    {
        const auto found = calendars.find(code);
        DATETIME_CHECK_VALUE(found != calendars.end() && found->second,
            "No holiday calendar supplied for FpML business center {}",
            code);
        days.push_back(found->second);
    }
    return days.size() == 1 ? days.front()
                            : util::make_ptr_const<calendar_sequence>(std::move(days));
}

tenor offset_tenor(const date_offset& offset)
{
    const auto& unit  = offset.period_;
    const auto  count = offset.period_multiplier_;
    DATETIME_CHECK_VALUE(unit == "D" || unit == "W" || unit == "M" || unit == "Y",
        "Unsupported FpML offset unit '{}'",
        unit);
    const bool nonzero_days = unit == "D" && count != 0;
    DATETIME_CHECK_VALUE(offset.day_type_.empty() != nonzero_days,
        "dayType must exist exactly for a nonzero D offset");
    DATETIME_CHECK_VALUE(offset.day_type_.empty() || offset.day_type_ == "Business" ||
                             offset.day_type_ == "Calendar",
        "Unknown FpML dayType '{}'",
        offset.day_type_);
    if (unit == "D")
    {
        return tenor(count,
            offset.day_type_ == "Business" ? tenor_unit_enum::BUSINESS_DAY : tenor_unit_enum::DAY);
    }
    return tenor(std::to_string(count) + unit);
}

int integer(const xmlNode* node)
{
    auto input = content(node);
    if (!input.empty() && input.front() == '+')
    {
        input.erase(0, 1);
    }
    int result              = 0;
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), result);
    DATETIME_CHECK_VALUE(error == std::errc{} && end == input.data() + input.size(),
        "FpML integer exceeds supported range");
    return result;
}

date date_value(const xmlNode* node)
{
    const auto input = content(node);
    // DateTime represents civil dates, not XML Schema dates with timezones or BCE years.
    DATETIME_CHECK_VALUE(input.size() == 10 && input[4] == '-' && input[7] == '-',
        "Schedule requires an ISO civil date without a timezone");
    const auto result = date::from_string(input);
    DATETIME_CHECK_VALUE(result.ymd().ok(), "Invalid FpML civil date");
    return result;
}
}  // namespace datetime::fpml::detail
