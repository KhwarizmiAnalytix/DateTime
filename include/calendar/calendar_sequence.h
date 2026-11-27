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

#ifndef DATETIME_CALENDAR_CALENDAR_SEQUENCE_H
#define DATETIME_CALENDAR_CALENDAR_SEQUENCE_H

#include <vector>

#include "calendar/calendar.h"
#include "common/datetime_export.h"

namespace datetime
{

/**
 * @brief A calendar over one or more calendars.
 *
 * A date is a business day only if it is a business day in every calendar of
 * the sequence, and a weekend day if it is a weekend day in any of them. This
 * is Strata's CombinedHolidayCalendar (HolidayCalendar::combinedWith,
 * "GBLO+USNY") and GS Quant's multi-calendar business-day functions.
 *
 * The calendars are not merged: every calendar function is answered by
 * querying the calendars of the sequence, which are kept as given and
 * returned by calendars(). A sequence may contain other sequences.
 * calendar_registry::from_string("GBLO,USNY") builds one from registered names.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE calendar_sequence : public calendar
{
public:
    DATETIME_API ~calendar_sequence() override;

    /**
     * @brief Builds a sequence over @p calendars.
     *
     * @throws if @p calendars is empty or holds a null pointer.
     */
    DATETIME_API explicit calendar_sequence(std::vector<ptr_const<calendar>> calendars);

    /// The calendars of the sequence, in construction order.
    DATETIME_NODISCARD const std::vector<ptr_const<calendar>>& calendars() const noexcept
    {
        return calendars_;
    }

    /// Strata HolidayCalendar::shift over the sequence; see calendar::add_business_days.
    DATETIME_API date add_business_days(
        const date& from, int number_of_business_days) const override;

    /// True if @p date is a business day in every calendar.
    DATETIME_API bool is_business_day(const date& date) const override;

    /// First date on or after @p date that is a business day in every calendar.
    DATETIME_API date next_business_day(const date& date) const override;

    /// Last date on or before @p date that is a business day in every calendar.
    DATETIME_API date previous_business_day(const date& date) const override;

    /// Business days of the sequence in [from_date, to_date); negated if reversed.
    DATETIME_API int number_of_business_days(
        const date& from_date, const date& to_date) const override;

    /// True if @p date is a weekend day in any calendar.
    DATETIME_API bool is_weekend(const date& date) const override;

    /// True if any calendar has weekends.
    DATETIME_API bool has_weekends() const noexcept override;

    /// True if any calendar has holidays.
    DATETIME_API bool has_holidays() const noexcept override;

private:
    calendar_sequence() = default;

    void validate() const;

    std::vector<ptr_const<calendar>> calendars_;
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_SEQUENCE_H
