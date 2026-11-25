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

#include "calendar/calendar_registry.h"

#include <map>
#include <mutex>
#include <sstream>
#include <utility>
#include <vector>

#include "calendar/calendar_sequence.h"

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
    DATETIME_CHECK(!name.empty(), "Calendar name is empty");
    std::lock_guard<std::mutex> lock(calendar_mutex());
    auto                        found = named_calendars().find(name);
    DATETIME_CHECK(found != named_calendars().end(), "Unregistered calendar: ", name);
    return found->second;
}
}  // namespace

//-----------------------------------------------------------------------------
void calendar_registry::register_calendar(const std::string& name, ptr_const<calendar> value)
{
    DATETIME_CHECK(!name.empty() && name.find(',') == std::string::npos, "Invalid calendar name");
    DATETIME_CHECK(value != nullptr, "Calendar '", name, "' is null");
    std::lock_guard<std::mutex> lock(calendar_mutex());
    named_calendars().insert_or_assign(name, std::move(value));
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
    if (registered_names.find(',') == std::string::npos)
    {
        return find_registered(registered_names);
    }

    std::vector<ptr_const<calendar>> calendars;
    std::istringstream               names(registered_names);
    std::string                      name;
    while (std::getline(names, name, ','))
    {
        // find_registered rejects an empty name (",GBLO", "GBLO,,USNY").
        calendars.push_back(find_registered(name));
    }
    // getline drops a trailing empty field ("GBLO,").
    DATETIME_CHECK(
        registered_names.back() != ',', "Invalid calendar list '", registered_names, "'");
    return util::make_ptr_const<calendar_sequence>(std::move(calendars));
}

}  // namespace datetime
