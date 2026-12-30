// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_BOUNDED_H
#define DATETIME_CALENDAR_CALENDAR_BOUNDED_H

#include <vector>

#include "calendar/calendar.h"
#include "common/datetime_export.h"

namespace datetime
{

/**
 * @brief A calendar whose holidays are known from a first to a last date only.
 *
 * It answers as the calendar it wraps, and throws std::invalid_argument where
 * the answer depends on a day outside that range: an unknown holiday is not
 * taken for an open day. is_weekend() reads a rule, not holiday data, so it
 * needs no range. calendar::with_coverage builds one.
 *
 * The range applies to the calendar used on its own. A calendar_sequence or
 * calendar_union takes its members' holidays to cover every date it is asked
 * about: it does not check their ranges, and a holiday missing from a member's
 * data is an open day there.
 */
class DATETIME_VISIBILITY calendar_bounded : public calendar
{
public:
    DATETIME_API ~calendar_bounded() override;

    /**
     * @brief Covers @p holidays from @p first_date to @p last_date, both included.
     *
     * @throws std::invalid_argument if @p holidays is null, a date is invalid or
     *         @p last_date is before @p first_date.
     */
    DATETIME_API calendar_bounded(
        ptr_const<calendar> holidays, const date& first_date, const date& last_date);

    /// The calendar answering inside the range.
    DATETIME_NODISCARD const ptr_const<calendar>& holidays() const noexcept { return holidays_; }

    DATETIME_NODISCARD const date& first_date() const noexcept { return first_date_; }

    DATETIME_NODISCARD const date& last_date() const noexcept { return last_date_; }

    DATETIME_API date add_business_days(
        const date& from, int number_of_business_days) const override;

    DATETIME_API bool is_business_day(const date& date) const override;

    DATETIME_API date next_business_day(const date& date) const override;

    DATETIME_API date previous_business_day(const date& date) const override;

    DATETIME_API int number_of_business_days(
        const date& from_date, const date& to_date) const override;

    DATETIME_API std::vector<date> business_days(
        const date& from_date, const date& to_date) const override;

    DATETIME_API bool is_weekend(const date& date) const override;

    DATETIME_API bool has_weekends() const override;

    DATETIME_API bool has_holidays() const override;

private:
    calendar_bounded() = default;

    void validate() const;

    /// Throws unless @p day is in the range; an invalid date passes, to be handled as usual.
    void require_covered(const date& day) const;

    ptr_const<calendar> holidays_;
    date                first_date_;  ///< At midnight.
    date                last_date_;   ///< At midnight.
};

}  // namespace datetime
#endif  // DATETIME_CALENDAR_CALENDAR_BOUNDED_H
