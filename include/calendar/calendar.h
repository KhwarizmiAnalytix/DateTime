// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_H
#define DATETIME_CALENDAR_CALENDAR_H

#include <string>
#include <vector>

#include "calendar/weekend_enum.h"
#include "common/datetime_export.h"
#include "date.h"

namespace datetime
{

/**
 * @brief Holiday calendar interface: which dates are business days.
 *
 * Implementations:
 * - calendar_single (calendar/calendar_single.h): a weekend rule plus a
 *   list of holidays (Strata ImmutableHolidayCalendar);
 * - calendar_sequence (calendar/calendar_sequence.h): several calendars,
 *   a business day in all of them (Strata CombinedHolidayCalendar).
 * - calendar_union (calendar/calendar_union.h): several calendars, a
 *   business day in any of them.
 * - calendar_bounded (calendar/calendar_bounded.h): a calendar whose holidays
 *   are known over a range of dates only.
 *
 * An invalid date is propagated by every function returning a date;
 * number_of_business_days rejects it.
 *
 * A custom calendar's next_business_day must return a valid business day on or
 * after the date asked, and previous_business_day one on or before it. The
 * combined calendars throw std::invalid_argument otherwise.
 *
 * Calendars are passed as ptr_const<calendar>. Named calendars live in
 * calendar_registry (calendar/calendar_registry.h); the static functions
 * below reach it and build any calendar, so that the bindings need no other
 * calendar class.
 */
class DATETIME_VISIBILITY calendar
{
public:
    DATETIME_API virtual ~calendar();

    /**
     * @brief The calendar named by @p registered_names: single, sequence or union.
     *
     * calendar_registry::from_string: one name is the registered calendar,
     * "GBLO+USNY" a calendar_sequence (a business day in every calendar),
     * "GBLO~USNY" a calendar_union (a business day in any). '+' binds tighter
     * than '~': "GBLO+USNY~JPTO" is the union of GBLO+USNY and JPTO.
     *
     * @param registered_names Registered names, combined with '+' and '~'.
     * @throws std::invalid_argument if a name is empty or not registered.
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<calendar> from_string(
        const std::string& registered_names);

    /**
     * @brief A single calendar (calendar_single): @p weekend plus @p holidays.
     *
     * @param weekend  Weekend days.
     * @param holidays Holidays; their order does not matter.
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<calendar> from_holidays(
        weekend_enum weekend, const std::vector<date>& holidays = {});

    /**
     * @brief @p holidays, known from @p first_date to @p last_date only (calendar_bounded).
     *
     * Where an answer depends on a day outside that range, the calendar throws
     * std::invalid_argument instead of taking an unknown holiday for an open day.
     *
     * @throws std::invalid_argument if @p holidays is null, a date is invalid or
     *         @p last_date is before @p first_date.
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<calendar> with_coverage(
        ptr_const<calendar> holidays, const date& first_date, const date& last_date);

    /**
     * @brief Registers each of @p values under the name at the same place in @p names, all at
     * once: from_string() reads either every new calendar or none. Use it to reload calendars
     * that are combined.
     *
     * @throws std::invalid_argument, registering nothing, if the lists differ in length, a
     *         name is repeated, or a name or calendar is one register_calendar() rejects.
     */
    DATETIME_API static void register_calendars(
        const std::vector<std::string>& names, const std::vector<ptr_const<calendar>>& values);

    /**
     * @brief Registers @p value under @p name, so that from_string and
     * business_day_convention::from_string find it; replaces an earlier entry.
     *
     * @param name  Name of the calendar, such as "GBLO".
     * @param value The calendar.
     * @throws std::invalid_argument if @p name is empty or contains ',', '+' or '~',
     *         or @p value is null.
     */
    DATETIME_API static void register_calendar(const std::string& name, ptr_const<calendar> value);

    /// Removes the calendar registered under @p name; does nothing if there is none.
    DATETIME_API static void unregister_calendar(const std::string& name);

