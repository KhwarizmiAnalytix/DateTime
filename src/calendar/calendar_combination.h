// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H
#define DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H

#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "src/date_range.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <type_traits>
#include <typeinfo>

namespace datetime::detail
{
/// Access to the closed-day bits of exact calendar_single objects.
struct closed_day_words
{
    // Only exact built-in types close the days their bits say.
    static bool indexed(const calendar& cal) noexcept
    {
        return typeid(cal) == typeid(calendar_single) &&
               !static_cast<const calendar_single&>(cal).search_dates_;
    }

    /// Closed days among the 64 that start on epoch day 64 * @p index.
    static std::uint64_t word(const calendar_single& cal, std::int64_t index) noexcept
    {
        const std::int64_t offset = index - cal.first_closed_day_ / 64;
        if (offset >= 0 && offset < static_cast<std::int64_t>(cal.closed_days_.size()))
        {
            return cal.closed_days_[static_cast<std::size_t>(offset)];
        }
        return cal.weekend_word(64 * index);
    }

    static std::uint64_t weekend_days(const calendar_single& cal) noexcept
    {
        return cal.weekend_days_;
    }
};

// Whether count_words() applies. Inspect live members on each call: a caller may
// retain a mutable alias.
template <class Combined> bool indexed_members(const Combined& combined)
{
    const auto& members = combined.calendars();
    return typeid(combined) == typeid(Combined) && !members.empty() &&
           std::all_of(members.begin(),
               members.end(),
               [](const auto& member) { return closed_day_words::indexed(*member); });
}

// Business days of the combination in [from, to), epoch days with from <= to, 64 days
// at a time: a sequence is closed when any member is, a union when all are.
template <class Combined>
int count_words(const Combined& combined, std::int64_t from, std::int64_t to)
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    if (from >= to)
    {
        return 0;
    }
    // Floor division: epoch days before 1970 are negative.
    const auto         word_of = [](std::int64_t day) { return day / 64 - (day % 64 < 0 ? 1 : 0); };
    const std::int64_t first   = word_of(from);
    const std::int64_t last    = word_of(to - 1);
    int                count   = 0;
    for (std::int64_t index = first; index <= last; ++index)
    {
        std::uint64_t closed = any_open ? ~std::uint64_t{0} : 0;
        for (const auto& member : combined.calendars())
        {
            const auto bits =
                closed_day_words::word(static_cast<const calendar_single&>(*member), index);
            closed = any_open ? closed & bits : closed | bits;
        }
        std::uint64_t open = ~closed;
        if (index == first)
        {
            open &= ~std::uint64_t{0} << static_cast<unsigned>(from - 64 * first);
        }
        if (index == last)
        {
            open &= ~std::uint64_t{0} >> static_cast<unsigned>(63 - (to - 1 - 64 * last));
        }
        count += std::popcount(open);
    }
    return count;
}

// Most days in any 7 that the combination can open, from its members' weekends
// alone; 7 where another kind of calendar leaves that unknown.
template <class Combined> int weekly_business_days(const Combined& combined)
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    if (typeid(combined) != typeid(Combined) || combined.calendars().empty())
    {
        return 7;
    }
    std::uint64_t closed = any_open ? 0x7F : 0;
    for (const auto& member : combined.calendars())
    {
        const calendar& cal = *member;
        if (typeid(cal) == typeid(calendar_single))
        {
            const auto weekend =
                closed_day_words::weekend_days(static_cast<const calendar_single&>(cal));
            closed = any_open ? closed & weekend : closed | weekend;
        }
        else if (any_open)
        {
            return 7;  // It may open any weekday.
        }
    }
    return 7 - std::popcount(closed);
}

template <class Combined> date shift_combined(const Combined& combined, date current, int n)
{
    if (current.invalid() || n == 0)
    {
        return current;
    }
    const int direction = n > 0 ? 1 : -1;
    auto      remaining = std::int64_t{n} * direction;
    const int per_week  = remaining > 7 ? weekly_business_days(combined) : 0;
    if (remaining > 7)
    {
        // Reject an out-of-range target before a long iteration.
        checked_shift(current, direction * minimum_span(remaining, per_week));
    }
    // No jump when no weekday is ever open: nothing bounds the weeks to take.
    if (per_week > 0 && indexed_members(combined))
    {
        const auto day = [](const date& value)
        { return std::int64_t{value.to_sys_days().time_since_epoch().count()}; };
        // Leave a final step so a jump ending on a holiday cannot be returned.
        while (remaining > per_week)
        {
            const auto weeks = (remaining - 1) / per_week;
            const auto next  = checked_shift(current, std::int64_t{direction} * 7 * weeks);
            // Business days in (current, next] going forward, [next, current) going back.
            remaining -= direction > 0 ? count_words(combined, day(current) + 1, day(next) + 1)
                                       : count_words(combined, day(next), day(current));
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
