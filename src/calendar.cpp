#include "common/datetime_macros.h"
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

#include "calendar.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <sstream>

#include "date.h"
#include "tenor.h"

namespace datetime
{
namespace
{
std::map<std::string, calendar>& named_calendars()
{
    static std::map<std::string, calendar> values;
    return values;
}
std::mutex& calendar_mutex()
{
    static std::mutex value;
    return value;
}
}

void calendar::register_calendar(const std::string& name, const calendar& value)
{
    DATETIME_CHECK(!name.empty() && name.find(',') == std::string::npos, "Invalid calendar name");
    std::lock_guard<std::mutex> lock(calendar_mutex());
    named_calendars().insert_or_assign(name, value);
}

bool calendar::is_registered(const std::string& name)
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    return named_calendars().find(name) != named_calendars().end();
}

calendar::calendar(const std::string& registered_names) : calendar()
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    std::istringstream names(registered_names);
    std::string name;
    bool first = true;
    while (std::getline(names, name, ','))
    {
        auto found = named_calendars().find(name);
        DATETIME_CHECK(found != named_calendars().end(), "Unregistered calendar: ", name);
        if (first) { *this = found->second; first = false; }
        else { *this = calendar(::datetime::util::make_ptr_const<calendar>(*this), ::datetime::util::make_ptr_const<calendar>(found->second)); }
    }
    DATETIME_CHECK(!first, "Calendar name is empty");
}
//-----------------------------------------------------------------------------
calendar::calendar(weekend_enum weekend_type, const std::vector<date>& dates)
    : dates_(dates), weekend_type_(weekend_type)
{
    initialize();
}

