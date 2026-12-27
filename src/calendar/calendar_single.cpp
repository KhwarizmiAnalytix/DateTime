// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"

#include "calendar/calendar_single.h"
#include "src/date_range.h"
#include "weekend_days.h"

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
        return detail::checked_shift(from, n);  // Always open: exactly |n| days.
    }

    const int direction = n > 0 ? 1 : -1;
    auto      remaining = std::int64_t{n} * direction;
    date      current   = from;

    if (remaining > number_of_business_days_per_week_)
    {
        // The weekly pattern bounds the span from below: reject an out-of-range
        // target before iterating.
        detail::checked_shift(
            from, direction * detail::minimum_span(remaining, number_of_business_days_per_week_));
    }

    // Jump whole weeks, then subtract what the jumped span actually held
    // (holidays make it fewer). k weeks hold at most
    // k * number_of_business_days_per_week_ business days, so sizing k from
    // remaining - 1 always leaves at least one step for the loop below; that
    // step lands on a business day even when the span ends on a weekend.
    while (remaining > number_of_business_days_per_week_)
    {
        const auto weeks = (remaining - 1) / number_of_business_days_per_week_;
        const date next  = detail::checked_shift(current, std::int64_t{direction} * 7 * weeks);

        // Business days in (current, next] going forward, [next, current) going back.
        remaining -= direction > 0 ? calendar_single::number_of_business_days(current + 1, next + 1)
                                   : calendar_single::number_of_business_days(next, current);
        current = next;
    }

    // At most a week plus a run of holidays: plain steps cannot overflow, and
    // one check of the result covers the range.
    while (remaining > 0)
    {
        current += direction;
        if (!closed(current.to_sys_days()))
        {
            --remaining;
        }
    }
    return detail::debug_checked_date(current);
}

//-----------------------------------------------------------------------------
bool calendar_single::is_business_day(const date& date) const
{
    // A bool cannot propagate an invalid date, and "business day" would be a silent wrong answer.
    DATETIME_CHECK_VALUE(!date.invalid(), "Business-day queries require a valid date");

    return !closed(date.to_sys_days());
}

//-----------------------------------------------------------------------------
bool calendar_single::is_listed(date::sys_days day) const noexcept
{
    return std::binary_search(dates_.begin(), dates_.end(), date{day}, earlier_calendar_day);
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
    while (closed(d.to_sys_days()))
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
    while (closed(d.to_sys_days()))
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
std::vector<date> calendar_single::business_days(const date& from_date, const date& to_date) const
{
    DATETIME_CHECK_VALUE(
        !from_date.invalid() && !to_date.invalid(), "Business-day lists require valid dates");
    std::vector<date> days;
    const auto        end = to_date.to_sys_days();
    if (from_date.to_sys_days() >= end)
    {
        return days;
    }
    days.reserve(static_cast<std::size_t>((to_date - from_date).count()));
    for (date day = from_date; day.to_sys_days() < end; ++day)
    {
        if (!closed(day.to_sys_days()))
        {
            days.push_back(day);
        }
    }
    return days;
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
    const int per_week = detail::business_days_per_week(weekend_type_);
    if (per_week == 0)
    {
        DATETIME_THROW_VALUE(
            "calendar_single: unsupported weekend enum value {}", static_cast<int>(weekend_type_));
    }
    number_of_business_days_per_week_ = static_cast<unsigned char>(per_week);
    index_closed_days();
}

//-----------------------------------------------------------------------------
void calendar_single::index_closed_days()
{
    weekend_days_ = 0;
    const std::chrono::sys_days sunday{std::chrono::year{2023} / 1 / 1};
    for (unsigned day = 0; day < 7; ++day)
    {
        if (calendar_single::is_weekend(date{sunday + date::days{static_cast<int>(day)}}))
        {
            weekend_days_ |= std::uint64_t{1} << day;
        }
    }
    closed_days_.clear();
    search_dates_ = false;
    if (dates_.empty())
    {
        return;
    }
    const auto             first    = dates_.front().to_sys_days();
    const std::int64_t     span     = std::int64_t{(dates_.back() - dates_.front()).count()} + 1;
    constexpr std::int64_t max_span = std::int64_t{400} * 366;  // 18 KiB
    if (span > max_span)
    {
        search_dates_ = true;
        return;
    }
    first_closed_day_ = first.time_since_epoch().count();
    closed_days_.resize(static_cast<std::size_t>((span + 63) / 64));
    // The weekend repeats every 7 bits. A word holds 64 = 9 * 7 + 1 days, so each one starts a
    // weekday later than the one before.
    constexpr std::uint64_t every_week = 0x8102040810204081;
    auto                    weekday    = std::chrono::weekday{first}.c_encoding();
    for (auto& word : closed_days_)
    {
        const auto week = ((weekend_days_ >> weekday) | (weekend_days_ << (7 - weekday))) & 0x7FU;
        word            = week * every_week;
        weekday         = (weekday + 1) % 7;
    }
    for (const date& holiday : dates_)
    {
        const auto offset = static_cast<std::size_t>((holiday.to_sys_days() - first).count());
        closed_days_[offset / 64] |= std::uint64_t{1} << (offset % 64);
    }
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar_single);
DATETIME_REGISTER_DERIVED_SERIALIZATION(calendar_single);
}  // namespace datetime
