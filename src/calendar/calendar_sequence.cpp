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

#include "calendar/calendar_sequence.h"

#include <algorithm>
#include <utility>

namespace datetime
{
namespace
{
// Moves @p d with @p step (a calendar's next_ or previous_business_day) until
// every calendar leaves it unchanged, i.e. it is a business day in all of them.
// Each step only moves in one direction, so the loop ends on the first such date.
template <typename Step>
date common_business_day(const std::vector<ptr_const<calendar>>& calendars, date d, Step step)
{
    // An invalid date absorbs arithmetic, so it cannot be moved.
    bool moved = !d.invalid();
    while (moved)
    {
        moved = false;
        for (const auto& cal : calendars)
        {
            const date next = step(*cal, d);
            if (next != d)
            {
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
    DATETIME_CHECK(!calendars_.empty(), "calendar_sequence needs at least one calendar");
    for (const auto& cal : calendars_)
    {
        DATETIME_CHECK(cal != nullptr, "calendar_sequence: calendar is null");
    }
}

//-----------------------------------------------------------------------------
bool calendar_sequence::is_business_day(const date& date) const
{
    return std::all_of(calendars_.begin(),
        calendars_.end(),
        [&date](const auto& cal) { return cal->is_business_day(date); });
}

//-----------------------------------------------------------------------------
bool calendar_sequence::is_weekend(const date& date) const
{
    return std::any_of(calendars_.begin(),
        calendars_.end(),
        [&date](const auto& cal) { return cal->is_weekend(date); });
}

//-----------------------------------------------------------------------------
bool calendar_sequence::has_weekends() const noexcept
{
    return std::any_of(
        calendars_.begin(), calendars_.end(), [](const auto& cal) { return cal->has_weekends(); });
}

//-----------------------------------------------------------------------------
bool calendar_sequence::has_holidays() const noexcept
{
    return std::any_of(
        calendars_.begin(), calendars_.end(), [](const auto& cal) { return cal->has_holidays(); });
}

//-----------------------------------------------------------------------------
date calendar_sequence::next_business_day(const date& date) const
{
    return common_business_day(calendars_,
        date,
        [](const calendar& cal, const datetime::date& d) { return cal.next_business_day(d); });
}

//-----------------------------------------------------------------------------
date calendar_sequence::previous_business_day(const date& date) const
{
    return common_business_day(calendars_,
        date,
        [](const calendar& cal, const datetime::date& d) { return cal.previous_business_day(d); });
}

//-----------------------------------------------------------------------------
date calendar_sequence::add_business_days(const date& from, int number_of_business_days) const
{
    // Strata HolidayCalendar::shift: each step moves to the next (n > 0) or
    // previous (n < 0) business day strictly beyond the current date.
    date current = from;
    if (from.invalid())
    {
        return current;
    }
    for (int i = 0; i < number_of_business_days; ++i)
    {
        current = next_business_day(current + 1);
    }
    for (int i = 0; i > number_of_business_days; --i)
    {
        current = previous_business_day(current - 1);
    }
    return current;
}

//-----------------------------------------------------------------------------
int calendar_sequence::number_of_business_days(const date& from_date, const date& to_date) const
{
    // Half-open [from_date, to_date), as calendar::number_of_business_days.
    DATETIME_CHECK_VALUE(
        !from_date.invalid() && !to_date.invalid(), "Business-day counts require valid dates");
    if (from_date > to_date)
    {
        return -number_of_business_days(to_date, from_date);
    }

    int count = 0;
    for (date d = next_business_day(from_date); d < to_date; d = next_business_day(d + 1))
    {
        ++count;
    }
    return count;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar_sequence);
DATETIME_REGISTER_DERIVED_SERIALIZATION(calendar_sequence);

}  // namespace datetime
