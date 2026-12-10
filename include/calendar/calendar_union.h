// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_UNION_H
#define DATETIME_CALENDAR_CALENDAR_UNION_H

#include <vector>

#include "calendar/calendar.h"
#include "common/datetime_export.h"

namespace datetime
{

/**
 * @brief The union of one or more calendars.
 *
 * A date is a business day if it is a business day in at least one calendar
 * of the union, and a weekend day only if it is a weekend day in every one of
 * them. This is the opposite of calendar_sequence, where a date must be a
 * business day in every calendar.
 *
 * The calendars are not merged: every calendar function is answered by
 * querying the calendars of the union, which are kept as given and returned
 * by calendars(). A union may contain sequences and other unions.
 * calendar_registry::from_string("GBLO~USNY") builds one from registered names.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE calendar_union : public calendar
{
public:
    DATETIME_API ~calendar_union() override;

    /**
     * @brief Builds a union over @p calendars.
     *
     * @throws if @p calendars is empty or holds a null pointer.
     */
    DATETIME_API explicit calendar_union(std::vector<ptr_const<calendar>> calendars);

    /// The calendars of the union, in construction order.
    DATETIME_NODISCARD const std::vector<ptr_const<calendar>>& calendars() const noexcept
    {
        return calendars_;
    }

    /// Strata HolidayCalendar::shift over the union; see calendar::add_business_days.
    DATETIME_API date add_business_days(
        const date& from, int number_of_business_days) const override;

    /// True if @p date is a business day in at least one calendar.
    DATETIME_API bool is_business_day(const date& date) const override;

    /// First date on or after @p date that is a business day in some calendar.
    DATETIME_API date next_business_day(const date& date) const override;

    /// Last date on or before @p date that is a business day in some calendar.
    DATETIME_API date previous_business_day(const date& date) const override;

    /// Business days of the union in [from_date, to_date); negated if reversed.
    DATETIME_API int number_of_business_days(
        const date& from_date, const date& to_date) const override;

    /// True if @p date is a weekend day in every calendar.
    DATETIME_API bool is_weekend(const date& date) const override;

    /// True if some weekday is a weekend day in every calendar.
    DATETIME_API bool has_weekends() const noexcept override;

    /**
     * @brief True if the union may have a holiday.
     *
     * True when every calendar has holidays or weekends and at least one has
     * holidays. This is necessary for the union to have a holiday, not
     * sufficient: it is also true when the calendars' days off never coincide.
     */
    DATETIME_API bool has_holidays() const noexcept override;

private:
    calendar_union() = default;

    void validate() const;

    std::vector<ptr_const<calendar>> calendars_;
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_UNION_H
