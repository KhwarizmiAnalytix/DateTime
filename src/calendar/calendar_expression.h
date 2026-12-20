// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_CALENDAR_CALENDAR_EXPRESSION_H
#define DATETIME_SRC_CALENDAR_CALENDAR_EXPRESSION_H

#include <algorithm>
#include <string_view>
#include <utility>
#include <vector>

namespace datetime::detail
{

inline std::string_view trim_calendar_name(std::string_view name)
{
    const auto first = name.find_first_not_of(" \t");
    if (first == std::string_view::npos)
    {
        return {};
    }
    return name.substr(first, name.find_last_not_of(" \t") - first + 1);
}

/**
 * Splits a calendar expression into its calendar names.
 *
 * - "A+B" is a calendar_sequence: a business day in every calendar (Strata
 *   CombinedHolidayCalendar, HolidayCalendarId "A+B");
 * - "A~B" is a calendar_union: a business day in any calendar (Strata
 *   LinkedHolidayCalendar, HolidayCalendarId "A~B").
 *
 * '+' binds tighter than '~': "A+B~C" is the union of the sequence A+B and C.
 * The result is the union's terms, each the list of names of a sequence.
 * Names are trimmed of spaces and tabs; an empty name is kept as empty so the
 * caller can reject it with its own error.
 */
inline std::vector<std::vector<std::string_view>> parse_calendar_expression(
    std::string_view expression)
{
    // Splits @p text on @p separator; the last part runs to the end.
    const auto split = [](std::string_view text, char separator)
    {
        std::vector<std::string_view> parts;
        while (true)
        {
            const auto at = text.find(separator);
            parts.push_back(text.substr(0, at));
            if (at == std::string_view::npos)
            {
                return parts;
            }
            text = text.substr(at + 1);
        }
    };

    std::vector<std::vector<std::string_view>> terms;
    for (const auto term : split(expression, '~'))
    {
        auto names = split(term, '+');
        std::transform(names.begin(), names.end(), names.begin(), trim_calendar_name);
        terms.push_back(std::move(names));
    }
    return terms;
}

}  // namespace datetime::detail
#endif  // DATETIME_SRC_CALENDAR_CALENDAR_EXPRESSION_H
