// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_sequence.h"

#include "calendar_combination.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace datetime
{
namespace
{
// Moves @p d with @p step (a calendar's next_ or previous_business_day) until
// every calendar leaves it unchanged, i.e. it is a business day in all of them.
// Each step only moves in one direction, so the loop ends on the first such date; a search
// that moves kMaxMoves times has members that never agree.
constexpr int kMaxMoves = 36'600;  // each move is at least a day: a century or more

template <typename Step>
date common_business_day(
    const std::vector<ptr_const<calendar>>& calendars, date d, int direction, Step step)
{
    int moves = 0;
    // An invalid date absorbs arithmetic, so it cannot be moved.
    bool moved = !d.invalid();
    while (moved)
    {
        moved = false;
        for (const auto& cal : calendars)
        {
            const date next = step(detail::data_of(*cal), d);
            if (next != d)
            {
                detail::checked_step(d, next, direction);
                DATETIME_CHECK_VALUE(
                    ++moves <= kMaxMoves, "calendar_sequence: no business day common to all");
                d     = next;
                moved = true;
            }
        }
    }
    return d;
}
}  // namespace

//-----------------------------------------------------------------------------
calendar_sequence::~calendar_sequence() = default;

//-----------------------------------------------------------------------------
calendar_sequence::calendar_sequence(std::vector<ptr_const<calendar>> calendars)
    : calendars_(std::move(calendars))
{
    validate();
}

//-----------------------------------------------------------------------------
void calendar_sequence::validate() const
{
    DATETIME_CHECK_VALUE(!calendars_.empty(), "calendar_sequence needs at least one calendar");
    for (const auto& cal : calendars_)
    {
        DATETIME_CHECK_VALUE(cal != nullptr, "calendar_sequence: calendar is null");
    }
}

//-----------------------------------------------------------------------------
bool calendar_sequence::is_business_day(const date& date) const
{
    return std::all_of(calendars_.begin(),
        calendars_.end(),
        [&date](const auto& cal) { return detail::data_of(*cal).is_business_day(date); });
}

//-----------------------------------------------------------------------------
bool calendar_sequence::is_weekend(const date& date) const
{
    return std::any_of(calendars_.begin(),
        calendars_.end(),
        [&date](const auto& cal) { return cal->is_weekend(date); });
}

//-----------------------------------------------------------------------------
bool calendar_sequence::has_weekends() const
{
    return std::any_of(
        calendars_.begin(), calendars_.end(), [](const auto& cal) { return cal->has_weekends(); });
}

//-----------------------------------------------------------------------------
bool calendar_sequence::has_holidays() const
{
    return std::any_of(
        calendars_.begin(), calendars_.end(), [](const auto& cal) { return cal->has_holidays(); });
}

//-----------------------------------------------------------------------------
date calendar_sequence::next_business_day(const date& date) const
{
    return common_business_day(calendars_,
        date,
        1,
        [](const calendar& cal, const datetime::date& d) { return cal.next_business_day(d); });
}

//-----------------------------------------------------------------------------
date calendar_sequence::previous_business_day(const date& date) const
{
    return common_business_day(calendars_,
        date,
        -1,
        [](const calendar& cal, const datetime::date& d) { return cal.previous_business_day(d); });
}

//-----------------------------------------------------------------------------
date calendar_sequence::add_business_days(const date& from, int number_of_business_days) const
{
    return detail::shift_combined(*this, from, number_of_business_days);
}

//-----------------------------------------------------------------------------
int calendar_sequence::number_of_business_days(const date& from_date, const date& to_date) const
{
    // Half-open [from_date, to_date), as calendar::number_of_business_days.
    DATETIME_CHECK_VALUE(
        !from_date.invalid() && !to_date.invalid(), "Business-day counts require valid dates");
    if (from_date.to_sys_days() > to_date.to_sys_days())
    {
        return -number_of_business_days(to_date, from_date);
    }

    int        words   = 0;
    const bool indexed = detail::with_words(*this,
        [&](const auto& members)
        {
            words = detail::count_words<calendar_sequence>(
                members, detail::epoch_day(from_date), detail::epoch_day(to_date));
        });
    if (indexed)
    {
        return words;
    }

    int count = 0;
    for (date d = from_date; d.to_sys_days() < to_date.to_sys_days(); ++d)
    {
        count += is_business_day(d) ? 1 : 0;
    }
    return count;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar_sequence);
DATETIME_REGISTER_DERIVED_SERIALIZATION(calendar_sequence);

}  // namespace datetime
