// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H
#define DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H

#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "src/date_range.h"
#include "weekend_days.h"

#include <algorithm>
#include <cstdint>
#include <type_traits>
#include <typeinfo>

namespace datetime::detail
{
// Only exact built-in types have the weekend/holiday semantics below.
// Inspect live members on each call: a caller may retain a mutable alias.
template <class Combined> bool common_weekend(const Combined& combined)
{
    const auto& members = combined.calendars();
    if (typeid(combined) != typeid(Combined) || members.empty())
    {
        return false;
    }
    const calendar& first = *members.front();
    if (typeid(first) != typeid(calendar_single))
    {
        return false;
    }
    const auto weekend = static_cast<const calendar_single&>(first).weekend_type();
    for (auto it = members.begin() + 1; it != members.end(); ++it)
    {
        const calendar& cal = **it;
        if (typeid(cal) != typeid(calendar_single) ||
            static_cast<const calendar_single&>(cal).weekend_type() != weekend)
        {
            return false;
        }
    }
    return true;
}

// For matching weekends only weekday holidays can change the first calendar's
// count. A sequence loses each additional closure once. A union recovers a
// closure of the first member if at least one other member is open.
template <class Combined>
int count_common(const Combined& combined, const date& from, const date& to)
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    const auto&    members  = combined.calendars();
    const auto&    first    = static_cast<const calendar_single&>(*members.front());
    int            result   = first.number_of_business_days(from, to);
    if (members.size() == 1)
    {
        return result;
    }
    const date begin{from.to_sys_days()};
    const date end{to.to_sys_days()};
    if (members.size() == 2)
    {
        // Merge just the two sorted slices. Count a holiday in the source
        // only if the other centre is open that day.
        const auto& second    = static_cast<const calendar_single&>(*members[1]);
        const auto& source    = any_open ? first.dates() : second.dates();
        const auto& other     = any_open ? second.dates() : first.dates();
        auto        candidate = std::lower_bound(source.begin(), source.end(), begin);
        auto        match     = std::lower_bound(other.begin(), other.end(), begin);
        for (; candidate != source.end() && *candidate < end; ++candidate)
        {
            while (match != other.end() && *match < *candidate)
            {
                ++match;
            }
            if ((match == other.end() || *match != *candidate) && !first.is_weekend(*candidate))
            {
                result += any_open ? 1 : -1;
            }
        }
    }
    else if constexpr (any_open)
    {
        const auto& holidays = first.dates();
        for (auto it = std::lower_bound(holidays.begin(), holidays.end(), begin);
            it != holidays.end() && *it < end;
            ++it)
        {
            if (std::any_of(members.begin() + 1,
                    members.end(),
                    [&](const auto& member) { return member->is_business_day(*it); }))
            {
                ++result;
            }
        }
    }
    else
    {
        for (auto member = members.begin() + 1; member != members.end(); ++member)
        {
            const auto& holidays = static_cast<const calendar_single&>(**member).dates();
            for (auto it = std::lower_bound(holidays.begin(), holidays.end(), begin);
                it != holidays.end() && *it < end;
                ++it)
            {
                if (std::all_of(members.begin(),
                        member,
                        [&](const auto& earlier) { return earlier->is_business_day(*it); }))
                {
                    --result;
                }
            }
        }
    }
    return result;
}

// Most weekdays an exact calendar_single opens in any 7 days; 7 for any other calendar.
inline int weekly_business_days(const calendar& cal)
{
    if (typeid(cal) != typeid(calendar_single))
    {
        return 7;
    }
    return business_days_per_week(static_cast<const calendar_single&>(cal).weekend_type());
}

// Most days in any 7 that the combination can open, from its members' weekends
// alone: a sequence opens only when every member does, a union when any does.
template <class Combined> int weekly_business_days(const Combined& combined)
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    const auto&    members  = combined.calendars();
    if (typeid(combined) != typeid(Combined) || members.empty())
    {
        return 7;
    }
    int result = any_open ? 0 : 7;
    for (const auto& member : members)
    {
        const int open = weekly_business_days(*member);
        result         = any_open ? std::max(result, open) : std::min(result, open);
    }
    return result;
}

template <class Combined> date shift_combined(const Combined& combined, date current, int n)
{
    if (current.invalid() || n == 0)
    {
        return current;
    }
    const int direction = n > 0 ? 1 : -1;
    auto      remaining = std::int64_t{n} * direction;
    if (remaining > 7)
    {
        // Reject an out-of-range target before a long iteration.
        checked_shift(current, direction * minimum_span(remaining, weekly_business_days(combined)));
    }
    if (remaining > 7 && common_weekend(combined))
    {
        const auto& first    = static_cast<const calendar_single&>(*combined.calendars().front());
        const int   per_week = business_days_per_week(first.weekend_type());
        // Leave a final step so a jump ending on a holiday cannot be returned.
        while (remaining > per_week)
        {
            const auto weeks = (remaining - 1) / per_week;
            const auto next  = checked_shift(current, std::int64_t{direction} * 7 * weeks);
            remaining -= direction > 0 ? count_common(combined, current + 1, next + 1)
                                       : count_common(combined, next, current);
            current = next;
        }
    }
    // Plain steps: each moves to the adjacent business day, so one check of the
    // result covers the range.
    while (remaining-- > 0)
    {
        current = direction > 0 ? combined.next_business_day(current + 1)
                                : combined.previous_business_day(current - 1);
    }
    return debug_checked_date(current);
}
}  // namespace datetime::detail

#endif  // DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H
