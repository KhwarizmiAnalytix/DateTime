/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#include "date/holiday_generators.h"

#include <algorithm>
#include <stdexcept>

#include "date/calendar.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/datetime_helper.h"
#include "date/year_month_day.h"

namespace quarisma
{
// Utility functions
namespace
{
// Function to adjust weekend holidays based on the traditional rules
// (Saturday holidays observed on Friday, Sunday holidays observed on Monday)
datetime weekend_adjust(const datetime& date)
{
    auto day = date.week_day();
    if (day == week_day_enum::SATURDAY)
    {
        return date - 1;  // Friday
    }
    else if (day == week_day_enum::SUNDAY)
    {
        return date + 1;  // Monday
    }
    return date;
}

// Helper to add years to a date while keeping month and day the same
datetime add_years(const datetime& date, int years_to_add)
{
    // This is a simplification - a proper implementation would handle
    // month/day validation (e.g., Feb 29 in non-leap years)
    return date + (years_to_add * 365);
}

// Helper to determine lunar new year (Chinese New Year)
// This is a simplified approximation for years 1901-2100
datetime lunar_new_year(int year)
{
    // New moon dates of the 1st lunar month for years 2000-2050
    // This is an approximation - for precise dates, use astronomical calculations
    static const std::map<int, std::pair<int, int>> lunar_dates = {
        {2020, {1, 25}}, {2021, {2, 12}}, {2022, {2, 1}},  {2023, {1, 22}}, {2024, {2, 10}},
        {2025, {1, 29}}, {2026, {2, 17}}, {2027, {2, 6}},  {2028, {1, 26}}, {2029, {2, 13}},
        {2030, {2, 3}},  {2031, {1, 23}}, {2032, {2, 11}}, {2033, {1, 31}}, {2034, {2, 19}},
        {2035, {2, 8}},  {2036, {1, 28}}, {2037, {2, 15}}, {2038, {2, 4}},  {2039, {1, 24}},
        {2040, {2, 12}}, {2041, {2, 1}},  {2042, {1, 22}}, {2043, {2, 10}}, {2044, {1, 30}},
        {2045, {2, 17}}, {2046, {2, 6}},  {2047, {1, 26}}, {2048, {2, 14}}, {2049, {2, 2}},
        {2050, {1, 23}}};

    auto it = lunar_dates.find(year);
    if (it != lunar_dates.end())
    {
        return year_month_day(year, it->second.first, it->second.second);
    }

    // Fallback calculation (approximate) for years not in the table
    // This is less accurate but provides a reasonable estimate
    int offset      = (year - 2000) % 19;
    int term_offset = offset * 0.08422 + 0.15;
    int day         = 12 + offset * 11 / 30 + term_offset;
    int month       = 2;

    if (day > 31)
    {
        day -= 31;
        month = 2;
    }
    else if (day <= 0)
    {
        day += 31;
        month = 1;
    }

    return year_month_day(year, month, std::min(day, 29));
}

// Helper to determine Diwali date (Indian festival)
// This is a simplified approximation
datetime diwali(int year)
{
    // Diwali typically falls in October or November
    // This is a rough approximation since it's based on a lunar calendar
    // Exact dates require complex astronomical calculations
    static const std::map<int, std::pair<int, int>> diwali_dates = {
        {2020, {11, 14}},
        {2021, {11, 4}},
        {2022, {10, 24}},
        {2023, {11, 12}},
        {2024, {11, 1}},
        {2025, {10, 21}},
        {2026, {11, 8}},
        {2027, {10, 29}},
        {2028, {10, 17}},
        {2029, {11, 5}},
        {2030, {10, 27}}};

    auto it = diwali_dates.find(year);
    if (it != diwali_dates.end())
    {
        return year_month_day(year, it->second.first, it->second.second);
    }

    // Fallback for years not in the table - very approximate
    // In practice, use a proper astronomical calculation or almanac
    return year_month_day(year, 11, 1);
}

// Helper to determine Vesak day (Buddhist holiday)
// This is a simplified approximation
datetime vesak_day(int year)
{
    // Vesak day typically falls in May or June
    // This is a rough approximation since it's based on a lunar calendar
    // Different countries may observe it on different days
    static const std::map<int, std::pair<int, int>> vesak_dates = {
        {2020, {5, 7}},
        {2021, {5, 26}},
        {2022, {5, 15}},
        {2023, {6, 2}},
        {2024, {5, 22}},
        {2025, {5, 12}},
        {2026, {6, 1}},
        {2027, {5, 21}},
        {2028, {5, 9}},
        {2029, {5, 28}},
        {2030, {5, 17}}};

    auto it = vesak_dates.find(year);
    if (it != vesak_dates.end())
    {
        return year_month_day(year, it->second.first, it->second.second);
    }

    // Fallback for years not in the table - very approximate
    // In practice, use a proper astronomical calculation or almanac
    return year_month_day(year, 5, 15);
}

// Helper to determine Eid al-Fitr (end of Ramadan)
// This is a simplified approximation
datetime eid_al_fitr(int year)
{
    // Eid al-Fitr moves backward approx 10-11 days each year
    // This is a rough approximation since it's based on lunar observation
    static const std::map<int, std::pair<int, int>> eid_dates = {
        {2020, {5, 24}},
        {2021, {5, 13}},
        {2022, {5, 2}},
        {2023, {4, 21}},
        {2024, {4, 10}},
        {2025, {3, 30}},
        {2026, {3, 20}},
        {2027, {3, 9}},
        {2028, {2, 27}},
        {2029, {2, 15}},
        {2030, {2, 5}}};

    auto it = eid_dates.find(year);
    if (it != eid_dates.end())
    {
        return year_month_day(year, it->second.first, it->second.second);
    }

    // Fallback for years not in the table - very approximate
    // In practice, should use proper Islamic calendar calculations
    int      approx_days = (year - 2020) * -10.5;
    datetime base        = year_month_day(2020, 5, 24);
    return base + approx_days;
}

datetime easter_sunday(int year)
{
    // Butcher's algorithm to calculate Easter Sunday
    int a     = year % 19;
    int b     = year / 100;
    int c     = year % 100;
    int d     = b / 4;
    int e     = b % 4;
    int f     = (b + 8) / 25;
    int g     = (b - f + 1) / 3;
    int h     = (19 * a + b - d - g + 15) % 30;
    int i     = c / 4;
    int k     = c % 4;
    int l     = (32 + 2 * e + 2 * i - h - k) % 7;
    int m     = (a + 11 * h + 22 * l) / 451;
    int month = (h + l - 7 * m + 114) / 31;
    int day   = ((h + l - 7 * m + 114) % 31) + 1;

    return year_month_day(year, month, day);
}

datetime nth_weekday(int nth, week_day_enum day_of_week, int month, int year)
{
    if (nth == 0)
        throw std::invalid_argument("nth cannot be zero");

    // First day of the month
    datetime first_day = year_month_day(year, month, 1);

    // Find the first occurrence of day_of_week
    week_day_enum first_day_of_week = first_day.week_day();
    int           diff = static_cast<int>(day_of_week) - static_cast<int>(first_day_of_week);
    if (diff < 0)
        diff += 7;

    datetime first_occurrence = first_day + diff;

    if (nth > 0)
    {
        // Find the nth occurrence
        return first_occurrence + (nth - 1) * 7;
    }
    else
    {
        // Calculate last occurrence by finding the first occurrence in the next month
        // and working backwards
        int days_in_month[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
        {
            days_in_month[2] = 29;  // Leap year
        }

        int      last_day          = days_in_month[month];
        datetime last_day_of_month = year_month_day(year, month, last_day);

        int offset =
            (static_cast<int>(last_day_of_month.week_day()) - static_cast<int>(day_of_week) + 7) %
            7;
        datetime last_occurrence = last_day_of_month - offset;

        // Go back |nth| - 1 weeks to find the desired occurrence
        return last_occurrence + (nth + 1) * 7;  // nth is negative
    }
}
}  // anonymous namespace

class holiday_generators_helper
{
public:
    static std::vector<datetime> newyork_stock_exchange_holidays(
        int year, bool include_good_friday = true)
    {
        std::vector<datetime> holidays;

        // New Year's Day (January 1)
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Special NYC closures for various events

        // President Carter's Funeral
        if (year == 2025)
        {
            holidays.emplace_back(year_month_day{2025, 1, 9});
        }

        // President Bush's Funeral
        if (year == 2018)
        {
            holidays.emplace_back(year_month_day{2018, 12, 5});
        }

        // Hurricane Sandy
        if (year == 2012)
        {
            holidays.emplace_back(year_month_day{2012, 10, 29});
            holidays.emplace_back(year_month_day{2012, 10, 30});
        }

        // President Ford's funeral
        if (year == 2007)
        {
            holidays.emplace_back(year_month_day{2007, 1, 2});
        }

        // President Reagan's funeral
        if (year == 2004)
        {
            holidays.emplace_back(year_month_day{2004, 6, 11});
        }

        // September 11-14, 2001
        if (year == 2001)
        {
            holidays.emplace_back(year_month_day{2001, 9, 11});
            holidays.emplace_back(year_month_day{2001, 9, 12});
            holidays.emplace_back(year_month_day{2001, 9, 13});
            holidays.emplace_back(year_month_day{2001, 9, 14});
        }

        // President Nixon's funeral
        if (year == 1994)
        {
            holidays.emplace_back(year_month_day{1994, 4, 27});
        }

        // Hurricane Gloria
        if (year == 1985)
        {
            holidays.emplace_back(year_month_day{1985, 9, 27});
        }

        // 1977 Blackout
        if (year == 1977)
        {
            holidays.emplace_back(year_month_day{1977, 7, 14});
        }

        // Funeral of former President Lyndon B. Johnson
        if (year == 1973)
        {
            holidays.emplace_back(year_month_day{1973, 1, 25});
        }

        // Funeral of former President Harry S. Truman
        if (year == 1972)
        {
            holidays.emplace_back(year_month_day{1972, 12, 28});
        }

        // National Day of Participation for the lunar exploration
        if (year == 1969)
        {
            holidays.emplace_back(year_month_day{1969, 7, 21});

            // Funeral of former President Eisenhower
            holidays.emplace_back(year_month_day{1969, 3, 31});

            // Closed all day - heavy snow
            holidays.emplace_back(year_month_day{1969, 2, 10});
        }

        // 1968 special events
        if (year == 1968)
        {
            // Day after Independence Day
            holidays.emplace_back(year_month_day{1968, 7, 5});

            // Day of mourning for Martin Luther King Jr.
            holidays.emplace_back(year_month_day{1968, 4, 9});

            // Four day week (closed on Wednesdays) - Paperwork Crisis
            // June 12-Dec. 31, 1968 - Wednesdays were holidays
            for (int m = 6; m <= 12; m++)
            {
                int daysInMonth =
                    datetime_helper::month_length(m, datetime_helper::is_leap_year(1968));
                int startDay = (m == 6) ? 12 : 1;

                for (int d = startDay; d <= daysInMonth; d++)
                {
                    datetime dt = year_month_day(1968, m, d);
                    if (dt.week_day() == week_day_enum::WEDNESDAY)
                    {
                        holidays.emplace_back(year_month_day{1968, m, d});
                    }
                }
            }
        }

        // Funeral of President Kennedy
        if (year == 1963)
        {
            holidays.emplace_back(year_month_day{1963, 11, 25});
        }

        // Day before Decoration Day
        if (year == 1961)
        {
            holidays.emplace_back(year_month_day{1961, 5, 29});
        }

        // Day after Christmas
        if (year == 1958)
        {
            holidays.emplace_back(year_month_day{1958, 12, 26});
        }

        // Christmas Eve in specific years
        if (year == 1954 || year == 1956 || year == 1965)
        {
            holidays.emplace_back(year_month_day{year, 12, 24});
        }

        // Martin Luther King Jr. Day (third Monday in January)
        holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 1, year));

