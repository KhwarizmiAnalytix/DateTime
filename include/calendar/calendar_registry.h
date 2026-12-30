// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_REGISTRY_H
#define DATETIME_CALENDAR_CALENDAR_REGISTRY_H

#include <string>
#include <vector>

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
 *
 * Process-wide also when DateTime is a static library linked into several
 * modules (Python extensions, Excel add-ins, Java native libraries): they share
 * the registry of the first copy that used it, so a calendar registered through
 * one module is found through the others. A copy of another version of this
 * table, or a system without shared memory, keeps its own.
 */
class DATETIME_VISIBILITY calendar_registry
{
public:
    calendar_registry() = delete;

    /**
     * @brief Registers @p value under @p name, replacing any earlier entry.
     *
     * @throws if @p name is empty or contains ',', '+' or '~', or @p value is null.
     */
    DATETIME_API static void register_calendar(const std::string& name, ptr_const<calendar> value);

    /// calendar::register_calendars: registers several calendars at once, or none.
    DATETIME_API static void register_calendars(
        const std::vector<std::string>& names, const std::vector<ptr_const<calendar>>& values);

    /**
     * @brief Removes the calendar registered under @p name; does nothing if there is none.
     *
     * Objects that already hold the calendar keep it.
     */
    DATETIME_API static void unregister_calendar(const std::string& name);

    /// True if a calendar is registered under @p name.
    DATETIME_NODISCARD DATETIME_API static bool is_registered(const std::string& name);

    /// The first name (in alphabetical order) under which @p value is registered, or "" if none.
    DATETIME_NODISCARD DATETIME_API static std::string name_of(const calendar& value);

    /**
     * @brief Returns the registered calendar(s) named by @p registered_names.
     *
     * One name returns the registered calendar. Names combine with:
     * - '+': "GBLO+USNY" returns a calendar_sequence, a business day in every
     *   calendar, as Strata's HolidayCalendarId "GBLO+USNY";
     * - '~': "GBLO~USNY" returns a calendar_union, a business day in any
     *   calendar, as Strata's HolidayCalendarId "GBLO~USNY".
     *
     * '+' binds tighter than '~': "GBLO+USNY~JPTO" is the union of the
     * sequence GBLO+USNY and JPTO. Spaces around names are ignored. The names of
     * one expression are read together, never half before and half after a
     * register_calendars() call.
     *
     * @throws if the expression or a name in it is empty, or a name is not
     * registered.
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<calendar> from_string(
        const std::string& registered_names);

private:
    /// Gives @p value the text calendar::to_string() returns, unless it has one still valid.
    static void keep_text(const std::string& name, const calendar& value);
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_REGISTRY_H
