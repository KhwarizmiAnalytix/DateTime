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

#ifndef DATETIME_CALENDAR_CALENDAR_H
#define DATETIME_CALENDAR_CALENDAR_H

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
 *
 * An invalid date is propagated by every function returning a date;
 * number_of_business_days rejects it.
 *
 * Calendars are passed as ptr_const<calendar>. Named calendars live in
 * calendar_registry (calendar/calendar_registry.h), not in this class.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE DATETIME_EXTENSIBLE calendar
{
public:
    DATETIME_API virtual ~calendar();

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

    /// True if @p date falls on a weekend day.
    DATETIME_NODISCARD virtual bool is_weekend(const date& date) const = 0;

    /// True if some weekday is a weekend day.
    DATETIME_NODISCARD virtual bool has_weekends() const noexcept = 0;

    /// True if the calendar has at least one holiday.
    DATETIME_NODISCARD virtual bool has_holidays() const noexcept = 0;

    /// Business days in calendar year @p year.
    DATETIME_NODISCARD DATETIME_API int number_of_business_days_in_year(int year) const;

protected:
    calendar()                           = default;
    calendar(const calendar&)            = default;
    calendar& operator=(const calendar&) = default;
    calendar(calendar&&)                 = default;
    calendar& operator=(calendar&&)      = default;
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_H