        // Presidents Day (third Monday in February)
        holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 2, year));

        // Good Friday (if requested - not a federal holiday but observed in financial markets)
        if (include_good_friday)
        {
            datetime easter = easter_sunday(year);
            holidays.push_back(easter - 2);
        }

        // Memorial Day (last Monday in May)
        holidays.push_back(nth_weekday(-1, week_day_enum::MONDAY, 5, year));

        // Juneteenth (June 19) - added in 2021
        if (year >= 2022)
        {
            datetime juneteenth = year_month_day(year, 6, 19);
            holidays.push_back(weekend_adjust(juneteenth));
        }

        // Independence Day (July 4)
        datetime independence_day = year_month_day(year, 7, 4);
        holidays.push_back(weekend_adjust(independence_day));

        // Labor Day (first Monday in September)
        holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 9, year));

        // Thanksgiving Day (fourth Thursday in November)
        holidays.push_back(nth_weekday(4, week_day_enum::THURSDAY, 11, year));

        // Christmas (December 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        return holidays;
    }

    static std::vector<datetime> us_federal_holidays(int year, bool include_good_friday = true)
    {
        std::vector<datetime> holidays = newyork_stock_exchange_holidays(year, include_good_friday);

        if (year % 4 == 0)
        {  // Presidential election years
            datetime inauguration_day = year_month_day(year, 1, 20);
            holidays.push_back(weekend_adjust(inauguration_day));
        }

        // Columbus Day (second Monday in October)
        holidays.push_back(nth_weekday(2, week_day_enum::MONDAY, 10, year));

        // Veterans Day (November 11)
        datetime veterans_day = year_month_day(year, 11, 11);
        holidays.push_back(weekend_adjust(veterans_day));

        return holidays;
    }

    static std::vector<datetime> london_stock_exchange_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        datetime new_years = year_month_day(year, 1, 1);
        if (new_years.week_day() == week_day_enum::SATURDAY)
        {
            holidays.push_back(year_month_day(year, 1, 3));  // Monday after
        }
        else if (new_years.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 1, 2));  // Monday after
        }
        else
        {
            holidays.push_back(new_years);
        }

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Special Royal Events
        if (year == 2002)
        {
            // Golden Jubilee of Queen Elizabeth II
            holidays.push_back(year_month_day(2002, 6, 3));  // Special bank holiday
            holidays.push_back(year_month_day(2002, 6, 4));  // Spring Bank Holiday moved
        }
        else if (year == 2011)
        {
            // Royal Wedding of Prince William and Catherine Middleton
            holidays.push_back(year_month_day(2011, 4, 29));
        }
        else if (year == 2012)
        {
            // Diamond Jubilee of Queen Elizabeth II
            holidays.push_back(year_month_day(2012, 6, 4));  // Special bank holiday
            holidays.push_back(year_month_day(2012, 6, 5));  // Spring Bank Holiday moved
        }
        else if (year == 2022)
        {
            // Platinum Jubilee of Queen Elizabeth II
            holidays.push_back(year_month_day(2022, 6, 2));  // Special bank holiday
            holidays.push_back(year_month_day(2022, 6, 3));  // Spring Bank Holiday moved

            // State Funeral of Queen Elizabeth II
            holidays.push_back(year_month_day(2022, 9, 19));
        }
        else if (year == 2023)
        {
            // Coronation of King Charles III
            holidays.push_back(year_month_day(2023, 5, 8));
        }

        // Early May Bank Holiday (first Monday in May)
        // In 1995, moved to May 8 for VE day 50th anniversary
        // In 2020, moved to May 8 for VE day 75th anniversary
        if (year == 1995 || year == 2020)
        {
            holidays.push_back(year_month_day(year, 5, 8));  // VE Day Anniversary
        }
        else
        {
            // First Monday in May for regular years
            holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 5, year));
        }

        // Spring Bank Holiday (last Monday in May)
        // Skip in years with special Jubilee holidays (2002, 2012, 2022)
        if (year != 2002 && year != 2012 && year != 2022)
        {
            holidays.push_back(nth_weekday(-1, week_day_enum::MONDAY, 5, year));
        }

        // Summer Bank Holiday (last Monday in August)
        holidays.push_back(nth_weekday(-1, week_day_enum::MONDAY, 8, year));

        // Christmas Day
        datetime christmas = year_month_day(year, 12, 25);
        bool     christmas_is_weekend =
            (christmas.week_day() == week_day_enum::SATURDAY ||
             christmas.week_day() == week_day_enum::SUNDAY);
        if (christmas.week_day() == week_day_enum::SATURDAY)
        {
            holidays.push_back(year_month_day(year, 12, 27));  // Monday after
        }
        else if (christmas.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 12, 26));  // Monday after
        }
        else
        {
            holidays.push_back(christmas);
        }

        // Boxing Day
        datetime boxing_day = year_month_day(year, 12, 26);
        if (boxing_day.week_day() == week_day_enum::SATURDAY ||
            boxing_day.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 12, 28));  // Monday after
        }
        else if (christmas_is_weekend)
        {
            holidays.push_back(year_month_day(year, 12, 27));  // Tuesday after
        }
        else
        {
            holidays.push_back(boxing_day);
        }

        // Millennium Bank Holiday
        if (year == 1999)
        {
            holidays.push_back(year_month_day(1999, 12, 31));  // Millennium Eve
        }

        return holidays;
    }

    static std::vector<datetime> toronto_stock_exchange_holidays(int year)
    {
        std::vector<datetime> holidays;
        std::vector<datetime> base_holidays;

        // New Year's Day
        base_holidays.push_back(year_month_day(year, 1, 1));

        // Family Day (third Monday in February)
        // Only observed since 2008 in Ontario
        if (year >= 2008)
        {
            // Already falls on a Monday, so no weekend adjustment needed
            holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 2, year));
        }

        // Good Friday
        // Already falls on a Friday, so no weekend adjustment needed
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Victoria Day (Monday before May 25)
        // Already falls on a Monday, so no weekend adjustment needed
        datetime victoria_day = year_month_day(year, 5, 25);
        int      days_before  = (static_cast<int>(victoria_day.week_day()) + 6) % 7;
        if (days_before == 0)
        {
            days_before = 7;
        }
        holidays.push_back(victoria_day - days_before);

        // Canada Day (July 1)
        base_holidays.push_back(year_month_day(year, 7, 1));

        // Civic Holiday (first Monday in August)
        // Already falls on a Monday, so no weekend adjustment needed
        holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 8, year));

        // Labour Day (first Monday in September)
        // Already falls on a Monday, so no weekend adjustment needed
        holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 9, year));

        // Thanksgiving Day (second Monday in October)
        // Already falls on a Monday, so no weekend adjustment needed
        holidays.push_back(nth_weekday(2, week_day_enum::MONDAY, 10, year));

        // Note: Remembrance Day (November 11) is NOT observed as a holiday by the TSX

        // Christmas Day
        datetime christmas = year_month_day(year, 12, 25);
        bool     christmas_is_weekend =
            (christmas.week_day() == week_day_enum::SATURDAY ||
             christmas.week_day() == week_day_enum::SUNDAY);
        if (christmas.week_day() == week_day_enum::SATURDAY)
        {
            holidays.push_back(year_month_day(year, 12, 27));  // Monday after
        }
        else if (christmas.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 12, 26));  // Monday after
        }
        else
        {
            holidays.push_back(christmas);
        }

        // Boxing Day
        datetime boxing_day = year_month_day(year, 12, 26);
        if (boxing_day.week_day() == week_day_enum::SATURDAY ||
            boxing_day.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 12, 28));  // Monday after
        }
        else if (christmas_is_weekend)
        {
            holidays.push_back(year_month_day(year, 12, 27));  // Tuesday after
        }
        else
        {
            holidays.push_back(boxing_day);
        }

        // Apply the TSX rule: When a holiday falls on a weekend (Saturday or Sunday),
        // the exchange will be closed on the following business day
        for (const auto& holiday : base_holidays)
        {
            if (holiday.week_day() == week_day_enum::SATURDAY ||
                holiday.week_day() == week_day_enum::SUNDAY)
            {
                // Find the next business day
                datetime next_day = holiday;

                // Skip to Monday if it's a weekend
                while (next_day.week_day() == week_day_enum::SATURDAY ||
                       next_day.week_day() == week_day_enum::SUNDAY)
                {
                    next_day = next_day + 1;
                }

                // Check if the next day is already a holiday
                while (std::find(holidays.begin(), holidays.end(), next_day) != holidays.end())
                {
                    next_day = next_day + 1;  // Move to the next day
                }

                holidays.push_back(next_day);  // Add the next business day as a holiday
            }
            else
            {
                // If it's a weekday, add it directly
                holidays.push_back(holiday);
            }
        }

        return holidays;
    }

    static std::vector<datetime> canada_holidays(int year)
    {
        std::vector<datetime> holidays = toronto_stock_exchange_holidays(year);

        datetime d = year_month_day(year, 11, 11);  // Remembrance Day
        if (d.week_day() == week_day_enum::SATURDAY || d.week_day() == week_day_enum::SUNDAY)
        {
            while (std::find(holidays.begin(), holidays.end(), d) != holidays.end())
            {
                d = d + 1;  // Move to the next day
            }
        }
        holidays.emplace_back(d);

        return holidays;
    }

    static std::vector<datetime> tokyo_stock_exchange_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // January 2nd and 3rd are also holidays in Japan
        holidays.push_back(year_month_day(year, 1, 2));
        holidays.push_back(year_month_day(year, 1, 3));

        // Note: December 31 is not a holiday in Japan, but the Tokyo Stock Exchange
        // typically has a shortened trading session on this day

        // Coming of Age Day (second Monday in January from 2000)
        if (year >= 2000)
        {
            // Second Monday in January (Happy Monday system)
            holidays.push_back(nth_weekday(2, week_day_enum::MONDAY, 1, year));
        }
        else
        {
            // Fixed date of January 15th before 2000
            holidays.push_back(year_month_day(year, 1, 15));
        }

        // National Foundation Day
        holidays.push_back(year_month_day(year, 2, 11));

        // Emperor's Birthday
        if (year >= 2020)
        {
            // Emperor Naruhito's birthday
            holidays.push_back(year_month_day(year, 2, 23));
        }
        else if (year >= 1989 && year <= 2018)
        {
            // Emperor Akihito's birthday (not a holiday in 2019 due to transition)
            holidays.push_back(year_month_day(year, 12, 23));
        }

        // More accurate calculation for equinox days
        // These are approximate and should be replaced with official dates when available
        int vernal_equinox_day   = 0;
        int autumnal_equinox_day = 0;

        // Vernal Equinox Day (around March 20-21, varies)
        if (year >= 2000 && year <= 2030)
        {
            // More accurate table-based approach for specific years
            // Group years by their equinox day
            if (year == 2019 || year == 2022 || year == 2023 || year == 2027)
            {
                vernal_equinox_day = 21;
            }
            else if (
                year >= 2020 && year <= 2030 && year != 2019 && year != 2022 && year != 2023 &&
                year != 2027)
            {
                // All other years in the range 2020-2030 have equinox on the 20th
                vernal_equinox_day = 20;
            }
            else
            {
                // Fallback to formula for years outside the specific range
                const auto exact_vernal_equinox_time = 20.69115;
                const auto diff_per_year             = 0.242194;
                const auto moving_amount             = (year - 2000) * diff_per_year;
                int        number_of_leap_years =
                    (year - 2000) / 4 + (year - 2000) / 100 - (year - 2000) / 400;
                vernal_equinox_day =
                    exact_vernal_equinox_time + moving_amount - number_of_leap_years;
            }
        }
        else
        {
            // Fallback to formula for years outside the table
            const auto exact_vernal_equinox_time = 20.69115;
            const auto diff_per_year             = 0.242194;
            const auto moving_amount             = (year - 2000) * diff_per_year;
            int        number_of_leap_years =
                (year - 2000) / 4 + (year - 2000) / 100 - (year - 2000) / 400;
            vernal_equinox_day = exact_vernal_equinox_time + moving_amount - number_of_leap_years;
        }

        holidays.push_back(year_month_day(year, 3, vernal_equinox_day));

        // April 29 is a holiday in Japan
        // From 1989-2006 it was Greenery Day, from 2007 it became Showa Day
        // The date is the same, only the name changed
        holidays.push_back(year_month_day(year, 4, 29));

        // Constitution Memorial Day
        holidays.push_back(year_month_day(year, 5, 3));

        // Greenery Day (moved from April 29 to May 4 in 2007)
        if (year >= 2007)
        {
            holidays.push_back(year_month_day(year, 5, 4));
        }
        else if (year >= 1986)
        {
            // Before 2007, May 4 was a national holiday when it fell between other holidays
            // This is handled by the "between holidays" rule below
        }

        // Children's Day
        holidays.push_back(year_month_day(year, 5, 5));

        // Marine Day (third Monday in July from 2003, except for Olympic years)
        if (year == 2020)
        {
            // Special date for Tokyo Olympics
            holidays.push_back(year_month_day(2020, 7, 23));
        }
        else if (year == 2021)
        {
            // Special date for Tokyo Olympics (postponed)
            holidays.push_back(year_month_day(2021, 7, 22));
        }
        else if (year >= 2003)
        {
            holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 7, year));
        }
        else if (year >= 1996)
        {
            holidays.push_back(year_month_day(year, 7, 20));
        }

        // Mountain Day (August 11) - added in 2016, except for Olympic years
        if (year == 2020)
        {
            // Special date for Tokyo Olympics
            holidays.push_back(year_month_day(2020, 8, 10));
        }
        else if (year == 2021)
        {
            // Special date for Tokyo Olympics (postponed)
            holidays.push_back(year_month_day(2021, 8, 9));
        }
        else if (year >= 2016)
        {
            holidays.push_back(year_month_day(year, 8, 11));
        }

        // Respect for the Aged Day
        if (year >= 2003)
        {
            holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 9, year));
        }
        else if (year >= 1966)
        {
            holidays.push_back(year_month_day(year, 9, 15));
        }

        // Autumnal Equinox Day (around September 22-23, varies)
        if (year >= 2000 && year <= 2030)
        {
            // More accurate table-based approach for specific years
            // Group years by their equinox day
            if (year == 2020 || year == 2024 || year == 2028)
            {
                autumnal_equinox_day = 22;
            }
            else if (year >= 2019 && year <= 2030 && year != 2020 && year != 2024 && year != 2028)
            {
                // All other years in the range 2019-2030 have equinox on the 23rd
                autumnal_equinox_day = 23;
            }
            else
            {
                // Fallback to formula for years outside the specific range
                const auto exact_autumnal_equinox_time = 23.09;
                const auto diff_per_year               = 0.242194;
                const auto moving_amount               = (year - 2000) * diff_per_year;
                int        number_of_leap_years =
                    (year - 2000) / 4 + (year - 2000) / 100 - (year - 2000) / 400;
                autumnal_equinox_day =
                    exact_autumnal_equinox_time + moving_amount - number_of_leap_years;
            }
        }
        else
        {
            // Fallback to formula for years outside the table
            const auto exact_autumnal_equinox_time = 23.09;
            const auto diff_per_year               = 0.242194;
            const auto moving_amount               = (year - 2000) * diff_per_year;
            int        number_of_leap_years =
                (year - 2000) / 4 + (year - 2000) / 100 - (year - 2000) / 400;
            autumnal_equinox_day =
                exact_autumnal_equinox_time + moving_amount - number_of_leap_years;
        }

        holidays.push_back(year_month_day(year, 9, autumnal_equinox_day));

        // Sports Day / Health and Sports Day
        if (year == 2020)
        {
            // Special date for Tokyo Olympics
            holidays.push_back(year_month_day(2020, 7, 24));
        }
        else if (year == 2021)
        {
            // Special date for Tokyo Olympics (postponed)
            holidays.push_back(year_month_day(2021, 7, 23));
        }
        else if (year >= 2000)
        {
            holidays.push_back(nth_weekday(2, week_day_enum::MONDAY, 10, year));
        }
        else if (year >= 1966)
        {
            holidays.push_back(year_month_day(year, 10, 10));
        }

        // Culture Day
        holidays.push_back(year_month_day(year, 11, 3));

        // Labor Thanksgiving Day
        holidays.push_back(year_month_day(year, 11, 23));

        // Special holidays for imperial succession
        if (year == 2019)
        {
            // Emperor Naruhito's enthronement
            holidays.push_back(year_month_day(2019, 5, 1));    // Accession Day
            holidays.push_back(year_month_day(2019, 10, 22));  // Enthronement Ceremony
        }

        // Sort holidays chronologically
        std::sort(holidays.begin(), holidays.end());

        // Apply Japanese holiday rules

        // 1. If a holiday falls on a Sunday, the following business day becomes a holiday
        std::vector<datetime> additional_holidays;
        for (const auto& holiday : holidays)
        {
            if (holiday.week_day() == week_day_enum::SUNDAY)
            {
                // Find the next business day (which might not be Monday if Monday is already a holiday)
                datetime next_day = holiday + 1;  // Start with Monday

                // Check if the next day is already a holiday
                while (std::find(holidays.begin(), holidays.end(), next_day) != holidays.end())
                {
                    next_day = next_day + 1;  // Move to the next day
                }

                additional_holidays.push_back(next_day);  // Add the next business day as a holiday
            }
        }

        // 2. Any day that falls between holidays is also a holiday (Happy Monday system)
        for (size_t i = 0; i < holidays.size() - 1; ++i)
        {
            const datetime& current = holidays[i];
            const datetime& next    = holidays[i + 1];

            // If there's exactly one day between holidays
            if (next - current == 2)
            {
                additional_holidays.push_back(current + 1);
            }
        }

        // Add all additional holidays
        for (const auto& holiday : additional_holidays)
        {
            holidays.push_back(holiday);
        }

        holidays.push_back(year_month_day(year, 12, 31));

        return holidays;
    }

    static std::vector<datetime> ecb_target_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Labor Day (May 1)
        holidays.push_back(year_month_day(year, 5, 1));

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        // Day of Goodwill / Boxing Day
        holidays.push_back(year_month_day(year, 12, 26));

        // Special year-end holidays for specific years
        if (year == 1998 || year == 1999 || year == 2001)
        {
            // December 31st was a TARGET holiday in 1998, 1999, and 2001
            holidays.push_back(year_month_day(year, 12, 31));
        }

        return holidays;
    }

    static std::vector<datetime> australia_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Australia Day (January 26)
        datetime australia_day = year_month_day(year, 1, 26);
        holidays.push_back(weekend_adjust(australia_day));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Anzac Day (April 25)
        datetime anzac_day = year_month_day(year, 4, 25);
        holidays.push_back(anzac_day);  // No weekend adjustment typically for Anzac Day

        // Queen's/King's Birthday (second Monday in June)
        holidays.push_back(nth_weekday(2, week_day_enum::MONDAY, 6, year));

        // Labor Day (first Monday in October)
        holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 10, year));

        // Christmas Day
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        // Boxing Day
        datetime boxing_day = year_month_day(year, 12, 26);
        holidays.push_back(weekend_adjust(boxing_day));

        return holidays;
    }

    static std::vector<datetime> switzerland_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Berchtold's Day (January 2)
        holidays.push_back(year_month_day(year, 1, 2));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Labor Day (May 1)
        holidays.push_back(year_month_day(year, 5, 1));

        // Ascension Day (39 days after Easter)
        holidays.push_back(easter + 39);

        // Whit Monday (Pentecost Monday, 50 days after Easter)
        holidays.push_back(easter + 50);

        // Swiss National Day (August 1)
        holidays.push_back(year_month_day(year, 8, 1));

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        // St. Stephen's Day (December 26)
        holidays.push_back(year_month_day(year, 12, 26));

        return holidays;
    }

    static std::vector<datetime> sweden_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Epiphany (January 6)
        holidays.push_back(year_month_day(year, 1, 6));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Labor Day (May 1)
        holidays.push_back(year_month_day(year, 5, 1));

        // Ascension Day (39 days after Easter)
        holidays.push_back(easter + 39);

        // National Day (June 6)
        holidays.push_back(year_month_day(year, 6, 6));

        // Midsummer Eve (Friday between June 19-25)
        int midsummer_day = 19;
        while (year_month_day(year, 6, midsummer_day).week_day() != week_day_enum::FRIDAY)
        {
            ++midsummer_day;
        }
        holidays.push_back(year_month_day(year, 6, midsummer_day));

        // All Saints' Day (Saturday between Oct 31 and Nov 6)
        holidays.push_back(year_month_day(year, 11, 1));

        // Christmas Eve (December 24)
        holidays.push_back(year_month_day(year, 12, 24));

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        // Boxing Day
        holidays.push_back(year_month_day(year, 12, 26));

        // New Year's Eve (December 31)
        holidays.push_back(year_month_day(year, 12, 31));

        return holidays;
    }

    static std::vector<datetime> norway_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Maundy Thursday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 3);

        // Good Friday
        holidays.push_back(easter - 2);

        // Easter Sunday
        holidays.push_back(easter);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Labor Day (May 1)
        holidays.push_back(year_month_day(year, 5, 1));

        // Constitution Day (May 17)
        holidays.push_back(year_month_day(year, 5, 17));

        // Ascension Day (39 days after Easter)
        holidays.push_back(easter + 39);

        // Whit Sunday (Pentecost, 49 days after Easter)
        holidays.push_back(easter + 49);

        // Whit Monday (Pentecost Monday, 50 days after Easter)
        holidays.push_back(easter + 50);

        // Christmas Eve (December 24)
        holidays.push_back(year_month_day(year, 12, 24));

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        // Boxing Day
        holidays.push_back(year_month_day(year, 12, 26));

        // New Year's Eve (December 31)
        holidays.push_back(year_month_day(year, 12, 31));

        return holidays;
    }

    static std::vector<datetime> denmark_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Maundy Thursday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 3);

        // Good Friday
        holidays.push_back(easter - 2);

        // Easter Sunday
        holidays.push_back(easter);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Prayer Day (Store Bededag) - 4th Friday after Easter
        holidays.push_back(easter + 26);

        // Ascension Day (39 days after Easter)
        holidays.push_back(easter + 39);

        // Whit Sunday (Pentecost, 49 days after Easter)
        holidays.push_back(easter + 49);

        // Whit Monday (Pentecost Monday, 50 days after Easter)
        holidays.push_back(easter + 50);

        // Constitution Day (June 5)
        holidays.push_back(year_month_day(year, 6, 5));

        // Christmas Eve (December 24)
        holidays.push_back(year_month_day(year, 12, 24));

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        // Boxing Day
        holidays.push_back(year_month_day(year, 12, 26));

        // New Year's Eve (December 31)
        holidays.push_back(year_month_day(year, 12, 31));

        return holidays;
    }

    static std::vector<datetime> new_zealand_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day (Jan 1)
        datetime new_years          = year_month_day(year, 1, 1);
        datetime observed_new_years = weekend_adjust(new_years);
        holidays.push_back(observed_new_years);

        // Day after New Year's Day (Jan 2)
        datetime day_after_new_years = year_month_day(year, 1, 2);

        // If Jan 1 is a weekend, Jan 2 is observed on the following Tuesday
        if (new_years.week_day() == week_day_enum::SATURDAY)
        {
            holidays.push_back(year_month_day(year, 1, 3));  // Tuesday
        }
        else if (new_years.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 1, 4));  // Tuesday
        }
        else
        {
            holidays.push_back(weekend_adjust(day_after_new_years));
        }

        // Waitangi Day (Feb 6)
        datetime waitangi_day = year_month_day(year, 2, 6);
        holidays.push_back(weekend_adjust(waitangi_day));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Easter Monday
        holidays.push_back(easter + 1);

        // ANZAC Day (Apr 25)
        datetime anzac_day = year_month_day(year, 4, 25);
        holidays.push_back(weekend_adjust(anzac_day));

        // Queen's/King's Birthday (first Monday in June)
        holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 6, year));

        // Matariki (indigenous New Year, late June/early July, variable)
        // Only celebrated as a national holiday since 2022
        // Dates vary based on lunar calendar
        if (year >= 2022)
        {
            // Approximate date - would need a proper lunar calendar calculation
            // These are rough approximations
            if (year == 2022)
                holidays.push_back(year_month_day(2022, 6, 24));
            else if (year == 2023)
                holidays.push_back(year_month_day(2023, 7, 14));
            else if (year == 2024)
                holidays.push_back(year_month_day(2024, 6, 28));
            else if (year == 2025)
                holidays.push_back(year_month_day(2025, 6, 20));
            else if (year == 2026)
                holidays.push_back(year_month_day(2026, 7, 10));
            else
                holidays.push_back(year_month_day(year, 6, 28));  // Approximation for future years
        }

        // Labor Day (4th Monday in October)
        holidays.push_back(nth_weekday(4, week_day_enum::MONDAY, 10, year));

        // Christmas Day (Dec 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        // Boxing Day (Dec 26)
        datetime boxing_day = year_month_day(year, 12, 26);

        // If Christmas is on a weekend, Boxing Day is observed on the following Tuesday
        if (christmas.week_day() == week_day_enum::SATURDAY)
        {
            holidays.push_back(year_month_day(year, 12, 28));  // Tuesday after Christmas
        }
        else if (christmas.week_day() == week_day_enum::SUNDAY)
        {
            holidays.push_back(year_month_day(year, 12, 27));  // Tuesday after Christmas
        }
        else
        {
            holidays.push_back(weekend_adjust(boxing_day));
        }

        return holidays;
    }

    static std::vector<datetime> singapore_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Chinese New Year (1st & 2nd days)
        datetime cny = lunar_new_year(year);
        holidays.push_back(weekend_adjust(cny));
        holidays.push_back(weekend_adjust(cny + 1));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Labor Day (May 1)
        datetime labor_day = year_month_day(year, 5, 1);
        holidays.push_back(weekend_adjust(labor_day));

        // Vesak Day (variable, usually May-June)
        holidays.push_back(weekend_adjust(vesak_day(year)));

        // Hari Raya Puasa (End of Ramadan, variable)
        holidays.push_back(weekend_adjust(eid_al_fitr(year)));

        // National Day (August 9)
        datetime national_day = year_month_day(year, 8, 9);
        holidays.push_back(weekend_adjust(national_day));

        // Hari Raya Haji (variable, roughly 70 days after Hari Raya Puasa)
        holidays.push_back(weekend_adjust(eid_al_fitr(year) + 70));

        // Deepavali (variable, Oct-Nov)
        holidays.push_back(weekend_adjust(diwali(year)));

        // Christmas Day (December 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        return holidays;
    }

    static std::vector<datetime> hong_kong_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Chinese New Year (1st, 2nd, 3rd days)
        datetime cny = lunar_new_year(year);
        holidays.push_back(weekend_adjust(cny));
        holidays.push_back(weekend_adjust(cny + 1));
        holidays.push_back(weekend_adjust(cny + 2));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Holy Saturday
        holidays.push_back(easter - 1);

        // Easter Monday
        holidays.push_back(easter + 1);

        // Ching Ming Festival (April 4 or 5)
        holidays.push_back(year_month_day(year, 4, (year % 4 == 0) ? 4 : 5));

        // Labor Day (May 1)
        datetime labor_day = year_month_day(year, 5, 1);
        holidays.push_back(weekend_adjust(labor_day));

        // Birthday of Buddha (variable, usually May)
        holidays.push_back(weekend_adjust(vesak_day(year)));

        // Tuen Ng Festival (Dragon Boat Festival, 5th day of 5th lunar month)
        // Approximate calculation
        holidays.push_back(year_month_day(year, 6, 18));  // This is approximate

        // Hong Kong SAR Establishment Day (July 1)
        datetime establishment_day = year_month_day(year, 7, 1);
        holidays.push_back(weekend_adjust(establishment_day));

        // Mid-Autumn Festival (15th day of 8th lunar month)
        // Approximate calculation
        holidays.push_back(year_month_day(year, 9, 15));  // This is approximate

        // National Day (October 1)
        datetime national_day = year_month_day(year, 10, 1);
        holidays.push_back(weekend_adjust(national_day));

        // Chung Yeung Festival (9th day of 9th lunar month)
        // Approximate calculation
        holidays.push_back(year_month_day(year, 10, 14));  // This is approximate

        // Christmas Day (December 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        // Boxing Day (December 26)
        datetime boxing_day = year_month_day(year, 12, 26);
        holidays.push_back(weekend_adjust(boxing_day));

        return holidays;
    }

    static std::vector<datetime> brazil_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Carnival Monday and Tuesday (47 and 46 days before Easter)
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 47);  // Carnival Monday
        holidays.push_back(easter - 46);  // Carnival Tuesday (Mardi Gras)

        // Good Friday
        holidays.push_back(easter - 2);

        // Tiradentes Day (April 21)
        datetime tiradentes = year_month_day(year, 4, 21);
        holidays.push_back(weekend_adjust(tiradentes));

        // Labor Day (May 1)
        datetime labor_day = year_month_day(year, 5, 1);
        holidays.push_back(weekend_adjust(labor_day));

        // Corpus Christi (60 days after Easter)
        holidays.push_back(easter + 60);

        // Independence Day (September 7)
        datetime independence_day = year_month_day(year, 9, 7);
        holidays.push_back(weekend_adjust(independence_day));

        // Our Lady of Aparecida (October 12)
        datetime aparecida = year_month_day(year, 10, 12);
        holidays.push_back(weekend_adjust(aparecida));

        // All Souls' Day (November 2)
        datetime all_souls = year_month_day(year, 11, 2);
        holidays.push_back(weekend_adjust(all_souls));

        // Republic Proclamation Day (November 15)
        datetime republic_day = year_month_day(year, 11, 15);
        holidays.push_back(weekend_adjust(republic_day));

        // Christmas Day (December 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        return holidays;
    }

    static std::vector<datetime> russia_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Holidays (January 1-8)
        for (int day = 1; day <= 8; ++day)
        {
            holidays.push_back(year_month_day(year, 1, day));
        }

        // Defender of the Fatherland Day (February 23)
        datetime defender_day = year_month_day(year, 2, 23);
        holidays.push_back(weekend_adjust(defender_day));

        // International Women's Day (March 8)
        datetime womens_day = year_month_day(year, 3, 8);
        holidays.push_back(weekend_adjust(womens_day));

        // Spring and Labor Day (May 1)
        datetime labor_day = year_month_day(year, 5, 1);
        holidays.push_back(weekend_adjust(labor_day));

        // Victory Day (May 9)
        datetime victory_day = year_month_day(year, 5, 9);
        holidays.push_back(weekend_adjust(victory_day));

        // Russia Day (June 12)
        datetime russia_day = year_month_day(year, 6, 12);
        holidays.push_back(weekend_adjust(russia_day));

        // Unity Day (November 4)
        datetime unity_day = year_month_day(year, 11, 4);
        holidays.push_back(weekend_adjust(unity_day));

        return holidays;
    }

    static std::vector<datetime> mexico_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day (January 1)
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Constitution Day (First Monday of February)
        holidays.push_back(nth_weekday(1, week_day_enum::MONDAY, 2, year));

        // Benito Juárez's Birthday (Third Monday of March)
        holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 3, year));

        // Labor Day (May 1)
        datetime labor_day = year_month_day(year, 5, 1);
        holidays.push_back(weekend_adjust(labor_day));

        // Independence Day (September 16)
        datetime independence_day = year_month_day(year, 9, 16);
        holidays.push_back(weekend_adjust(independence_day));

        // Revolution Day (Third Monday of November)
        holidays.push_back(nth_weekday(3, week_day_enum::MONDAY, 11, year));

        // Change of Federal Government (December 1, every 6 years)
        if (year % 6 == 0)
        {
            holidays.push_back(year_month_day(year, 12, 1));
        }

        // Christmas Day (December 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        // Bank Holiday (December 12 - Our Lady of Guadalupe)
        holidays.push_back(year_month_day(year, 12, 12));

        return holidays;
    }

    static std::vector<datetime> south_africa_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day (January 1)
        datetime new_years = year_month_day(year, 1, 1);
        holidays.push_back(weekend_adjust(new_years));

        // Human Rights Day (March 21)
        datetime human_rights = year_month_day(year, 3, 21);
        holidays.push_back(weekend_adjust(human_rights));

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Family Day (Easter Monday)
        holidays.push_back(easter + 1);

        // Freedom Day (April 27)
        datetime freedom_day = year_month_day(year, 4, 27);
        holidays.push_back(weekend_adjust(freedom_day));

        // Labor Day (May 1)
        datetime labor_day = year_month_day(year, 5, 1);
        holidays.push_back(weekend_adjust(labor_day));

        // Youth Day (June 16)
        datetime youth_day = year_month_day(year, 6, 16);
        holidays.push_back(weekend_adjust(youth_day));

        // National Women's Day (August 9)
        datetime womens_day = year_month_day(year, 8, 9);
        holidays.push_back(weekend_adjust(womens_day));

        // Heritage Day (September 24)
        datetime heritage_day = year_month_day(year, 9, 24);
        holidays.push_back(weekend_adjust(heritage_day));

        // Day of Reconciliation (December 16)
        datetime reconciliation_day = year_month_day(year, 12, 16);
        holidays.push_back(weekend_adjust(reconciliation_day));

        // Christmas Day (December 25)
        datetime christmas = year_month_day(year, 12, 25);
        holidays.push_back(weekend_adjust(christmas));

        // Day of Goodwill (December 26)
        datetime goodwill = year_month_day(year, 12, 26);
        holidays.push_back(weekend_adjust(goodwill));

        return holidays;
    }

    static std::vector<datetime> turkey_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // National Sovereignty and Children's Day (April 23)
        holidays.push_back(year_month_day(year, 4, 23));

        // Labor and Solidarity Day (May 1)
        holidays.push_back(year_month_day(year, 5, 1));

        // Commemoration of Atatürk, Youth and Sports Day (May 19)
        holidays.push_back(year_month_day(year, 5, 19));

        // Democracy and National Unity Day (July 15) - added in 2017
        if (year >= 2017)
        {
            holidays.push_back(year_month_day(year, 7, 15));
        }

        // Victory Day (August 30)
        holidays.push_back(year_month_day(year, 8, 30));

        // Republic Day (October 29)
        holidays.push_back(year_month_day(year, 10, 29));

        // Ramadan Feast (variable dates based on Islamic calendar)
        // Approximate - use actual Islamic calendar calculation in production
        datetime ramadan_start = eid_al_fitr(year);
        holidays.push_back(ramadan_start);
        holidays.push_back(ramadan_start + 1);
        holidays.push_back(ramadan_start + 2);

        // Sacrifice Feast (variable dates based on Islamic calendar)
        // Approximately 70 days after Eid al-Fitr
        datetime sacrifice_start = eid_al_fitr(year) + 70;
        holidays.push_back(sacrifice_start);
        holidays.push_back(sacrifice_start + 1);
        holidays.push_back(sacrifice_start + 2);
        holidays.push_back(sacrifice_start + 3);

        return holidays;
    }

    static std::vector<datetime> south_korea_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Lunar New Year (Seollal) - 3 days
        datetime lunar_ny = lunar_new_year(year);
        holidays.push_back(lunar_ny - 1);
        holidays.push_back(lunar_ny);
        holidays.push_back(lunar_ny + 1);

        // Independence Movement Day
        holidays.push_back(year_month_day(year, 3, 1));

        // Buddha's Birthday (8th day of 4th lunar month)
        // Approximate - would need lunar calendar calculation
        holidays.push_back(year_month_day(year, 5, 8));  // Approximate date

        // Children's Day
        holidays.push_back(year_month_day(year, 5, 5));

        // Memorial Day
        holidays.push_back(year_month_day(year, 6, 6));

        // Constitution Day (before 2008, now a working day)
        if (year < 2008)
        {
            holidays.push_back(year_month_day(year, 7, 17));
        }

        // Liberation Day
        holidays.push_back(year_month_day(year, 8, 15));

        // Chuseok (Korean Thanksgiving) - 3 days
        // Approximate - would need lunar calendar calculation
        holidays.push_back(year_month_day(year, 9, 15));  // Approximate center date
        holidays.push_back(year_month_day(year, 9, 14));
        holidays.push_back(year_month_day(year, 9, 16));

        // National Foundation Day
        holidays.push_back(year_month_day(year, 10, 3));

        // Hangul Day (since 2013)
        if (year >= 2013)
        {
            holidays.push_back(year_month_day(year, 10, 9));
        }

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        return holidays;
    }

    static std::vector<datetime> indonesia_holidays(int year)
    {
        std::vector<datetime> holidays;

        // New Year's Day
        holidays.push_back(year_month_day(year, 1, 1));

        // Chinese New Year
        holidays.push_back(lunar_new_year(year));

        // Hindu Day of Silence (Nyepi) - approximate, varies
        holidays.push_back(year_month_day(year, 3, 14));  // Approximate date

        // Good Friday
        datetime easter = easter_sunday(year);
        holidays.push_back(easter - 2);

        // Labor Day
        holidays.push_back(year_month_day(year, 5, 1));

        // Ascension Day of Jesus Christ (40 days after Easter)
        holidays.push_back(easter + 39);

        // Vesak Day (Buddha's Birthday) - variable
        holidays.push_back(vesak_day(year));

        // Pancasila Day (since 2017)
        if (year >= 2017)
        {
            holidays.push_back(year_month_day(year, 6, 1));
        }

        // Eid al-Fitr (End of Ramadan) - variable, usually 2 days
        datetime eid = eid_al_fitr(year);
        holidays.push_back(eid);
        holidays.push_back(eid + 1);

        // Independence Day
        holidays.push_back(year_month_day(year, 8, 17));

        // Eid al-Adha (Feast of Sacrifice) - variable
        holidays.push_back(eid_al_fitr(year) + 70);

        // Islamic New Year - variable
        // Approximate
        holidays.push_back(eid_al_fitr(year) - 100);  // Very approximate

        // Birth of the Prophet Muhammad - variable
        // Approximate
        holidays.push_back(eid_al_fitr(year) + 100);  // Very approximate

        // Christmas Day
        holidays.push_back(year_month_day(year, 12, 25));

        return holidays;
    }

    static std::vector<datetime> saudi_arabia_holidays(int year)
    {
        std::vector<datetime> holidays;

        // Saudi National Day (September 23)
        holidays.push_back(year_month_day(year, 9, 23));

        // Founding Day (February 22) - since 2022
        if (year >= 2022)
        {
            holidays.push_back(year_month_day(year, 2, 22));
        }

        // Eid al-Fitr (End of Ramadan) - variable, usually 4 days
        datetime eid = eid_al_fitr(year);
        holidays.push_back(eid - 1);  // Day before
        holidays.push_back(eid);
        holidays.push_back(eid + 1);
        holidays.push_back(eid + 2);

        // Eid al-Adha (Feast of Sacrifice) - variable, usually 4 days
        datetime adha = eid_al_fitr(year) + 70;  // Approximately 70 days after Eid al-Fitr
        holidays.push_back(adha - 1);            // Day before
        holidays.push_back(adha);
        holidays.push_back(adha + 1);
        holidays.push_back(adha + 2);

        return holidays;
    }

    std::map<std::string, std::function<std::vector<datetime>(int)>> available_calendars()
    {
        static const std::map<std::string, std::function<std::vector<datetime>(int)>> calendars = {
            // USD calendars
            {"NYSE",  // New York Stock Exchange
             [this](int year) { return newyork_stock_exchange_holidays(year); }},
            {"FED",  // Federal Reserve holidays
             [this](int year) { return us_federal_holidays(year, false); }},

            // EUR calendars
            {"EUR",  // Financial institution code
             [this](int year) { return ecb_target_holidays(year); }},

            {"LDN", [this](int year) { return london_stock_exchange_holidays(year); }},

            // JPY calendars
            {"TOK",  // Tokyo standardized code
             [this](int year) { return tokyo_stock_exchange_holidays(year); }},

            // AUD calendars
            {"AUSY",  // Sydney standardized code
             [this](int year) { return australia_holidays(year); }},

            // CAD calendars
            {"TSE",  // Toronto Stock Exchange
             [this](int year) { return toronto_stock_exchange_holidays(year); }},

            // CHF calendars
            {"ZUR",  // Zurich standardized code
             [this](int year) { return switzerland_holidays(year); }},

            // CNY calendars
            {"CNBE",  // Beijing standardized code
             [this](int year)
             { return hong_kong_holidays(year); }},  // Using Hong Kong as approximate

            // INR calendars
            {"INMU",  // Mumbai standardized code
             [this](int year)
             { return singapore_holidays(year); }},  // Using Singapore as approximate

            // BRL calendars
            {"BRSP",  // Sao Paulo standardized code
             [this](int year) { return brazil_holidays(year); }},

            // RUB calendars
            {"RUMO",  // Moscow standardized code
             [this](int year) { return russia_holidays(year); }},

            // MXN calendars
            {"MXMC",  // Mexico City standardized code
             [this](int year) { return mexico_holidays(year); }},

            // ZAR calendars
            {"ZAJO",  // Johannesburg standardized code
             [this](int year) { return south_africa_holidays(year); }},

            // TRY calendars
            {"TRIS",  // Istanbul standardized code
             [this](int year) { return turkey_holidays(year); }},

            // KRW calendars
            {"KRSE",  // Seoul standardized code
             [this](int year) { return south_korea_holidays(year); }},

            // IDR calendars
            {"IDJA",  // Jakarta standardized code
             [this](int year) { return indonesia_holidays(year); }},

            // SAR calendars
            {"SARI",  // Riyadh standardized code
             [this](int year) { return saudi_arabia_holidays(year); }},

            // SEK calendars
            {"SEST",  // Stockholm standardized code
             [this](int year) { return sweden_holidays(year); }},

            // NOK calendars
            {"NOOS",  // Oslo standardized code
             [this](int year) { return norway_holidays(year); }},

            // DKK calendars
            {"DKCO",  // Copenhagen standardized code
             [this](int year) { return denmark_holidays(year); }},

            // NZD calendars
            {"NZWE",  // Wellington standardized code
             [this](int year) { return new_zealand_holidays(year); }},

            // SGD calendars
            {"SGSI",  // Singapore standardized code
             [this](int year) { return singapore_holidays(year); }},

            // HKD calendars
            {"HKHK",  // Hong Kong standardized code
             [this](int year) { return hong_kong_holidays(year); }}};

        return calendars;
    }
};  // class holiday_generators

