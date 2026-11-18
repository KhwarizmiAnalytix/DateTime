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
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include "business_day_convention/business_day_convention_factory.h"

#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "business_day_convention/business_day_convention_roll_weekday.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <stdexcept>
#include <string>
#include <string_view>

namespace datetime
{

namespace
{

std::string to_upper(std::string_view sv)
{
    std::string s(sv);
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

std::string_view trim(std::string_view sv)
{
    const auto first = sv.find_first_not_of(" \t");
    if (first == std::string_view::npos)
        return {};
    const auto last = sv.find_last_not_of(" \t");
    return sv.substr(first, last - first + 1);
}

int parse_int(std::string_view sv)
{
    sv = trim(sv);
    int value{};
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
    if (ec != std::errc{} || ptr != sv.data() + sv.size())
        throw std::invalid_argument("make_business_day_convention: expected integer, got '" +
                                    std::string(sv) + "'");
    return value;
}

std::chrono::weekday parse_weekday(std::string_view sv)
{
    const std::string up = to_upper(trim(sv));
    if (up == "SUNDAY"    || up == "SUN") return std::chrono::Sunday;
    if (up == "MONDAY"    || up == "MON") return std::chrono::Monday;
    if (up == "TUESDAY"   || up == "TUE") return std::chrono::Tuesday;
    if (up == "WEDNESDAY" || up == "WED") return std::chrono::Wednesday;
    if (up == "THURSDAY"  || up == "THU") return std::chrono::Thursday;
    if (up == "FRIDAY"    || up == "FRI") return std::chrono::Friday;
    if (up == "SATURDAY"  || up == "SAT") return std::chrono::Saturday;
    throw std::invalid_argument("make_business_day_convention: unknown weekday '" +
                                std::string(sv) + "'");
}

// Splits "TYPE(arg1,arg2,...)" into {type="TYPE", args=["arg1","arg2",...]}.
// Returns false if the string has no parentheses (bare name).
struct Parsed
{
    std::string              type;
    std::vector<std::string> args;
};

Parsed parse_call(std::string_view sv)
{
    sv = trim(sv);
    const auto lparen = sv.find('(');
    if (lparen == std::string_view::npos)
        return {to_upper(sv), {}};

    const auto rparen = sv.rfind(')');
    if (rparen == std::string_view::npos || rparen < lparen)
        throw std::invalid_argument("make_business_day_convention: unmatched '(' in '" +
                                    std::string(sv) + "'");

    Parsed result;
    result.type        = to_upper(trim(sv.substr(0, lparen)));
    std::string_view inner = sv.substr(lparen + 1, rparen - lparen - 1);

    // Split on commas.
    while (!inner.empty())
    {
        const auto comma = inner.find(',');
        result.args.push_back(std::string(trim(inner.substr(0, comma))));
        if (comma == std::string_view::npos)
            break;
        inner = inner.substr(comma + 1);
    }

    return result;
}

void require_args(const Parsed& p, std::size_t n)
{
    if (p.args.size() != n)
        throw std::invalid_argument("make_business_day_convention: " + p.type + " expects " +
                                    std::to_string(n) + " argument(s), got " +
                                    std::to_string(p.args.size()));
}

}  // namespace

//-----------------------------------------------------------------------------
ptr_const<business_day_convention>
make_business_day_convention(std::string_view str, const ptr_const<calendar>& holidays)
{
    const Parsed p = parse_call(str);

    // --- Parameterised roll types -------------------------------------------

    if (p.type == "ROLL_DAY")
    {
        if (p.args.size() < 1 || p.args.size() > 2)
            throw std::invalid_argument(
                "make_business_day_convention: ROLL_DAY expects 1 or 2 arguments");
        const int  d          = parse_int(p.args[0]);
        const bool ignore_ly  = (p.args.size() == 2) &&
                                 (to_upper(p.args[1]) == "TRUE" || p.args[1] == "1");
        return util::make_ptr_const<business_day_convention_roll_day>(d, ignore_ly);
    }

    if (p.type == "NTH_WEEKDAY")
    {
        require_args(p, 2);
        return util::make_ptr_const<business_day_convention_roll_nth_weekday>(
            parse_int(p.args[0]), parse_weekday(p.args[1]));
    }

    if (p.type == "WEEKDAY")
    {
        require_args(p, 1);
        return util::make_ptr_const<business_day_convention_roll_weekday>(
            business_day_convention_roll_weekday::mode::same, parse_weekday(p.args[0]));
    }

    if (p.type == "BWEEKDAY")
    {
        require_args(p, 2);
        return util::make_ptr_const<business_day_convention_roll_weekday>(
            business_day_convention_roll_weekday::mode::before,
            parse_int(p.args[0]), parse_weekday(p.args[1]));
    }

    if (p.type == "AWEEKDAY")
    {
        require_args(p, 2);
        return util::make_ptr_const<business_day_convention_roll_weekday>(
            business_day_convention_roll_weekday::mode::after,
            parse_int(p.args[0]), parse_weekday(p.args[1]));
    }

    if (p.type == "LWEEKDAY")
    {
        require_args(p, 1);
        return util::make_ptr_const<business_day_convention_roll_weekday>(
            business_day_convention_roll_weekday::mode::last, parse_weekday(p.args[0]));
    }

    // --- Bare names (FpML or internal) → from_convention --------------------

    if (!p.args.empty())
        throw std::invalid_argument(
            "make_business_day_convention: unknown parameterized type '" + p.type + "'");

    // Map FpML BusinessDayConventionEnum strings to internal enum values.
    // Any name not listed here falls through to from_string() which accepts
    // the internal magic_enum names (MODIFIED_FOLLOWING, UNADJUSTED, …).
    static const std::pair<std::string_view, business_day_convention_enum> fpml_map[] = {
        {"NONE",          business_day_convention_enum::UNADJUSTED       },
        {"NOTAPPLICABLE", business_day_convention_enum::UNADJUSTED       },
        {"FOLLOWING",     business_day_convention_enum::FOLLOWING        },
        {"PRECEDING",     business_day_convention_enum::PRECEDING        },
        {"MODFOLLOWING",  business_day_convention_enum::MODIFIED_FOLLOWING},
        {"MODPRECEDING",  business_day_convention_enum::MODIFIED_PRECEDING},
        {"FRN",           business_day_convention_enum::MODIFIED_FOLLOWING},
        {"EOM",           business_day_convention_enum::LAST_DAY         },
    };

    for (const auto& [fpml, convention] : fpml_map)
    {
        if (p.type == fpml)
            return util::make_ptr_const<business_day_convention_from_convention>(
                convention, holidays);
    }

    // Fall through: accept internal enum names (UNADJUSTED, MODIFIED_FOLLOWING, …).
    const auto convention = from_string(p.type);
    return util::make_ptr_const<business_day_convention_from_convention>(convention, holidays);
}

}  // namespace datetime
