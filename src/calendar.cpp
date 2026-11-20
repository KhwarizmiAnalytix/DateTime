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
#include <cstdlib>
#include <map>
#include <mutex>
#include <sstream>

#include "date.h"
#include "datetime_helper.h"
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
calendar::calendar(weekend_type_enum weekend_type, const std::vector<date>& dates)
    : dates_(dates), weekend_type_(weekend_type)
{
    initialize();
}

//-----------------------------------------------------------------------------
calendar::calendar(const ptr_const<calendar>& cal1, const ptr_const<calendar>& cal2)
{
    // Determine the most restrictive weekend type between the two calendars
    if (cal1->weekend_type_ == cal2->weekend_type_ ||
        cal2->weekend_type_ == weekend_type_enum::NONE ||
        cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY)
    {
        weekend_type_ = cal1->weekend_type_;
    }
    else if (
        cal1->weekend_type_ == weekend_type_enum::NONE ||
        cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY)
    {
        weekend_type_ = cal2->weekend_type_;
    }
    else
    {
        bool thu1 =
            (cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool fri1 =
            (cal1->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sat1 =
            (cal1->weekend_type_ == weekend_type_enum::SATURDAY ||
             cal1->weekend_type_ == weekend_type_enum::SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal1->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sun1 =
            (cal1->weekend_type_ == weekend_type_enum::SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal1->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool thu2 =
            (cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool fri2 =
            (cal2->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sat2 =
            (cal2->weekend_type_ == weekend_type_enum::SATURDAY ||
             cal2->weekend_type_ == weekend_type_enum::SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY ||
             cal2->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        bool sun2 =
            (cal2->weekend_type_ == weekend_type_enum::SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::FRIDAY_SATURDAY_SUNDAY ||
             cal2->weekend_type_ == weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY);

        // Combine weekend days - use most restrictive combination
        if ((thu1 || thu2) && (fri1 || fri2) && (sat1 || sat2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY;
        }
        else if ((thu1 || thu2) && (fri1 || fri2) && (sat1 || sat2))
        {
            weekend_type_ = weekend_type_enum::THURSDAY_FRIDAY_SATURDAY;
        }
        else if ((thu1 || thu2) && (fri1 || fri2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_type_enum::THURSDAY_FRIDAY_SUNDAY;
        }
        else if ((fri1 || fri2) && (sat1 || sat2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_type_enum::FRIDAY_SATURDAY_SUNDAY;
        }
        else if ((thu1 || thu2) && (fri1 || fri2))
        {
            weekend_type_ = weekend_type_enum::THURSDAY_FRIDAY;
        }
        else if ((fri1 || fri2) && (sat1 || sat2))
        {
            weekend_type_ = weekend_type_enum::FRIDAY_SATURDAY;
        }
        else if ((sat1 || sat2) && (sun1 || sun2))
        {
            weekend_type_ = weekend_type_enum::SATURDAY_SUNDAY;
        }
        else if (sat1 || sat2)
        {
            weekend_type_ = weekend_type_enum::SATURDAY;
        }
        else if (sun1 || sun2)
        {
            weekend_type_ = weekend_type_enum::SUNDAY;
        }
        else
        {
            weekend_type_ = weekend_type_enum::NONE;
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
date calendar::add_business_days(const date& from, int number_of_business_days) const
{
    if (dates_.empty() && !use_weekends_)
    {
        return from + number_of_business_days;
    }

    if (number_of_business_days == 0)
    {
        return from;
    }

    const auto direction = number_of_business_days > 0 ? 1 : -1;

    auto from_date = from;

    if (abs(number_of_business_days) < 7)
    {
        int actualBusinessDays = 0;

        while (actualBusinessDays < abs(number_of_business_days))
        {
            from_date += direction;
            if (is_business_day(from_date))
            {
                ++actualBusinessDays;
            }
        }
        // For the (a,b] convention: when stepping backward from a non-business day
        // the nth bday landed on is the open lower bound—go one extra step so it
        // falls inside the half-open interval (from_date, original_from].
        if (direction < 0 && !is_business_day(from))
        {
            from_date += direction;
        }
        return from_date;
    }

    auto to_date = from_date + number_of_business_days;

    if (use_weekends_)
    {
        const auto number_of_weeks = (number_of_business_days / number_of_business_days_per_week_);

        to_date = from_date + 7 * number_of_weeks;

        number_of_business_days = number_of_business_days % number_of_business_days_per_week_;
    }
    else
    {
        number_of_business_days = 0;
    }
    if (!dates_.empty())
    {
        date start = std::min(from_date, to_date);
        date end   = std::max(from_date, to_date);

        // Find the positions using binary search
        auto lower = std::upper_bound(dates_.begin(), dates_.end(), start);  // First element >= m
        auto upper = std::upper_bound(dates_.begin(), dates_.end(), end);    // First element > n
        int  weekend_to_exclude = 0;
        if (use_weekends_)
        {
            for (auto itr = lower; itr != upper; ++itr)
            {
                if (is_weekend(*itr))
                {
                    ++weekend_to_exclude;
                }
            }
        }
        number_of_business_days += direction * (std::distance(lower, upper) - weekend_to_exclude);
    }

    if (!is_business_day(to_date) && number_of_business_days == 0)
    {
        to_date = direction > 0 ? next_business_day(to_date) : previous_business_day(to_date);
        return to_date;
    }

    return add_business_days(to_date, number_of_business_days);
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
    case weekend_type_enum::SATURDAY_SUNDAY:
        return day == std::chrono::Saturday || day == std::chrono::Sunday;
    case weekend_type_enum::NONE:
        return false;
    case weekend_type_enum::FRIDAY_SATURDAY:
        return day == std::chrono::Friday || day == std::chrono::Saturday;
    case weekend_type_enum::SATURDAY:
        return day == std::chrono::Saturday;
    case weekend_type_enum::SUNDAY:
        return day == std::chrono::Sunday;
    case weekend_type_enum::THURSDAY_FRIDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday;
    case weekend_type_enum::FRIDAY_SATURDAY_SUNDAY:
        return day == std::chrono::Sunday || day == std::chrono::Friday ||
               day == std::chrono::Saturday;
    case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday ||
               day == std::chrono::Saturday;
    case weekend_type_enum::THURSDAY_FRIDAY_SUNDAY:
        return day == std::chrono::Thursday || day == std::chrono::Friday ||
               day == std::chrono::Sunday;
    case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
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
    // Convention: half-open interval (from_date, to_date] — from_date excluded, to_date included.
    // This is the standard for accrual day counts (BUS/252) and matches add_business_days.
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

    // Closed interval [a, b] = (from_date, to_date] where a = from_date + 1.
    const date a = from_date + 1;
    const date b = to_date;

    if (a > b)
    {
        return 0;
    }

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
    const date startOfYear(year - 1, 12, 31);
    const date endOfYear(year, 12, 31);

    return number_of_business_days(startOfYear, endOfYear);
};

//-----------------------------------------------------------------------------
bool calendar::is_leap_year(int year)
{
    return datetime_helper::is_leap_year(year);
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

    use_weekends_ = (weekend_type_ != weekend_type_enum::NONE);

    // Set the business days per week based on weekend type
    switch (weekend_type_)
    {
    case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
        number_of_business_days_per_week_ = 3;
        break;
    case weekend_type_enum::FRIDAY_SATURDAY_SUNDAY:
    case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY:
    case weekend_type_enum::THURSDAY_FRIDAY_SUNDAY:
        number_of_business_days_per_week_ = 4;  // 4 business days
        break;
    case weekend_type_enum::SATURDAY_SUNDAY:
    case weekend_type_enum::FRIDAY_SATURDAY:
    case weekend_type_enum::THURSDAY_FRIDAY:
        number_of_business_days_per_week_ = 5;  // 5 business days
        break;
    case weekend_type_enum::SATURDAY:
    case weekend_type_enum::SUNDAY:
        number_of_business_days_per_week_ = 6;  // 6 business days (either Sat or Sun is weekend)
        break;
    case weekend_type_enum::NONE:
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