// Create namespace-level function to get a list of holidays for a calendar
std::vector<datetime> holiday_generators::holidays_list(
    const std::string& calendar_name, const int& from_year, const int& to_year)
{
    static holiday_generators_helper generator;
    const auto&                      calendars = generator.available_calendars();
    auto                             it        = calendars.find(calendar_name);

    if (it == calendars.end())
    {
        throw std::invalid_argument("Unknown calendar: " + calendar_name);
    }

    std::vector<datetime> all_holidays;

    // Get holidays for each year in the range
    for (int year = from_year; year <= to_year; ++year)
    {
        // Call the holiday generator function for this calendar and year
        std::vector<datetime> holidays_for_year = it->second(year);

        // Add the holidays for this year to the overall list
        all_holidays.insert(all_holidays.end(), holidays_for_year.begin(), holidays_for_year.end());
    }

    // Sort the holidays to ensure they're in chronological order
    std::sort(all_holidays.begin(), all_holidays.end());

    // Remove any duplicates
    all_holidays.erase(std::unique(all_holidays.begin(), all_holidays.end()), all_holidays.end());

    return all_holidays;
}

// Create namespace-level function to access the holiday_generators class
ptr_const<calendar> holiday_generators::create_calendar(
    const std::string& calendar_name, const int& from_year, const int& to_year)
{
    // Get the list of holidays for this calendar
    std::vector<datetime> holidays = holidays_list(calendar_name, from_year, to_year);

    // Create a calendar with the appropriate weekend type
    weekend_type_enum weekend_type = weekend_type_enum::SATURDAY_SUNDAY;

    // Special case for Saudi Arabia which uses Friday-Saturday weekend
    if (calendar_name == "SARI")
    {
        weekend_type = weekend_type_enum::FRIDAY_SATURDAY;
    }

    // Create and return the calendar
    return util::make_ptr_const<calendar>(weekend_type, holidays);
}
}  // namespace quarisma