//-----------------------------------------------------------------------------
calendar::calendar(const ptr_const<calendar>& cal1, const ptr_const<calendar>& cal2)
{
    // Determine the most restrictive weekend type between the two calendars
    if (cal1->weekend_type_ == cal2->weekend_type_ ||
        cal2->weekend_type_ == weekend_enum::NONE ||
        cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY)
    {
        weekend_type_ = cal1->weekend_type_;
    }
    else if (
        cal1->weekend_type_ == weekend_enum::NONE ||
        cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY)
    {
        weekend_type_ = cal2->weekend_type_;
    }
    else
    {
        bool thu1 =
            (cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool fri1 =
            (cal1->weekend_type_ == weekend_enum::FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sat1 =
            (cal1->weekend_type_ == weekend_enum::SATURDAY ||
             cal1->weekend_type_ == weekend_enum::SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sun1 =
            (cal1->weekend_type_ == weekend_enum::SUNDAY ||
             cal1->weekend_type_ == weekend_enum::SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool thu2 =
            (cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool fri2 =
            (cal2->weekend_type_ == weekend_enum::FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sat2 =
            (cal2->weekend_type_ == weekend_enum::SATURDAY ||
             cal2->weekend_type_ == weekend_enum::SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sun2 =
            (cal2->weekend_type_ == weekend_enum::SUNDAY ||
             cal2->weekend_type_ == weekend_enum::SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        // Combine weekend days - use most restrictive combination
        if ((thu1 || thu2) && (fri1 || fri2) && (sat1 || sat2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY;
        }
        else if ((thu1 || thu2) && (fri1 || fri2) && (sat1 || sat2))
        {
            weekend_type_ = weekend_enum::THURSDAY_FRIDAY_SATURDAY;
        }
        else if ((thu1 || thu2) && (fri1 || fri2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_enum::THURSDAY_FRIDAY_SUNDAY;
        }
        else if ((fri1 || fri2) && (sat1 || sat2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_enum::FRIDAY_SATURDAY_SUNDAY;
        }
        else if ((thu1 || thu2) && (fri1 || fri2))
        {
            weekend_type_ = weekend_enum::THURSDAY_FRIDAY;
        }
        else if ((fri1 || fri2) && (sat1 || sat2))
        {
            weekend_type_ = weekend_enum::FRIDAY_SATURDAY;
        }
        else if ((sat1 || sat2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_enum::SATURDAY_SUNDAY;
        }
        else if (sat1 || sat2)
        {
            weekend_type_ = weekend_enum::SATURDAY;
        }
        else if (sun1 || sun2)
        {
            weekend_type_ = weekend_enum::SUNDAY;
        }
        else
        {
            weekend_type_ = weekend_enum::NONE;
        }
    }

    // Combine dates from both calendars
    dates_ = cal1->dates_;

    // Add unique dates from cal2 that aren't already in dates_
    for (const auto& date : cal2->dates_)
    {
        if (std::find(dates_.begin(), dates_.end(), date) == std::end(dates_))
        {
            dates_.push_back(date);
        }
    }

    initialize();
}

//-----------------------------------------------------------------------------
date calendar::add_business_days(const date& from, int n) const
{
    // Strata HolidayCalendar::shift: each step moves to the next (n > 0) or
    // previous (n < 0) business day strictly beyond the current date; `from`
    // itself is never counted and need not be a business day.
    if (n == 0)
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
        remaining -= direction > 0 ? number_of_business_days(current + 1, next + 1)
                                   : number_of_business_days(next, current);
        current = next;
    }

    while (remaining > 0)
    {
        current += direction;
        if (is_business_day(current))
        {
            --remaining;
        }
    }
    return current;
}

//-----------------------------------------------------------------------------
bool calendar::is_business_day(const date& date) const
{
    // First check if date is in the holiday dates list
    if (!dates_.empty() && date <= dates_.back() && date >= dates_.front())
    {
        if (std::find(dates_.begin(), dates_.end(), date) != dates_.end())
        {
            return false;
        }
    }

    // Handle weekend configuration based on WeekendType
    if (use_weekends_)
    {
        return !is_weekend(date);
    }

    return true;
}

//-----------------------------------------------------------------------------
/** Checks if a date is a weekend according to the calendar's weekend_type configuration.
    This function properly handles all weekend types: NONE, SATURDAY, SUNDAY, and SATURDAY_SUNDAY. */
bool calendar::is_weekend(const date& date) const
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
        DATETIME_THROW("error");
    }
}

//-----------------------------------------------------------------------------
date calendar::next_business_day(const date& date) const
{
    auto d = date;
    while (!is_business_day(d))
    {
        ++d;
    }
    return d;
}

//-----------------------------------------------------------------------------
date calendar::previous_business_day(const date& date) const
{
    auto d = date;
    while (!is_business_day(d))
    {
        --d;
    }
    return d;
}

//-----------------------------------------------------------------------------
int calendar::number_of_business_days(const date& from_date, const date& to_date) const
{
    // Convention: half-open interval [from_date, to_date) — from_date included,
    // to_date excluded, as Strata HolidayCalendar::daysBetween and QuantLib
    // businessDaysBetween (includeFirst = true, includeLast = false).
    if (from_date == to_date)
    {
        return 0;
    }

    // Always compute ascending; negate for descending.
    if (from_date > to_date)
    {
        return -number_of_business_days(to_date, from_date);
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
            if (!is_weekend(a + i))
            {
                ++count;
            }
        }
    }

    // Subtract holidays in [a, b].  A holiday on a weekend day was already not counted
    // by the weekend logic, so only subtract weekday holidays.
    if (!dates_.empty())
    {
        auto lower = std::lower_bound(dates_.begin(), dates_.end(), a);
        auto upper = std::upper_bound(dates_.begin(), dates_.end(), b);
        for (auto itr = lower; itr != upper; ++itr)
        {
            if (!use_weekends_ || !is_weekend(*itr))
            {
                --count;
            }
        }
    }

    return count;
}

//-----------------------------------------------------------------------------
int calendar::number_of_business_days_in_year(int year) const
{
    return number_of_business_days(date(year, 1, 1), date(year + 1, 1, 1));
};

//-----------------------------------------------------------------------------
bool calendar::is_leap_year(int year)
{
    return date::is_leap_year(year);
};

//-----------------------------------------------------------------------------
void calendar::initialize()
{
    // Sort the dates if any are provided
    if (!dates_.empty())
    {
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
        DATETIME_THROW("error");
    }

    number_of_weekend_days_ = 7 - number_of_business_days_per_week_;
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar);
}  // namespace datetime
