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

#ifndef DATETIME_CALENDAR_CALENDAR_REGISTRY_H
#define DATETIME_CALENDAR_CALENDAR_REGISTRY_H

#include <string>

#include "calendar/calendar.h"
#include "common/datetime_export.h"

namespace datetime
{

/**
 * @brief Process-wide table of named calendars, for example "GBLO" or "USNY".
 *
 * business_day_convention::from_string ("FOLLOWING,GBLO") and the IMM rules
 * read calendars from here. Lookups are thread-safe. Calendars are stored
 * and returned as shared pointers, so a registered calendar_sequence stays a
 * sequence.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE calendar_registry
{
public:
    calendar_registry() = delete;

    /**
     * @brief Registers @p value under @p name, replacing any earlier entry.
     *
     * @throws if @p name is empty or contains a comma, or @p value is null.
     */
    DATETIME_API static void register_calendar(const std::string& name, ptr_const<calendar> value);

    /// True if a calendar is registered under @p name.
    DATETIME_NODISCARD DATETIME_API static bool is_registered(const std::string& name);

    /**
     * @brief Returns the registered calendar(s) named by @p registered_names.
     *
     * One name returns the registered calendar. A comma-separated list
     * ("GBLO,USNY") returns a calendar_sequence of the registered calendars,
     * as Strata's HolidayCalendarId "GBLO+USNY".
     *
     * @throws if the list or a name in it is empty, or a name is not registered.
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<calendar> from_string(
        const std::string& registered_names);
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_REGISTRY_H
