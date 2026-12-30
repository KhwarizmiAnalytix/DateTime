// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar.h"

#include <algorithm>
#include <utility>

#include "calendar/calendar_bounded.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "calendar_equality.h"
#include "common/datetime_macros.h"

namespace datetime
{
namespace
{
template <class combined> bool same_members(const combined& lhs, const combined& rhs)
{
    const auto& a = lhs.calendars();
    const auto& b = rhs.calendars();
    return a.size() == b.size() &&
           std::equal(a.begin(),
               a.end(),
               b.begin(),
               [](const ptr_const<calendar>& x, const ptr_const<calendar>& y)
               { return detail::same_calendar(x, y); });
}
}  // namespace

//-----------------------------------------------------------------------------
bool detail::same_calendar(const ptr_const<calendar>& lhs, const ptr_const<calendar>& rhs)
{
    if (lhs == rhs)
    {
        return true;
    }
    if (lhs == nullptr || rhs == nullptr)
    {
        return false;
    }
    if (const auto* a = dynamic_cast<const calendar_single*>(lhs.get()))
    {
        const auto* b = dynamic_cast<const calendar_single*>(rhs.get());
        return b != nullptr && a->weekend_type() == b->weekend_type() && a->dates() == b->dates();
    }
    if (const auto* a = dynamic_cast<const calendar_sequence*>(lhs.get()))
    {
        const auto* b = dynamic_cast<const calendar_sequence*>(rhs.get());
        return b != nullptr && same_members(*a, *b);
    }
    if (const auto* a = dynamic_cast<const calendar_union*>(lhs.get()))
    {
        const auto* b = dynamic_cast<const calendar_union*>(rhs.get());
        return b != nullptr && same_members(*a, *b);
    }
    if (const auto* a = dynamic_cast<const calendar_bounded*>(lhs.get()))
    {
        const auto* b = dynamic_cast<const calendar_bounded*>(rhs.get());
        return b != nullptr && a->first_date() == b->first_date() &&
               a->last_date() == b->last_date() && same_calendar(a->holidays(), b->holidays());
    }
    return false;
}

//-----------------------------------------------------------------------------
calendar::~calendar() = default;

//-----------------------------------------------------------------------------
ptr_const<calendar> calendar::from_string(const std::string& registered_names)
{
    return calendar_registry::from_string(registered_names);
}

//-----------------------------------------------------------------------------
ptr_const<calendar> calendar::from_holidays(weekend_enum weekend, const std::vector<date>& holidays)
{
    return util::make_ptr_const<calendar_single>(weekend, holidays);
}

//-----------------------------------------------------------------------------
ptr_const<calendar> calendar::with_coverage(
    ptr_const<calendar> holidays, const date& first_date, const date& last_date)
{
    return util::make_ptr_const<calendar_bounded>(std::move(holidays), first_date, last_date);
}

//-----------------------------------------------------------------------------
void calendar::register_calendars(
    const std::vector<std::string>& names, const std::vector<ptr_const<calendar>>& values)
{
    calendar_registry::register_calendars(names, values);
}

//-----------------------------------------------------------------------------
void calendar::register_calendar(const std::string& name, ptr_const<calendar> value)
{
    calendar_registry::register_calendar(name, std::move(value));
}

//-----------------------------------------------------------------------------
void calendar::unregister_calendar(const std::string& name)
{
    calendar_registry::unregister_calendar(name);
}

//-----------------------------------------------------------------------------
bool calendar::is_registered(const std::string& name)
{
    return calendar_registry::is_registered(name);
}

//-----------------------------------------------------------------------------
std::vector<date> calendar::business_days(const date& from_date, const date& to_date) const
{
    DATETIME_CHECK_VALUE(
        !from_date.invalid() && !to_date.invalid(), "Business-day lists require valid dates");
    std::vector<date> days;
    const auto        end = to_date.to_sys_days();
    if (from_date.to_sys_days() >= end)
    {
        return days;
    }
    // Day by day: a search for the next business day could look past to_date.
    for (date day = from_date; day.to_sys_days() < end; ++day)
    {
        if (is_business_day(day))
        {
            days.push_back(day);
        }
    }
    return days;
}

//-----------------------------------------------------------------------------
int calendar::number_of_business_days_in_year(int year) const
{
    return number_of_business_days(date(year, 1, 1), date(year + 1, 1, 1));
}

//-----------------------------------------------------------------------------
std::string calendar::name() const
{
    if (auto registered = calendar_registry::name_of(*this); !registered.empty())
    {
        return registered;
    }
    const auto join = [](const std::vector<ptr_const<calendar>>& members, char separator)
    {
        std::string text;
        for (const auto& member : members)
        {
            text += (text.empty() ? "" : std::string(1, separator)) + member->name();
        }
        return text;
    };
    if (const auto* sequence = dynamic_cast<const calendar_sequence*>(this))
    {
        return join(sequence->calendars(), '+');
    }
    if (const auto* combined = dynamic_cast<const calendar_union*>(this))
    {
        return join(combined->calendars(), '~');
    }
    return "custom";
}

//-----------------------------------------------------------------------------
const std::string& calendar::to_string() const noexcept
{
    return source_text_;
}

}  // namespace datetime
