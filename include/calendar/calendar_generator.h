// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_GENERATOR_H
#define DATETIME_CALENDAR_CALENDAR_GENERATOR_H

#include <functional>
#include <string>
#include <vector>

#include "calendar/calendar_single.h"
#include "common/datetime_export.h"
#include "date.h"

namespace datetime
{
/// Parses a holiday script once and expands it into dates for calendar_single.
class DATETIME_VISIBILITY DATETIME_EXPOSE calendar_generator
{
public:
    /**
     * @brief One rule per line, case insensitive. A # starts a comment.
     *
     * Annual rules: FIXED MM-DD, NTH n weekday month, LAST weekday month,
     * EASTER [offset in days]. Append FOLLOWING, PRECEDING or NEAREST to
     * substitute a free weekday when the holiday falls on a weekend.
     * DATE YYYY-MM-DD adds a closure. EXCLUDE YYYY-MM-DD removes a result.
     * @throws std::invalid_argument with a line number for a malformed rule.
     */
    DATETIME_API explicit calendar_generator(
        std::string script, weekend_enum weekend_type = weekend_enum::SATURDAY_SUNDAY);

    /**
     * @brief Sorted, unique holiday dates in the inclusive calendar years.
     * Includes substitutions from adjacent years. Ordinary weekends are omitted.
     * @throws std::invalid_argument unless 1 <= start_year <= end_year <= 9999.
     */
    DATETIME_NODISCARD DATETIME_API std::vector<date> generate(int start_year, int end_year) const;

private:
    enum class observance : int
    {
        NONE,
        FOLLOWING,
        PRECEDING,
        NEAREST
    };

    struct rule
    {
        std::function<date(int)> in_year_;
        observance               observe_;
    };

    calendar_single   weekends_;
    std::vector<rule> rules_;
    std::vector<date> additions_;
    std::vector<date> exclusions_;
};
}  // namespace datetime

#endif  // DATETIME_CALENDAR_CALENDAR_GENERATOR_H
