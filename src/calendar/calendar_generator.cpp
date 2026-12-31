// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_generator.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <iterator>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "common/datetime_macros.h"

namespace datetime
{
namespace
{
// Gregorian Easter Sunday, using the Meeus/Jones/Butcher computus.
date easter_sunday(int year)
{
    const int a = year % 19;
    const int b = year / 100;
    const int c = year % 100;
    const int f = (b + 8) / 25;
    const int g = (b - f + 1) / 3;
    const int h = (19 * a + b - b / 4 - g + 15) % 30;
    const int l = (32 + 2 * (b % 4) + 2 * (c / 4) - h - c % 4) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int n = h + l - 7 * m + 114;
    return {year, n / 31, n % 31 + 1};
}

int number(std::string_view token, int low, int high)
{
    if (token.starts_with('+') && !token.starts_with("+-"))
    {
        token.remove_prefix(1);
    }
    int value{};
    const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), value);
    DATETIME_CHECK_VALUE(
        error == std::errc{} && end == token.data() + token.size() && value >= low && value <= high,
        "expected an integer from {} to {}, got '{}'",
        low,
        high,
        token);
    return value;
}

std::chrono::weekday weekday(std::string_view token)
{
    static constexpr std::string_view names[] = {
        "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
    const auto* match = std::find_if(std::begin(names),
        std::end(names),
        [token](std::string_view name) { return token == name || token == name.substr(0, 3); });
    DATETIME_CHECK_VALUE(match != std::end(names), "unknown weekday '{}'", token);
    return std::chrono::weekday{static_cast<unsigned>(match - std::begin(names))};
}

std::function<date(int)> annual_rule(const std::vector<std::string>& words)
{
    if (words[0] == "FIXED" && words.size() == 2 && words[1].size() == 5)
    {
        // Parse against a leap year so that 02-29 is a valid rule.
        const auto day = date::from_string("2000-" + words[1]);
        return [day](int year)
        {
            const date result(year, day.month(), day.day());
            return result.month() == day.month() ? result : date{};
        };
    }
    if (words[0] == "NTH" && words.size() == 4)
    {
        const int  n     = number(words[1], 1, 5);
        const auto wd    = weekday(words[2]);
        const int  month = number(words[3], 1, 12);
        return [=](int year) { return date(year, month, 1).nth_weekday(n, wd); };
    }
    if (words[0] == "LAST" && words.size() == 3)
    {
        const auto wd    = weekday(words[1]);
        const int  month = number(words[2], 1, 12);
        return [=](int year) { return date(year, month, 1).last_weekday(wd); };
    }
    if (words[0] == "EASTER" && words.size() <= 2)
    {
        const int offset = words.size() == 1 ? 0 : number(words[1], -365, 365);
        return [offset](int year) { return easter_sunday(year) + offset; };
    }
    DATETIME_THROW_VALUE("invalid holiday rule or arguments for '{}'", words[0]);
}
}  // namespace

calendar_generator::calendar_generator(std::string script, weekend_enum weekend_type)
    : weekends_(weekend_type)
{
    std::istringstream input(std::move(script));
    std::string        line;
    for (int line_number = 1; std::getline(input, line); ++line_number)
    {
        std::istringstream       tokens(line.substr(0, line.find('#')));
        std::vector<std::string> words;
        for (std::string word; tokens >> word;)
        {
            std::transform(word.begin(),
                word.end(),
                word.begin(),
                [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
            words.push_back(std::move(word));
        }
        if (words.empty())
        {
            continue;
        }
        try
        {
            if (words[0] == "DATE" || words[0] == "EXCLUDE")
            {
                DATETIME_CHECK_VALUE(
                    words.size() == 2 && words[1].size() == 10, "expected {} YYYY-MM-DD", words[0]);
                const auto day = date::from_string(words[1]);
                DATETIME_CHECK_VALUE(day.year() >= 1, "year must be positive");
                (words[0] == "DATE" ? additions_ : exclusions_).push_back(day);
                continue;
            }
            auto observe = observance_enum::NONE;
            if (words.size() > 1)
            {
                if (words.back() == "FOLLOWING")
                {
                    observe = observance_enum::FOLLOWING;
                }
                else if (words.back() == "PRECEDING")
                {
                    observe = observance_enum::PRECEDING;
                }
                else if (words.back() == "NEAREST")
                {
                    observe = observance_enum::NEAREST;
                }
                if (observe != observance_enum::NONE)
                {
                    words.pop_back();
                }
            }
            rules_.push_back({annual_rule(words), observe});
        }
        catch (const std::invalid_argument& error)
        {
            DATETIME_THROW_VALUE("calendar_generator line {}: {}", line_number, error.what());
        }
    }
}

std::vector<date> calendar_generator::generate(int start_year, int end_year) const
{
    DATETIME_CHECK_VALUE(start_year >= 1 && start_year <= end_year && end_year <= 9999,
        "calendar_generator requires 1 <= start_year <= end_year <= 9999");

    // Reserve actual closures first, then assign substitutes in nominal date order.
    // Include neighbouring years for December/January substitutions and Easter offsets.
    std::set<date>                        holidays(additions_.begin(), additions_.end());
    std::set<std::pair<date, observance_enum>> substitutes;
    for (int year = std::max(1, start_year - 1); year <= std::min(9999, end_year + 1); ++year)
    {
        for (const auto& rule : rules_)
        {
            const date day = rule.in_year_(year);
            if (day.invalid())
            {
                continue;
            }
            if (rule.observe_ != observance_enum::NONE && weekends_.is_weekend(day))
            {
                substitutes.emplace(day, rule.observe_);
            }
            else
            {
                holidays.insert(day);
            }
        }
    }

    const auto available = [&](const date& day)
    { return !weekends_.is_weekend(day) && !holidays.contains(day); };
    for (const auto& [day, observe] : substitutes)
    {
        for (int distance = 1;; ++distance)
        {
            if (observe != observance_enum::PRECEDING && available(day + distance))
            {
                holidays.insert(day + distance);
                break;
            }
            if (observe != observance_enum::FOLLOWING && available(day - distance))
            {
                holidays.insert(day - distance);
                break;
            }
        }
    }
    for (const auto& day : exclusions_)
    {
        holidays.erase(day);
    }
    return {
        holidays.lower_bound(date(start_year, 1, 1)), holidays.upper_bound(date(end_year, 12, 31))};
}
}  // namespace datetime
