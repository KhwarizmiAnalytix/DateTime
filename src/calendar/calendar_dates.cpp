// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_dates.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "common/datetime_macros.h"

namespace datetime
{
calendar_dates::calendar_dates(std::vector<date> dates)
{
    DATETIME_CHECK_VALUE(dates.size() <= static_cast<std::size_t>(std::numeric_limits<int>::max()),
        "Too many calendar dates");

    // Compact in place. The prefix [0, count) contains validated, unique days.
    std::size_t count = 0;
    for (std::size_t i = 0; i < dates.size(); ++i)
    {
        DATETIME_CHECK_VALUE(!dates[i].invalid(), "Invalid event date at index {}", i);
        const date day(dates[i].to_sys_days());
        if (count != 0)
        {
            const auto& previous = dates[count - 1];
            DATETIME_CHECK_VALUE(previous <= day,
                "Event dates must be sorted in ascending order. Earlier day at index {}",
                i);
            if (previous == day)
            {
                continue;
            }
        }
        if (count != i || dates[i] != day)
        {
            dates[count] = day;
        }
        ++count;
    }
    dates.resize(count);
    dates_ = std::move(dates);
}

date calendar_dates::relative_date(const date& reference_date, int index) const
{
    DATETIME_CHECK_VALUE(!reference_date.invalid(), "Invalid reference date");
    const date day(reference_date.to_sys_days());
    const auto reference = std::lower_bound(dates_.begin(), dates_.end(), day);
    DATETIME_CHECK_VALUE(reference != dates_.end() && *reference == day,
        "Reference date {} is not in the calendar",
        day.to_string());

    const auto position = static_cast<std::int64_t>(reference - dates_.begin()) + index;
    if (position < 0 || position >= static_cast<std::int64_t>(dates_.size()))
    {
        DATETIME_THROW_INDEX(
            "Relative date index {} out of range from {} in a calendar of {} dates",
            index,
            day.to_string(),
            dates_.size());
    }
    return dates_[static_cast<std::size_t>(position)];
}
date calendar_dates::nth_event(const date& reference_date, int count) const
{
    DATETIME_CHECK_VALUE(
        !reference_date.invalid() && count != 0, "Invalid event reference or count");
    const date day(reference_date.to_sys_days());
    const auto boundary = count > 0 ? std::upper_bound(dates_.begin(), dates_.end(), day)
                                    : std::lower_bound(dates_.begin(), dates_.end(), day);
    const auto index =
        static_cast<std::int64_t>(boundary - dates_.begin()) + count - (count > 0 ? 1 : 0);
    if (index < 0 || index >= static_cast<std::int64_t>(dates_.size()))
    {
        DATETIME_THROW_INDEX("Event {} outside schedule from {}", count, day.to_string());
    }
    return dates_[static_cast<std::size_t>(index)];
}
}  // namespace datetime
