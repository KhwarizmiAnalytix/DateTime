// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention.h"
#include "common/datetime_macros.h"
#include "src/date_range.h"

#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "date.h"
#include "src/calendar/calendar_expression.h"
#include "tenor/market_tenor.h"
#include "tenor/tenor.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention::~business_day_convention() = default;

//-----------------------------------------------------------------------------
bool business_day_convention::is_unadjusted() const noexcept
{
    return false;
}

//-----------------------------------------------------------------------------
date business_day_convention::roll(const date& d, const market_tenor& t) const
{
    switch (t.kind())
    {
    case market_tenor_kind_enum::DURATION:
        return roll(d, t.get<tenor>());
    case market_tenor_kind_enum::IMM:
    {
        DATETIME_CHECK_VALUE(!d.invalid(), "Invalid IMM reference");
        // An explicit IMM convention picks the IMM day of the target month itself.
        if (const auto* rule = dynamic_cast<const business_day_convention_from_convention*>(this))
        {
            switch (rule->convention())
            {
            case business_day_convention_enum::IMM:
            case business_day_convention_enum::IMMCDS:
            case business_day_convention_enum::IMMAUD:
            case business_day_convention_enum::IMMCAD:
            case business_day_convention_enum::IMMNZD:
                return roll(d, t.get<imm_tenor>().months());
            default:
                break;
            }
        }
        DATETIME_THROW_VALUE(
            "Cannot roll by '{}': an IMM offset requires an IMM convention", t.to_string());
    }
    default:
        DATETIME_THROW_VALUE(
            "Cannot roll by market tenor '{}': only durations and IMM offsets roll", t.to_string());
    }
}

//-----------------------------------------------------------------------------
date business_day_convention::roll(const date& d, const tenor& t) const
{
    // "", "INVALID" and other unparsed tenors carry n() == 0: reject them before the zero test so
    // only an explicit zero tenor such as "0D" means "adjust the base date".
    DATETIME_CHECK_VALUE(t.unit() != tenor_unit_enum::INVALID, "Cannot roll by an invalid tenor");

    // Each branch checks the range of its start or result.
    if (d.invalid())
    {
        return d;
    }

    // Handle zero tenor - just apply adjustment to the base date
    if (t.n() == 0)
    {
        return detail::debug_checked_date(adjust(d));
    }

    // Handle calendar day tenors - simple date arithmetic without business day adjustment
    if (t.unit() == tenor_unit_enum::DAY)
    {
        return d + t;
    }

    // Handle business day tenors - requires calendar for business day calculations
    if (t.unit() == tenor_unit_enum::BUSINESS_DAY)
    {
        DATETIME_CHECK_VALUE(holidays_ != nullptr,
            "Calendar is required for business day tenor calculations but was not provided");

        return detail::debug_checked_date(holidays_->add_business_days(d, t.n()));
    }

    // Handle period tenors (weeks, months, years) - add the period then apply adjustment
    return detail::debug_checked_date(adjust(d + t));
}

