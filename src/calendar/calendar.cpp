// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar.h"

#include <utility>

#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"

namespace datetime
{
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
int calendar::number_of_business_days_in_year(int year) const
{
    return number_of_business_days(date(year, 1, 1), date(year + 1, 1, 1));
}

}  // namespace datetime
