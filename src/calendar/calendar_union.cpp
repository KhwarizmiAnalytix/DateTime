// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_union.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace datetime
{

//-----------------------------------------------------------------------------
calendar_union::~calendar_union() = default;

//-----------------------------------------------------------------------------
calendar_union::calendar_union(std::vector<ptr_const<calendar>> calendars)
    : calendars_(std::move(calendars))
{
    validate();
}

//-----------------------------------------------------------------------------
void calendar_union::validate() const
{
    DATETIME_CHECK_VALUE(!calendars_.empty(), "calendar_union needs at least one calendar");
    for (const auto& cal : calendars_)
    {
        DATETIME_CHECK_VALUE(cal != nullptr, "calendar_union: calendar is null");
    }
}

//-----------------------------------------------------------------------------
bool calendar_union::is_business_day(const date& date) const
{
    return std::any_of(calendars_.begin(),
        calendars_.end(),
        [&date](const auto& cal) { return cal->is_business_day(date); });
}

//-----------------------------------------------------------------------------
bool calendar_union::is_weekend(const date& date) const
{
    return std::all_of(calendars_.begin(),
        calendars_.end(),
        [&date](const auto& cal) { return cal->is_weekend(date); });
}

//-----------------------------------------------------------------------------
bool calendar_union::has_weekends() const
{
    // Weekends repeat weekly: check the seven days of one week (Mon 2024-01-01).
    const date monday(2024, 1, 1);
    for (int offset = 0; offset < 7; ++offset)
    {
        if (is_weekend(monday + offset))
        {
            return true;
        }
    }
    return false;
}

//-----------------------------------------------------------------------------
bool calendar_union::has_holidays() const
{
    const bool every_calendar_has_days_off = std::all_of(calendars_.begin(),
        calendars_.end(),
        [](const auto& cal) { return cal->has_holidays() || cal->has_weekends(); });
    return every_calendar_has_days_off && std::any_of(calendars_.begin(),
                                              calendars_.end(),
                                              [](const auto& cal) { return cal->has_holidays(); });
}

//-----------------------------------------------------------------------------
date calendar_union::next_business_day(const date& date) const
{
    // The earliest of the calendars' next business days.
    if (date.invalid())
    {
        return date;
    }
    datetime::date result = calendars_.front()->next_business_day(date);
    for (auto it = std::next(calendars_.begin()); it != calendars_.end(); ++it)
    {
        const datetime::date candidate = (*it)->next_business_day(date);
        if (candidate.to_sys_days() < result.to_sys_days())
        {
            result = candidate;
        }
    }
    return result;
}

//-----------------------------------------------------------------------------
date calendar_union::previous_business_day(const date& date) const
{
    // The latest of the calendars' previous business days.
    if (date.invalid())
    {
        return date;
    }
    datetime::date result = calendars_.front()->previous_business_day(date);
    for (auto it = std::next(calendars_.begin()); it != calendars_.end(); ++it)
    {
        const datetime::date candidate = (*it)->previous_business_day(date);
        if (candidate.to_sys_days() > result.to_sys_days())
        {
            result = candidate;
        }
    }
    return result;
}

//-----------------------------------------------------------------------------
date calendar_union::add_business_days(const date& from, int number_of_business_days) const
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
int calendar_union::number_of_business_days(const date& from_date, const date& to_date) const
{
    // Half-open [from_date, to_date), as calendar::number_of_business_days.
    DATETIME_CHECK_VALUE(
        !from_date.invalid() && !to_date.invalid(), "Business-day counts require valid dates");
    if (from_date.to_sys_days() > to_date.to_sys_days())
    {
        return -number_of_business_days(to_date, from_date);
    }

    int count = 0;
    for (date d = next_business_day(from_date); d.to_sys_days() < to_date.to_sys_days();
        d       = next_business_day(d + 1))
    {
        ++count;
    }
    return count;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar_union);
DATETIME_REGISTER_DERIVED_SERIALIZATION(calendar_union);

}  // namespace datetime
