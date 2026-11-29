/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@date.co.uk
 * Website: https://www.date.co.uk
 */

#include "business_day_convention/business_day_convention.h"

#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "business_day_convention/business_day_convention_shift.h"
#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "date.h"
#include "tenor.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <iterator>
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
date business_day_convention::roll(const date& d, const tenor& t) const
{
    // Handle zero tenor - just apply adjustment to the base date
    if (t.n() == 0)
    {
        return adjust(d);
    }

    // Handle calendar day tenors - simple date arithmetic without business day adjustment
    if (t.unit() == tenor_unit_enum::DAY)
    {
        date d1 = d;
        d1 += t.n();
        return d1;
    }

    // Handle business day tenors - requires calendar for business day calculations
    if (t.unit() == tenor_unit_enum::BUSINESS_DAY)
    {
        DATETIME_CHECK(holidays_ != nullptr,
            "Calendar is required for business day tenor calculations but was not provided");

        return holidays_->add_business_days(d, t.n());
    }

    // Handle period tenors (weeks, months, years) - add the period then apply adjustment
    date d1 = d + t;

    return adjust(d1);
}

namespace
{

std::string to_upper(std::string_view sv)
{
    std::string s(sv);
    std::transform(s.begin(),
        s.end(),
        s.begin(),
        [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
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
    throw std::invalid_argument(
        "business_day_convention::from_string: unknown weekday '" + std::string(sv) + "'");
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

    const auto rparen = sv.rfind(')');
    if (rparen == std::string_view::npos || rparen < lparen)
    {
        throw std::invalid_argument(
            "business_day_convention::from_string: unmatched '(' in '" + std::string(sv) + "'");
    }

    Parsed result;
    result.type_           = to_upper(trim(sv.substr(0, lparen)));
    std::string_view inner = sv.substr(lparen + 1, rparen - lparen - 1);

    // Split on commas.
    while (!inner.empty())
    {
        const auto comma = inner.find(',');
        result.args_.push_back(std::string(trim(inner.substr(0, comma))));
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

// Splits "CONVENTION,CAL1[,CAL2...]" at the first comma outside parentheses.
// `calendars_` is empty when there is no such comma.
struct ConventionAndCalendars
{
    std::string_view         convention_;
    std::vector<std::string> calendars_;
};

// One registered name gives that calendar; several give their calendar_sequence.
ptr_const<calendar> make_calendar(const std::vector<std::string>& names)
{
    if (names.size() == 1)
    {
        return calendar_registry::from_string(names.front());
    }
    std::vector<ptr_const<calendar>> calendars;
    calendars.reserve(names.size());
    std::transform(names.begin(),
        names.end(),
        std::back_inserter(calendars),
        [](const auto& name) { return calendar_registry::from_string(name); });
    return util::make_ptr_const<calendar_sequence>(std::move(calendars));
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
            ConventionAndCalendars result{trim(sv.substr(0, i)), {}};
            std::string_view       rest = sv.substr(i + 1);
            while (true)
            {
                const auto comma = rest.find(',');
                const auto name  = trim(rest.substr(0, comma));
                if (name.empty())
                {
                    throw std::invalid_argument(
                        "business_day_convention::from_string: empty calendar name in '" +
                        std::string(sv) + "'");
                }
                if (!calendar_registry::is_registered(std::string(name)))
                {
                    throw std::invalid_argument(
                        "business_day_convention::from_string: unregistered calendar '" +
                        std::string(name) + "'");
                }
                result.calendars_.emplace_back(name);
                if (comma == std::string_view::npos)
                {
                    break;
                }
                rest = rest.substr(comma + 1);
            }
            return result;
        }
    }
    return {sv, {}};
}

using mode = business_day_convention_roll_weekday::mode;

// Parses "LAST_FRIDAY", "NEXT_MONDAY", "PREVIOUS_FRI", "WEDNESDAY" → {mode, weekday}.
// No prefix → mode::SAME.
struct PrefixedWeekday
{
    mode                 m_;
    std::chrono::weekday wd_;
};

PrefixedWeekday parse_prefixed_weekday(std::string_view sv)
{
    const std::string up = to_upper(trim(sv));
    if (up.empty())
    {
        throw std::invalid_argument("business_day_convention::from_string: empty weekday string");
    }

    static constexpr std::pair<std::string_view, mode> prefixes[] = {
        {"LAST_", mode::LAST}, {"NEXT_", mode::NEXT}, {"PREVIOUS_", mode::PREVIOUS}};

    const std::string_view view = up;
    for (const auto& [prefix, m] : prefixes)
    {
        if (view.substr(0, prefix.size()) == prefix)
        {
            return {m, parse_weekday(view.substr(prefix.size()))};
        }
    }
    return {mode::SAME, parse_weekday(up)};
}

// Parses "MONDAY>=15" (on/after), "MONDAY>15" (strictly after),
// "FRIDAY<=15" (on/before) or "FRIDAY<15" (strictly before).
struct RelationalWeekday
{
    mode                 m_;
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

    mode m;
    if (is_after)
    {
        m = inclusive ? mode::AFTER : mode::STRICTLY_AFTER;
    }
    else
    {
        m = inclusive ? mode::BEFORE : mode::STRICTLY_BEFORE;
    }
    return RelationalWeekday{m, parse_weekday(sv.substr(0, pos)), *anchor};
}

}  // namespace

//-----------------------------------------------------------------------------
ptr_const<business_day_convention> business_day_convention::from_string(std::string_view str)
{
    // Handle union: "A & B & C" → business_day_convention_sequence
    const auto parts = split_union(trim(str));
    if (parts.size() > 1)
    {
        std::vector<ptr_const<business_day_convention>> seq;
        seq.reserve(parts.size());
        for (const auto& part : parts)
        {
            seq.push_back(from_string(part));
        }
        return util::make_ptr_const<business_day_convention_sequence>(std::move(seq));
    }

    // "CONVENTION,CALENDAR": the calendar is looked up by registered name.
    // Several names ("MODFOLLOWING,GBLO,USNY") are combined into a calendar_sequence.
    const auto [convention_str, calendar_names] = split_calendars(trim(str));

    // "NB,CAL[,CAL2…]", "NBD,CAL[,CAL2…]", or "ND,CAL[,CAL2…]" → business_day_convention_shift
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
                if (calendar_names.empty())
                {
                    throw std::invalid_argument("business_day_convention::from_string: '" + upper +
                                                "' (shift) requires a calendar; write '" + upper +
                                                ",<CALENDAR>'");
                }
                return util::make_ptr_const<business_day_convention_shift>(
                    days, make_calendar(calendar_names));
            }
        }
    }

    const Parsed p = parse_call(convention_str);
    if (!calendar_names.empty() && (p.type_.empty() || !p.args_.empty()))
    {
        throw std::invalid_argument(
            "business_day_convention::from_string: a calendar name only applies to a bare "
            "convention name, not '" +
            std::string(convention_str) + "'");
    }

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
                return util::make_ptr_const<business_day_convention_roll_day>(*d, false);
            }
            if (const auto rel = try_parse_relational_weekday(p.args_[0]))
            {
                return util::make_ptr_const<business_day_convention_roll_weekday>(
                    rel->m_, rel->anchor_, rel->wd_);
            }
            const auto [m, wd] = parse_prefixed_weekday(p.args_[0]);
            return util::make_ptr_const<business_day_convention_roll_weekday>(m, wd);
        }
        if (p.args_.size() == 2)
        {
            if (const auto n = try_parse_int(p.args_[0]))
            {
                const std::string a1 = to_upper(trim(p.args_[1]));
                if (a1 == "TRUE" || a1 == "1" || a1 == "FALSE" || a1 == "0")
                {
                    return util::make_ptr_const<business_day_convention_roll_day>(
                        *n, a1 == "TRUE" || a1 == "1");
                }
                return util::make_ptr_const<business_day_convention_roll_nth_weekday>(
                    *n, parse_weekday(p.args_[1]));
            }
            throw std::invalid_argument("business_day_convention::from_string: two-arg (...) "
                                        "expects integer as first argument");
        }
        throw std::invalid_argument(
            "business_day_convention::from_string: bare (...) expects 1 or 2 arguments");
    }

    // --- Bare names (FpML or internal) → from_convention --------------------

    if (!p.args_.empty())
    {
        throw std::invalid_argument(
            "business_day_convention::from_string: unknown parameterized type '" + p.type_ + "'");
    }

    // FpML BusinessDayConventionEnum strings that differ from the internal enum names
    // (FOLLOWING / PRECEDING match directly and are handled by the fall-through below).
    static const std::pair<std::string_view, business_day_convention_enum> fpml_map[] = {
        {"NONE", business_day_convention_enum::UNADJUSTED},
        {"NOTAPPLICABLE", business_day_convention_enum::UNADJUSTED},
        {"MODFOLLOWING", business_day_convention_enum::MODIFIED_FOLLOWING},
        {"MODPRECEDING", business_day_convention_enum::MODIFIED_PRECEDING},
        {"NEAREST", business_day_convention_enum::NEAREST_FOLLOWING},
        {"FRN", business_day_convention_enum::MODIFIED_FOLLOWING},
        {"EOM", business_day_convention_enum::LAST_DAY},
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
        {"LAST_DAY", business_day_convention_enum::LAST_DAY},
        {"FIRST_DAY", business_day_convention_enum::FIRST_DAY},
        {"LAST_BUSINESS_DAY", business_day_convention_enum::LAST_BUSINESS_DAY},
        {"FIRST_BUSINESS_DAY", business_day_convention_enum::FIRST_BUSINESS_DAY},
        {"IMM", business_day_convention_enum::IMM},
        {"IMMCAD", business_day_convention_enum::IMMCAD},
        {"IMM_CDS", business_day_convention_enum::IMM_CDS},
        {"IMMAUD", business_day_convention_enum::IMMAUD},
        {"IMMNZD", business_day_convention_enum::IMMNZD},
    };

    std::optional<business_day_convention_enum> convention;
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
    if (!convention)
    {
        throw std::invalid_argument(
            "business_day_convention::from_string: unknown convention '" + p.type_ + "'");
    }

    const bool needs_calendar =
        business_day_convention_from_convention::requires_calendar(*convention);
    if (!needs_calendar && !calendar_names.empty())
    {
        throw std::invalid_argument(
            "business_day_convention::from_string: '" + p.type_ + "' does not take a calendar");
    }
    if (needs_calendar && calendar_names.empty())
    {
        throw std::invalid_argument("business_day_convention::from_string: '" + p.type_ +
                                    "' requires a calendar; write '" + p.type_ + ",<CALENDAR>'");
    }

    if (calendar_names.empty())
    {
        return util::make_ptr_const<business_day_convention_from_convention>(*convention);
    }

    return util::make_ptr_const<business_day_convention_from_convention>(
        *convention, make_calendar(calendar_names));
}

}  // namespace datetime
