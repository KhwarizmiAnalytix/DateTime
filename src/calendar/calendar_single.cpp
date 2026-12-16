// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"

#include "calendar/calendar_single.h"

#include <algorithm>

#include "date.h"

namespace datetime
{
namespace
{
// Holidays are civil days. A query time must not miss a holiday stored at midnight.
bool earlier_calendar_day(const date& lhs, const date& rhs) noexcept
{
    return lhs.to_sys_days() < rhs.to_sys_days();
}
}  // namespace

//-----------------------------------------------------------------------------
calendar_single::~calendar_single() = default;

//-----------------------------------------------------------------------------
bool calendar_single::has_weekends() const noexcept
{
    return use_weekends_;
}

//-----------------------------------------------------------------------------
bool calendar_single::has_holidays() const noexcept
{
    return !dates_.empty();
}

//-----------------------------------------------------------------------------
calendar_single::calendar_single(weekend_enum weekend_type, const std::vector<date>& dates)
    : dates_(dates), weekend_type_(weekend_type)
{
    initialize();
}

//-----------------------------------------------------------------------------
date calendar_single::add_business_days(const date& from, int n) const
{
    // Strata HolidayCalendar::shift: each step moves to the next (n > 0) or
    // previous (n < 0) business day strictly beyond the current date; `from`
    // itself is never counted and need not be a business day. An invalid date
    // absorbs arithmetic, so stepping from one would never end: propagate it.
    if (n == 0 || from.invalid())
    {
        return from;
    }

    if (dates_.empty() && !use_weekends_)
    {
        return from + n;
    }

    const int direction = n > 0 ? 1 : -1;
    int       remaining = n * direction;
    date      current   = from;

    // Jump whole weeks, then subtract what the jumped span actually held
    // (holidays make it fewer). k weeks hold at most
    // k * number_of_business_days_per_week_ business days, so sizing k from
    // remaining - 1 always leaves at least one step for the loop below; that
    // step lands on a business day even when the span ends on a weekend.
    while (remaining > number_of_business_days_per_week_)
    {
        const int  weeks = (remaining - 1) / number_of_business_days_per_week_;
        const date next  = current + direction * 7 * weeks;

        // Business days in (current, next] going forward, [next, current) going back.
        remaining -= direction > 0 ? calendar_single::number_of_business_days(current + 1, next + 1)
                                   : calendar_single::number_of_business_days(next, current);
        current = next;
    }

    while (remaining > 0)
    {
        current += direction;
        if (calendar_single::is_business_day(current))
        {
            --remaining;
        }
    }
    return current;
}

//-----------------------------------------------------------------------------
bool calendar_single::is_business_day(const date& date) const
{
    // A bool cannot propagate an invalid date, and "business day" would be a silent wrong answer.
    DATETIME_CHECK_VALUE(!date.invalid(), "Business-day queries require a valid date");

    // First check if date is in the holiday dates list
    if (!dates_.empty() && !earlier_calendar_day(date, dates_.front()) &&
        !earlier_calendar_day(dates_.back(), date))
    {
        if (std::binary_search(dates_.begin(), dates_.end(), date, earlier_calendar_day))
        {
            return false;
        }
    }

    // Handle weekend configuration based on WeekendType
    if (use_weekends_)
    {
        return !calendar_single::is_weekend(date);
    }

    return true;
}

//-----------------------------------------------------------------------------
/** Checks if a date is a weekend according to the calendar's weekend_type configuration.
    This function properly handles all weekend types: NONE, SATURDAY, SUNDAY, and SATURDAY_SUNDAY.
 */
bool calendar_single::is_weekend(const date& date) const
{
    std::chrono::weekday day = date.weekday();

    switch (weekend_type_)
    {
    case weekend_enum::SATURDAY_SUNDAY:
        return day == std::chrono::Saturday || day == std::chrono::Sunday;
    case weekend_enum::NONE:
        return false;
    case weekend_enum::FRIDAY_SATURDAY:
        return day == std::chrono::Friday || day == std::chrono::Saturday;
    case weekend_enum::SATURDAY:
        return day == std::chrono::Saturday;
    case weekend_enum::SUNDAY:
        return day == std::chrono::Sunday;
    case weekend_enum::THURSDAY_FRIDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday;
    case weekend_enum::FRIDAY_SATURDAY_SUNDAY:
        return day == std::chrono::Sunday || day == std::chrono::Friday ||
               day == std::chrono::Saturday;
    case weekend_enum::THURSDAY_FRIDAY_SATURDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday ||
               day == std::chrono::Saturday;
    case weekend_enum::THURSDAY_FRIDAY_SUNDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday ||
               day == std::chrono::Sunday;
    case weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday ||
               day == std::chrono::Saturday || day == std::chrono::Sunday;
    default:
        DATETIME_THROW(
            "calendar_single: unsupported weekend enum value {}", static_cast<int>(weekend_type_));
    }
}

//-----------------------------------------------------------------------------
date calendar_single::next_business_day(const date& date) const
{
    if (date.invalid())
    {
        return date;
    }
    auto d = date;
    while (!calendar_single::is_business_day(d))
    {
        ++d;
    }
    return d;
}

//-----------------------------------------------------------------------------
date calendar_single::previous_business_day(const date& date) const
{
    if (date.invalid())
    {
        return date;
    }
    auto d = date;
    while (!calendar_single::is_business_day(d))
    {
        --d;
    }
    return d;
}

//-----------------------------------------------------------------------------
int calendar_single::number_of_business_days(const date& from_date, const date& to_date) const
{
    // Convention: half-open interval [from_date, to_date) — from_date included,
    // to_date excluded, as Strata HolidayCalendar::daysBetween and QuantLib
    // businessDaysBetween (includeFirst = true, includeLast = false).
    DATETIME_CHECK_VALUE(
        !from_date.invalid() && !to_date.invalid(), "Business-day counts require valid dates");
    if (from_date.to_sys_days() == to_date.to_sys_days())
    {
        return 0;
    }

    // Always compute ascending; negate for descending.
    if (from_date.to_sys_days() > to_date.to_sys_days())
    {
        return -calendar_single::number_of_business_days(to_date, from_date);
    }

    // Fast path: no holidays, no weekends — every calendar day is a business day.
    if (dates_.empty() && !use_weekends_)
    {
        return (to_date - from_date).count();
    }

    // Closed interval [a, b] = [from_date, to_date) where b = to_date - 1.
    const date a = from_date;
    const date b = to_date - 1;

    int total_days = (b - a).count() + 1;
    int count      = 0;

    if (!use_weekends_)
    {
        // No weekend rule: all calendar days count before holiday subtraction.
        count = total_days;
    }
    else
    {
        // Week-based fast path: each complete 7-day span contains exactly
        // number_of_business_days_per_week_ business days.
        int complete_weeks = total_days / 7;
        int partial        = total_days % 7;

        count = complete_weeks * number_of_business_days_per_week_;

        // Count business days in the remaining partial week starting at a.
        for (int i = 0; i < partial; ++i)
        {
            if (!calendar_single::is_weekend(a + i))
            {
                ++count;
            }
        }
    }

    // Subtract holidays in [a, b].  A holiday on a weekend day was already not counted
    // by the weekend logic, so only subtract weekday holidays.
    if (!dates_.empty())
    {
        auto lower = std::lower_bound(dates_.begin(), dates_.end(), a, earlier_calendar_day);
        auto upper = std::upper_bound(dates_.begin(), dates_.end(), b, earlier_calendar_day);
        for (auto itr = lower; itr != upper; ++itr)
        {
            if (!use_weekends_ || !calendar_single::is_weekend(*itr))
            {
                --count;
            }
        }
    }

    return count;
}

//-----------------------------------------------------------------------------
bool calendar_single::is_leap_year(int year)
{
    return date::is_leap_year(year);
};

//-----------------------------------------------------------------------------
void calendar_single::initialize()
{
    // Sort the dates if any are provided
    if (!dates_.empty())
    {
        for (date& holiday : dates_)
        {
            holiday = date{holiday.to_sys_days()};
        }
        std::sort(dates_.begin(), dates_.end());

        // Remove any duplicates
        auto last = std::unique(dates_.begin(), dates_.end());
        dates_.erase(last, dates_.end());
    }

    use_weekends_ = (weekend_type_ != weekend_enum::NONE);

    // Set the business days per week based on weekend type
    switch (weekend_type_)
    {
    case weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
        number_of_business_days_per_week_ = 3;
        break;
    case weekend_enum::FRIDAY_SATURDAY_SUNDAY:
    case weekend_enum::THURSDAY_FRIDAY_SATURDAY:
    case weekend_enum::THURSDAY_FRIDAY_SUNDAY:
        number_of_business_days_per_week_ = 4;  // 4 business days
        break;
    case weekend_enum::SATURDAY_SUNDAY:
    case weekend_enum::FRIDAY_SATURDAY:
    case weekend_enum::THURSDAY_FRIDAY:
        number_of_business_days_per_week_ = 5;  // 5 business days
        break;
    case weekend_enum::SATURDAY:
    case weekend_enum::SUNDAY:
        number_of_business_days_per_week_ = 6;  // 6 business days (either Sat or Sun is weekend)
        break;
    case weekend_enum::NONE:
        number_of_business_days_per_week_ = 7;  // 7 business days (no weekends)
        break;
    default:
        DATETIME_THROW_VALUE(
            "calendar_single: unsupported weekend enum value {}", static_cast<int>(weekend_type_));
    }

    number_of_weekend_days_ = 7 - number_of_business_days_per_week_;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar_single);
DATETIME_REGISTER_DERIVED_SERIALIZATION(calendar_single);
}  // namespace datetime
