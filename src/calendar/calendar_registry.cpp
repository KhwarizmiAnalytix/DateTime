// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_registry.h"

#include <map>
#include <mutex>
#include <utility>
#include <vector>

#include "calendar/calendar_sequence.h"
#include "calendar/calendar_union.h"
#include "calendar_expression.h"

namespace datetime
{
namespace
{
std::map<std::string, ptr_const<calendar>>& named_calendars()
{
    static std::map<std::string, ptr_const<calendar>> values;
    return values;
}

std::mutex& calendar_mutex()
{
    static std::mutex value;
    return value;
}

ptr_const<calendar> find_registered(const std::string& name)
{
    DATETIME_CHECK_VALUE(!name.empty(), "Calendar name is empty");
    std::lock_guard<std::mutex> lock(calendar_mutex());
    auto                        found = named_calendars().find(name);
    DATETIME_CHECK_VALUE(found != named_calendars().end(), "Unregistered calendar: {}", name);
    return found->second;
}
}  // namespace

//-----------------------------------------------------------------------------
void calendar_registry::register_calendar(const std::string& name, ptr_const<calendar> value)
{
    // ',' separates a convention from its calendars; '+' and '~' combine calendars.
    DATETIME_CHECK_VALUE(!name.empty() && name.find_first_of(",+~") == std::string::npos,
        "Invalid calendar name '{}'",
        name);
    DATETIME_CHECK_VALUE(value != nullptr, "Calendar '{}' is null", name);
    // Declared before the lock, so a replaced calendar is destroyed after it is released:
    // its destructor may call back into the registry (a calendar written in a script).
    ptr_const<calendar>         replaced;
    std::lock_guard<std::mutex> lock(calendar_mutex());
    auto&                       slot  = named_calendars();
    const auto                  found = slot.find(name);
    if (found != slot.end())
    {
        replaced      = std::move(found->second);
        found->second = std::move(value);
    }
    else
    {
        slot.emplace(name, std::move(value));
    }
}

//-----------------------------------------------------------------------------
void calendar_registry::unregister_calendar(const std::string& name)
{
    // Declared before the lock, so the calendar is destroyed after it is released:
    // the destructor may run code outside this library (a calendar written in a script).
    std::map<std::string, ptr_const<calendar>>::node_type removed;
    std::lock_guard<std::mutex>                           lock(calendar_mutex());
    removed = named_calendars().extract(name);
}

//-----------------------------------------------------------------------------
bool calendar_registry::is_registered(const std::string& name)
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    return named_calendars().find(name) != named_calendars().end();
}

//-----------------------------------------------------------------------------
ptr_const<calendar> calendar_registry::from_string(const std::string& registered_names)
{
    // find_registered rejects an empty name ("", "+GBLO", "GBLO++USNY", "GBLO~").
    const auto terms = detail::parse_calendar_expression(registered_names);

    std::vector<ptr_const<calendar>> united;
    united.reserve(terms.size());
    for (const auto& names : terms)
    {
        std::vector<ptr_const<calendar>> sequence;
        sequence.reserve(names.size());
        for (const auto name : names)
        {
            sequence.push_back(find_registered(std::string(name)));
        }
        united.push_back(sequence.size() == 1
                             ? std::move(sequence.front())
                             : util::make_ptr_const<calendar_sequence>(std::move(sequence)));
    }
    return united.size() == 1 ? std::move(united.front())
                              : util::make_ptr_const<calendar_union>(std::move(united));
}

}  // namespace datetime