    /// True if a calendar is registered under @p name.
    DATETIME_NODISCARD DATETIME_API static bool is_registered(const std::string& name);

    /**
     * @brief Adds a specified number of business days to a given date.
     *
     * Same semantics as Strata's HolidayCalendar::shift and QuantLib's
     * Calendar::advance for a nonzero business-day count:
     * - n > 0: step to the next business day strictly after the current date, n times;
     * - n < 0: step to the previous business day strictly before it, |n| times;
     * - n == 0: return @p from unchanged, even if it is not a business day.
     *
     * @p from need not be a business day and is never counted. For example,
     * with a Saturday/Sunday weekend, Saturday + (-1) is the Friday before and
     * Saturday + 1 is the Monday after.
     */
    DATETIME_NODISCARD virtual date add_business_days(
        const date& from, int number_of_business_days) const = 0;

    /// True if @p date is neither a holiday nor a weekend day.
    DATETIME_NODISCARD virtual bool is_business_day(const date& date) const = 0;

    /// First business day on or after @p date.
    DATETIME_NODISCARD virtual date next_business_day(const date& date) const = 0;

    /// Last business day on or before @p date.
    DATETIME_NODISCARD virtual date previous_business_day(const date& date) const = 0;

    /**
     * @brief Counts the business days in the half-open interval [from_date, to_date).
     *
     * from_date is included and to_date excluded, as Strata's
     * HolidayCalendar::daysBetween and QuantLib's businessDaysBetween
     * defaults; this is the count BUS/252 uses. If to_date < from_date the
     * result is the negated count of [to_date, from_date) (Strata throws).
     *
     * @throws std::invalid_argument if either date is invalid.
     */
    DATETIME_NODISCARD virtual int number_of_business_days(
        const date& from_date, const date& to_date) const = 0;

    /**
     * @brief The business days of the half-open interval [from_date, to_date), in order.
     *
     * Strata's HolidayCalendar::businessDays. Each keeps the time of day of @p from_date. Empty
     * if to_date <= from_date. One call costs far less than stepping through the days with
     * add_business_days.
     *
     * @throws std::invalid_argument if either date is invalid.
     */
    DATETIME_NODISCARD DATETIME_API virtual std::vector<date> business_days(
        const date& from_date, const date& to_date) const;

    /// True if @p date falls on a weekend day.
    DATETIME_NODISCARD virtual bool is_weekend(const date& date) const = 0;

    /// True if some weekday is a weekend day.
    DATETIME_NODISCARD virtual bool has_weekends() const = 0;

    /// True if the calendar has at least one holiday.
    DATETIME_NODISCARD virtual bool has_holidays() const = 0;

    /**
     * @brief A readable name: the registered name, "GBLO+USNY" for a sequence of registered
     * calendars, "GBLO~USNY" for a union, "custom" for a calendar that is neither registered
     * nor a combination. A calendar registered under several names gives the first in
     * alphabetical order.
     */
    DATETIME_NODISCARD DATETIME_API std::string name() const;

    /// Business days in calendar year @p year.
    DATETIME_NODISCARD DATETIME_API int number_of_business_days_in_year(int year) const;

    /**
     * @brief The text from_string() reads back to this calendar; empty for any other.
     *
     * A registered calendar gives its registered name, such as "GBLO". One registered under
     * several names keeps the first for as long as that name still refers to it.
     * A combination that from_string() built gives its expression, such as "GBLO+USNY".
     * A calendar built otherwise has no text, because a calendar object has no name.
     */
    DATETIME_NODISCARD DATETIME_API const std::string& to_string() const noexcept;

protected:
    calendar()                           = default;
    calendar(const calendar&)            = default;
    calendar& operator=(const calendar&) = default;
    calendar(calendar&&)                 = default;
    calendar& operator=(calendar&&)      = default;

private:
    friend class calendar_registry;

    mutable std::string source_text_;  ///< Set by calendar_registry; see to_string().
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_H