namespace
{

std::string to_upper(std::string_view sv)
{
    std::string s(sv);
    std::transform(s.begin(),
        s.end(),
        s.begin(),
        // ASCII only: std::toupper depends on the process locale.
        [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    return s;
}

std::string_view trim(std::string_view sv)
{
    const auto first = sv.find_first_not_of(" \t");
    if (first == std::string_view::npos)
    {
        return {};
    }
    const auto last = sv.find_last_not_of(" \t");
    return sv.substr(first, last - first + 1);
}

std::optional<int> try_parse_int(std::string_view sv)
{
    sv = trim(sv);
    int value{};
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
    if (ec != std::errc{} || ptr != sv.data() + sv.size())
    {
        return std::nullopt;
    }
    return value;
}

std::chrono::weekday parse_weekday(std::string_view sv)
{
    // Indexed by std::chrono::weekday encoding (0 = Sunday).
    // Each full name also matches its three-letter abbreviation.
    static constexpr std::string_view weekday_names[] = {
        "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};

    const std::string up = to_upper(trim(sv));
    for (unsigned i = 0; i < std::size(weekday_names); ++i)
    {
        const std::string_view name = weekday_names[i];
        if (up == name || up == name.substr(0, 3))
        {
            return std::chrono::weekday{i};
        }
    }
    DATETIME_THROW_VALUE("business_day_convention::from_string: unknown weekday '{}'", sv);
}

// Splits "TYPE(arg1,arg2,...)" into {type_="TYPE", args_=["arg1","arg2",...]}.
// Returns false if the string has no parentheses (bare name).
struct Parsed
{
    std::string              type_;
    std::vector<std::string> args_;
};

Parsed parse_call(std::string_view sv)
{
    sv                = trim(sv);
    const auto lparen = sv.find('(');
    if (lparen == std::string_view::npos)
    {
        return {to_upper(sv), {}};
    }

    // The call must end at its closing parenthesis: "(15)junk" is not "(15)".
    const auto rparen = sv.rfind(')');
    DATETIME_CHECK_VALUE(
        rparen != std::string_view::npos && rparen >= lparen && rparen + 1 == sv.size(),
        "business_day_convention::from_string: unmatched '(' or text after ')' in '{}'",
        sv);

    Parsed result;
    result.type_           = to_upper(trim(sv.substr(0, lparen)));
    std::string_view inner = sv.substr(lparen + 1, rparen - lparen - 1);

    // Split on commas. Every argument must be present: "()", "(15,)" and "(,15)" are errors.
    for (;;)
    {
        const auto comma = inner.find(',');
        const auto arg   = trim(inner.substr(0, comma));
        DATETIME_CHECK_VALUE(
            !arg.empty(), "business_day_convention::from_string: empty argument in '{}'", sv);
        result.args_.push_back(std::string(arg));
        if (comma == std::string_view::npos)
        {
            break;
        }
        inner = inner.substr(comma + 1);
    }

    return result;
}

// Splits on '&' at parenthesis depth 0.
std::vector<std::string_view> split_union(std::string_view sv)
{
    std::vector<std::string_view> parts;
    int                           depth = 0;
    std::size_t                   start = 0;
    for (std::size_t i = 0; i < sv.size(); ++i)
    {
        if (sv[i] == '(')
        {
            ++depth;
        }
        else if (sv[i] == ')')
        {
            --depth;
        }
        else if (sv[i] == '&' && depth == 0)
        {
            parts.push_back(trim(sv.substr(start, i - start)));
            start = i + 1;
        }
    }
    parts.push_back(trim(sv.substr(start)));
    return parts;
}

// Splits "CONVENTION,CALENDARS" at the first comma outside parentheses.
// CALENDARS is a calendar_registry expression ("GBLO", "GBLO+USNY",
// "GBLO~USNY"); `calendars_` is empty when there is no such comma.
struct ConventionAndCalendars
{
    std::string_view convention_;
    std::string      calendars_;
};

ptr_const<calendar> make_calendar(const std::string& calendars)
{
    return calendar_registry::from_string(calendars);
}

ConventionAndCalendars split_calendars(std::string_view sv)
{
    int depth = 0;
    for (std::size_t i = 0; i < sv.size(); ++i)
    {
        if (sv[i] == '(')
        {
            ++depth;
        }
        else if (sv[i] == ')')
        {
            --depth;
        }
        else if (sv[i] == ',' && depth == 0)
        {
            const std::string_view rest = trim(sv.substr(i + 1));
            DATETIME_CHECK_VALUE(rest.find(',') == std::string_view::npos,
                "business_day_convention::from_string: combine calendars with '+' or '~', "
                "not ',', in '{}'",
                sv);
            // Reject bad names here, as std::invalid_argument, before the registry builds them.
            for (const auto& names : detail::parse_calendar_expression(rest))
            {
                for (const auto name : names)
                {
                    DATETIME_CHECK_VALUE(!name.empty(),
                        "business_day_convention::from_string: empty calendar name in '{}'",
                        sv);
                    DATETIME_CHECK_VALUE(calendar_registry::is_registered(std::string(name)),
                        "business_day_convention::from_string: unregistered calendar '{}'",
                        name);
                }
            }
            return {trim(sv.substr(0, i)), std::string(rest)};
        }
    }
    return {sv, {}};
}

using mode_enum = business_day_convention_roll_weekday::mode_enum;

// Parses "LAST_FRIDAY", "NEXT_MONDAY", "PREVIOUS_FRI", "WEDNESDAY" → {mode, weekday}.
// No prefix → mode_enum::SAME.
struct PrefixedWeekday
{
    mode_enum                 m_;
    std::chrono::weekday wd_;
};

PrefixedWeekday parse_prefixed_weekday(std::string_view sv)
{
    const std::string up = to_upper(trim(sv));
    DATETIME_CHECK_VALUE(!up.empty(), "business_day_convention::from_string: empty weekday string");

    static constexpr std::pair<std::string_view, mode_enum> prefixes[] = {
        {"LAST_", mode_enum::LAST}, {"NEXT_", mode_enum::NEXT}, {"PREVIOUS_", mode_enum::PREVIOUS}};

    const std::string_view view = up;
    for (const auto& [prefix, m] : prefixes)
    {
        if (view.substr(0, prefix.size()) == prefix)
        {
            return {m, parse_weekday(view.substr(prefix.size()))};
        }
    }
    return {mode_enum::SAME, parse_weekday(up)};
}

// Parses "MONDAY>=15" (on/after), "MONDAY>15" (strictly after),
// "FRIDAY<=15" (on/before) or "FRIDAY<15" (strictly before).
struct RelationalWeekday
{
    mode_enum                 m_;
    std::chrono::weekday wd_;
    int                  anchor_;
};

std::optional<RelationalWeekday> try_parse_relational_weekday(std::string_view sv)
{
    const auto pos = sv.find_first_of("<>");
    if (pos == std::string_view::npos)
    {
        return std::nullopt;
    }

    const bool is_after  = (sv[pos] == '>');
    const bool inclusive = (pos + 1 < sv.size() && sv[pos + 1] == '=');
    const auto anchor    = try_parse_int(sv.substr(pos + (inclusive ? 2 : 1)));
    if (!anchor)
    {
        return std::nullopt;
    }

    mode_enum m;
    if (is_after)
    {
        m = inclusive ? mode_enum::AFTER : mode_enum::STRICTLY_AFTER;
    }
    else
    {
        m = inclusive ? mode_enum::BEFORE : mode_enum::STRICTLY_BEFORE;
    }
    return RelationalWeekday{m, parse_weekday(sv.substr(0, pos)), *anchor};
}

}  // namespace

//-----------------------------------------------------------------------------
ptr_const<business_day_convention> business_day_convention::from_string(std::string_view str)
{
    // Every result keeps the text it was built from, so that it can be written out and
    // read back (to_string()).
    const auto keep = [str](ptr_const<business_day_convention> result)
    {
        result->source_text_ = std::string(str);
        return result;
    };

    // "A & B & C" → business_day_convention_sequence, applied left to right.
    const auto parts = split_union(trim(str));
    // An empty part ("", "A &", "& A", "A && B") would otherwise be reported
    // by the parser of whatever convention it was taken for.
    DATETIME_CHECK_VALUE(
        std::none_of(
            parts.begin(), parts.end(), [](std::string_view part) { return part.empty(); }),
        "business_day_convention::from_string: empty convention in '{}'",
        str);
    if (parts.size() > 1)
    {
        std::vector<ptr_const<business_day_convention>> seq;
        seq.reserve(parts.size());
        for (const auto& part : parts)
        {
            seq.push_back(from_string(part));
        }
        return keep(util::make_ptr_const<business_day_convention_sequence>(std::move(seq)));
    }

    // "CONVENTION,CALENDAR": the calendar is looked up by registered name.
    // Names combine as in calendar_registry::from_string: "MODFOLLOWING,GBLO+USNY"
    // (business day in both) or "MODFOLLOWING,GBLO~USNY" (in either).
    const auto [convention_str, calendar_names] = split_calendars(trim(str));

    // "NB,CAL[+CAL2…]", "NBD,CAL[+CAL2…]", or "ND,CAL[+CAL2…]" → business_day_convention_offset
    {
        const std::string upper = to_upper(trim(convention_str));
        // Determine suffix: "BD" > "B" > "D" (longest match first).
        std::string_view suffix;
        if (upper.size() >= 2 && upper.substr(upper.size() - 2) == "BD")
        {
            suffix = "BD";
        }
        else if (!upper.empty() && upper.back() == 'B')
        {
            suffix = "B";
        }
        else if (!upper.empty() && upper.back() == 'D')
        {
            suffix = "D";
        }

        if (!suffix.empty())
        {
            int        days   = 0;
            const auto digits = upper.substr(0, upper.size() - suffix.size());
            const auto [ptr, ec] =
                std::from_chars(digits.data(), digits.data() + digits.size(), days);
            if (ec == std::errc{} && ptr == digits.data() + digits.size())
            {
                DATETIME_CHECK_VALUE(!calendar_names.empty(),
                    "business_day_convention::from_string: '{}' (shift) requires a calendar; "
                    "write '{}',<CALENDAR>",
                    upper,
                    upper);
                return keep(util::make_ptr_const<business_day_convention_offset>(
                    tenor(days, tenor_unit_enum::BUSINESS_DAY), make_calendar(calendar_names)));
            }
        }
    }

    const Parsed p = parse_call(convention_str);
    DATETIME_CHECK_VALUE(calendar_names.empty() || (!p.type_.empty() && p.args_.empty()),
        "business_day_convention::from_string: a calendar name only applies to a bare "
        "convention name, not '{}'",
        convention_str);

    // --- Bare (...) forms ------------------------------------------------------
    // Shape determines the convention:
    //   1 arg, integer    → roll_day(d)             e.g. (15)
    //   1 arg, WD>=d / WD>d → roll_weekday on-or-after / strictly after  e.g. (MONDAY>=15)
    //   1 arg, WD<=d / WD<d → roll_weekday on-or-before / strictly before e.g. (FRIDAY<=15)
    //   1 arg, WD         → roll_weekday same        e.g. (FRIDAY)
    //   1 arg, LAST_WD    → roll_weekday last        e.g. (LAST_FRIDAY)
    //   1 arg, NEXT_WD    → roll_weekday next        e.g. (NEXT_FRIDAY)
    //   1 arg, PREVIOUS_WD → roll_weekday previous   e.g. (PREVIOUS_FRIDAY)
    //   2 args (d,true)   → roll_day(d, ignore_ly)  e.g. (15,true)
    //   2 args (n,WD)     → roll_nth_weekday         e.g. (3,FRIDAY)

    if (p.type_.empty())
    {
        if (p.args_.size() == 1)
        {
            if (const auto d = try_parse_int(p.args_[0]))
            {
                return keep(util::make_ptr_const<business_day_convention_roll_day>(*d, false));
            }
            if (const auto rel = try_parse_relational_weekday(p.args_[0]))
            {
                return keep(util::make_ptr_const<business_day_convention_roll_weekday>(
                    rel->m_, rel->anchor_, rel->wd_));
            }
            const auto [m, wd] = parse_prefixed_weekday(p.args_[0]);
            return keep(util::make_ptr_const<business_day_convention_roll_weekday>(m, wd));
        }
        if (p.args_.size() == 2)
        {
            if (const auto n = try_parse_int(p.args_[0]))
            {
                const std::string a1 = to_upper(trim(p.args_[1]));
                if (a1 == "TRUE" || a1 == "1" || a1 == "FALSE" || a1 == "0")
                {
                    return keep(util::make_ptr_const<business_day_convention_roll_day>(
                        *n, a1 == "TRUE" || a1 == "1"));
                }
                return keep(util::make_ptr_const<business_day_convention_roll_nth_weekday>(
                    *n, parse_weekday(p.args_[1])));
            }
            DATETIME_THROW_VALUE("business_day_convention::from_string: two-arg (...) "
                                 "expects integer as first argument");
        }
        DATETIME_THROW_VALUE(
            "business_day_convention::from_string: bare (...) expects 1 or 2 arguments");
    }

    // --- Bare names (FpML or internal) → from_convention --------------------

    DATETIME_CHECK_VALUE(p.args_.empty(),
        "business_day_convention::from_string: unknown parameterized type '{}'",
        p.type_);

    // FpML RollConventionEnum day and weekday rolls, which take no calendar:
    // "15" is (15); "MON" is Strata's DayOfWeek roll, the same or next Monday: (NEXT_MON).
    if (calendar_names.empty())
    {
        if (const auto day = try_parse_int(p.type_))
        {
            DATETIME_CHECK_VALUE(*day >= 1 && *day <= 30,
                "business_day_convention::from_string: FpML day roll must be 1 through 30, got "
                "'{}'; use EOM for month-end",
                p.type_);
            return keep(util::make_ptr_const<business_day_convention_roll_day>(*day, false));
        }
        for (const std::string_view weekday : {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"})
        {
            if (p.type_ == weekday)
            {
                return keep(util::make_ptr_const<business_day_convention_roll_weekday>(
                    mode_enum::NEXT, parse_weekday(weekday)));
            }
        }
    }

    // FpML BusinessDayConventionEnum strings that differ from the internal enum names
    // (FOLLOWING / PRECEDING match directly and are handled by the fall-through below).
    static const std::pair<std::string_view, business_day_convention_enum> fpml_map[] = {
        {"NONE", business_day_convention_enum::UNADJUSTED},
        {"NOTAPPLICABLE", business_day_convention_enum::UNADJUSTED},
        {"MODFOLLOWING", business_day_convention_enum::MODIFIED_FOLLOWING},
        {"MODPRECEDING", business_day_convention_enum::MODIFIED_PRECEDING},
        {"NEAREST", business_day_convention_enum::NEAREST_FOLLOWING},
        {"FRN", business_day_convention_enum::FRN},
    };

    // Fall through: accept internal enum names (UNADJUSTED, MODIFIED_FOLLOWING, …).
    static constexpr std::pair<std::string_view, business_day_convention_enum> enum_names[] = {
        {"UNADJUSTED", business_day_convention_enum::UNADJUSTED},
        {"FOLLOWING", business_day_convention_enum::FOLLOWING},
        {"PRECEDING", business_day_convention_enum::PRECEDING},
        {"MODIFIED_FOLLOWING", business_day_convention_enum::MODIFIED_FOLLOWING},
        {"MODIFIED_FOLLOWING_BI_MONTHLY",
            business_day_convention_enum::MODIFIED_FOLLOWING_BI_MONTHLY},
        {"MODIFIEDFOLLOWINGBIMONTHLY", business_day_convention_enum::MODIFIED_FOLLOWING_BI_MONTHLY},
        {"MODIFIED_PRECEDING", business_day_convention_enum::MODIFIED_PRECEDING},
        {"NEAREST_FOLLOWING", business_day_convention_enum::NEAREST_FOLLOWING},
        {"NEAREST_PRECEDING", business_day_convention_enum::NEAREST_PRECEDING},
        {"FIRST_DAY", business_day_convention_enum::FIRST_DAY},
        {"FIRST_BUSINESS_DAY", business_day_convention_enum::FIRST_BUSINESS_DAY},
        {"SFE", business_day_convention_enum::SFE},
        {"TBILL", business_day_convention_enum::TBILL},
        {"IMM", business_day_convention_enum::IMM},
        {"IMMCAD", business_day_convention_enum::IMMCAD},
        {"IMMCDS", business_day_convention_enum::IMMCDS},
        {"IMMAUD", business_day_convention_enum::IMMAUD},
        {"IMMNZD", business_day_convention_enum::IMMNZD},
    };

    std::optional<business_day_convention_enum> convention;
    if (p.type_ == "EOM")
    {
        convention = calendar_names.empty() ? business_day_convention_enum::LAST_DAY
                                            : business_day_convention_enum::LAST_BUSINESS_DAY;
    }
    for (const auto& [fpml, value] : fpml_map)
    {
        if (p.type_ == fpml)
        {
            convention = value;
        }
    }
    for (const auto& [name, value] : enum_names)
    {
        if (p.type_ == name)
        {
            convention = value;
        }
    }
    DATETIME_CHECK_VALUE(
        convention, "business_day_convention::from_string: unknown convention '{}'", p.type_);

    const bool needs_calendar =
        business_day_convention_from_convention::requires_calendar(*convention);
    DATETIME_CHECK_VALUE(needs_calendar || calendar_names.empty(),
        "business_day_convention::from_string: '{}' does not take a calendar",
        p.type_);
    DATETIME_CHECK_VALUE(!needs_calendar || !calendar_names.empty(),
        "business_day_convention::from_string: '{}' requires a calendar; write '{}',<CALENDAR>",
        p.type_,
        p.type_);

    if (calendar_names.empty())
    {
        return keep(util::make_ptr_const<business_day_convention_from_convention>(*convention));
    }

    return keep(util::make_ptr_const<business_day_convention_from_convention>(
        *convention, make_calendar(calendar_names)));
}

//-----------------------------------------------------------------------------
const std::string& business_day_convention::to_string() const noexcept
{
    return source_text_;
}

}  // namespace datetime
