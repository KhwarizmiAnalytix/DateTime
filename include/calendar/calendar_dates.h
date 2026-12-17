// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_DATES_H
#define DATETIME_CALENDAR_CALENDAR_DATES_H

#include <vector>

#include "common/datetime_export.h"
#include "date.h"

namespace datetime
{
/**
 * @brief Explicit event dates indexed relative to any date in the sequence.
 *
 * Examples include policy decisions, auctions and expiries. All listed
 * calendar days count, including weekends and holidays.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE calendar_dates
{
public:
    /**
     * @brief Checks date order and keeps one entry per civil day.
     * @param dates Valid event dates in ascending calendar-day order. An empty list is
     * allowed. Pass std::move(dates) to transfer the vector's storage.
     * @throws std::invalid_argument for invalid dates, unsorted input or an oversized list.
     */
    DATETIME_API explicit calendar_dates(std::vector<date> dates);

    /**
     * @brief Shifts from a listed event by a signed number of events.
     * @param reference_date An existing event date. Time of day is ignored.
     * @param index Zero selects the reference itself, 1 the next event and -1 the previous.
     * @throws std::invalid_argument if the reference date is invalid or absent.
     * @throws std::out_of_range if the shift leaves the sequence.
     */
    DATETIME_NODISCARD DATETIME_API date relative_date(const date& reference_date, int index) const;

    /// Signed nonzero count, strictly after or before any reference day.
    DATETIME_NODISCARD DATETIME_API date nth_event(const date& reference_date, int count) const;

private:
    std::vector<date> dates_;  ///< Valid, strictly increasing civil days at midnight.
};
}  // namespace datetime

#endif  // DATETIME_CALENDAR_CALENDAR_DATES_H
