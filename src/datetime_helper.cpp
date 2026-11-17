#include "common/datetime_macros.h"
#include <span>
#include "datetime_helper.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <regex>
#include <sstream>
#include <string>

#include "common/constants.h"
#include "datetime.h"
#include "tenor.h"
#include "year_month_day.h"

namespace datetime
{
namespace
{
//-----------------------------------------------------------------------------
// Helper function to get the index of a date in a vector of dates starting from a given position.
size_t get_index(const std::vector<datetime>& dates, const datetime& date, size_t start)
{
    auto it = std::find(dates.begin() + start, dates.end(), date);  //NOLINT
    return std::distance(dates.begin(), it);
}
}  // namespace

//-----------------------------------------------------------------------------
// Adds a tenor to a given date based on the tenor unit.
datetime datetime_helper::add_tenor(const datetime& d, const tenor& t, int multiplier)
{
    //fixme: adding 29-02-xxxx year goes to 01-03-xxxy
    DATETIME_CHECK_DEBUG(!d.invalid(), "Base datetime is invalid");
    DATETIME_CHECK_DEBUG(!t.empty(), "Tenor is empty or invalid");
    DATETIME_CHECK_DEBUG(
        multiplier >= -1000 && multiplier <= 1000, "Multiplier must be between -1000 and 1000");

    const auto n = multiplier == 1 ? t.n() : multiplier * t.n();

    switch (t.unit())
    {
    case tenor_unit_enum::MONTH:
    {
        year_month_day tmp(d);
        DATETIME_CHECK_DEBUG(
            tmp.year + n / 12 >= 1900 && tmp.year + n / 12 <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        tmp.year  += n / 12;
        tmp.month += n % 12;
        // Normalize month overflow/underflow only — do NOT overflow day into next month.
        // Clamp day to end-of-month instead (EOM convention: Jan-31 + 1M = Feb-28/29).
        if (tmp.month > 12)
        {
            tmp.year += (tmp.month - 1) / 12;
            tmp.month = (tmp.month - 1) % 12 + 1;
        }
        else if (tmp.month < 1)
        {
            int deficit = 1 - tmp.month;
            tmp.year  -= (deficit + 11) / 12;
            tmp.month  = 12 - (deficit - 1) % 12;
        }
        // Clamp day to month length (e.g. Jan-31 + 1M → Feb-28, not Mar-01)
        tmp.day = std::min(tmp.day, tmp.month_length());
        return tmp.to_datetime();
    }
    case tenor_unit_enum::DAY:
        DATETIME_CHECK_DEBUG(
            d.as_float() + n >= 0 && d.as_float() + n <= 1000000,
            "Resulting date would be outside valid range");
        return {d + static_cast<double>(n)};

    case tenor_unit_enum::WEEK:
        DATETIME_CHECK_DEBUG(
            d.as_float() + 7.0 * n >= 0 && d.as_float() + 7.0 * n <= 1000000,
            "Resulting date would be outside valid range");
        return {d + 7.0 * static_cast<double>(n)};

    case tenor_unit_enum::YEAR:
    {
        year_month_day tmp(d);
        DATETIME_CHECK_DEBUG(
            tmp.year + n >= 1900 && tmp.year + n <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        tmp.year += n;
        // Clamp Feb-29 to Feb-28 when target year is not a leap year
        tmp.day = std::min(tmp.day, tmp.month_length());
        return tmp.to_datetime();
    }

    default:
        DATETIME_THROW("error");
    }
}

//-----------------------------------------------------------------------------
// Adds a tenor to a given date based on the tenor unit.
datetime datetime_helper::add_imm_tenor(const datetime& d, int multiplier)
{
    int n = 3 * multiplier;
    return datetime_helper::next_imm_date(d, n);
}

//-----------------------------------------------------------------------------
// Checks if a string represents a valid date.
bool datetime_helper::is_date(const std::string& str)
{
    const std::regex iso_date_pattern(R"(^\d{4}-\d{2}-\d{2}$)");
    const std::regex iso_datetime_pattern(R"(^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}$)");
    const std::regex iso_datetime_millis_pattern(R"(^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}$)");

    if (std::regex_match(str, iso_date_pattern) || std::regex_match(str, iso_datetime_pattern) ||
        std::regex_match(str, iso_datetime_millis_pattern))
    {
        int year;
        int month;
        int day;
        int hour   = 0;
        int minute = 0;
        int second = 0;
        int millis = 0;

        if (sscanf(
                str.c_str(),
                "%4d-%2d-%2dT%2d:%2d:%2d.%3d",
                &year,
                &month,
                &day,
                &hour,
                &minute,
                &second,
                &millis) >= 3)
        {
            // Validate month and day
            if (month < 1 || month > time::MONTHS_PER_YEAR)
            {
                return false;
            }

            if (day < 1 || day > month_length(month, is_leap_year(year)))
            {
                return false;
            }

            // Validate time components if present
            if ((str.find('T') != std::string::npos) &&
                ((hour < 0 || hour > 23) || (minute < 0 || minute > 59) ||
                 (second < 0 || second > 59) || (millis < 0 || millis > 999)))
            {
                return false;
            }

            return true;
        }
    }

    return false;
}

//-----------------------------------------------------------------------------
// Computes a date forward or backward based on IMM dates.
datetime datetime_helper::nearst_imm_dates(
    const datetime&       start_date,
    int                   months_in_period,
    week_day_enum day_of_week,
    int                   n,
    bool                  is_week)
{
    DATETIME_CHECK_DEBUG(!start_date.invalid(), "Start date is invalid");
    DATETIME_CHECK_DEBUG(
        months_in_period > 0 && months_in_period <= 12,
        "Months in period must be between 1 and 12");
    DATETIME_CHECK_DEBUG(
        static_cast<int>(day_of_week) >= 1 && static_cast<int>(day_of_week) <= 7,
        "Day of week must be between 1 (Monday) and 7 (Sunday)");
    DATETIME_CHECK_DEBUG(n >= 1 && n <= 31, "Day parameter must be between 1 and 31");

    year_month_day mdy_up(start_date);

    // Set the month to the next possible IMM month
    mdy_up.month = ((mdy_up.month - 1) / months_in_period + 1) * months_in_period;
    mdy_up.normalize();

    if (is_week)
    {
        DATETIME_CHECK_DEBUG(
            n >= 1 && n <= 5, "Week number must be between 1 and 5 for weekly IMM dates");
        // Update the day to the required day_of_week
        mdy_up = mdy_up.nth_week_day_of_month(n, day_of_week);
    }
    else
    {
        mdy_up = mdy_up.on_or_after_weekday(n, day_of_week);
    }

    auto d_up = mdy_up.to_datetime();

    auto mdy_low = mdy_up;
    mdy_low.month -= months_in_period;
    mdy_low.normalize();

    // Update the day to the required day_of_week
    if (is_week)
    {
        // Update the day to the required day_of_week
        mdy_low = mdy_low.nth_week_day_of_month(n, day_of_week);
    }
    else
    {
        mdy_low = mdy_low.on_or_after_weekday(n, day_of_week);
    }

    auto d_low = mdy_low.to_datetime();

    return start_date.as_float() - d_low.as_float() > d_up.as_float() - start_date.as_float()
               ? d_up
               : d_low;
}

//-----------------------------------------------------------------------------
// Computes a date forward or backward based on IMM dates.
datetime datetime_helper::next_imm_date(
    const datetime&       start_date,
    int                   months_in_period,
    week_day_enum day_of_week,
    int                   n,
    bool                  is_week)
{
    year_month_day mdy_up(start_date);

    // Set the month to the next possible IMM month
    mdy_up.month = (mdy_up.month / months_in_period + 1) * months_in_period;
    mdy_up.normalize();

    if (is_week)
    {
        // Update the day to the required day_of_week
        mdy_up = mdy_up.nth_week_day_of_month(n, day_of_week);
    }
    else
    {
        mdy_up = mdy_up.on_or_after_weekday(n, day_of_week);
    }

    return mdy_up.to_datetime();
}

//-----------------------------------------------------------------------------
// Returns Credit IMM dates based on the given start date, number of periods, and day of the month.
datetime datetime_helper::credit_imm_date(const datetime& d, int months_in_period, int day_of_month)
{
    int year;
    int month;
    int day;

    datetime_helper::julian_date_to_dmy(static_cast<int>(d.serial()), day, month, year);

    DATETIME_CHECK_DEBUG(day > 0 && day < 32, "wrong day", day);
    DATETIME_CHECK_DEBUG(month > 0 && month < 13, "wrong month", month);

    // Adjust to the next possible IMM month
    if (month % months_in_period != 0 ||
        (day > day_of_month || (day == day_of_month && d.day_fraction() > 0)))
    {
        month = ((month - 1) / months_in_period + 1) * months_in_period;
        if (month > 12)
        {
            year += month / 12;
            month %= 12;
            if (month == 0)
            {
                month = 12;
                year--;
            }
        }
    }

    // Adjust year if month overflows
    if (month > 12)
    {
        year += month / 12;
        month %= 12;
        if (month == 0)
        {
            month = 12;
            year--;
        }
    }

    // Create new datetime object
    return datetime{
        static_cast<double>(datetime_helper::julian_date(day_of_month, month, year)) +
        d.day_fraction()};
}

//-----------------------------------------------------------------------------
// Merges two vectors of dates and removes duplicates.
void datetime_helper::merge_dates(
    const std::vector<datetime>& array1,
    const std::vector<datetime>& array2,
    std::vector<datetime>&       ret)
{
    if (!array1.empty())
    {
        ret.insert(ret.end(), array1.begin(), array1.end());
    }
    if (!array2.empty())
    {
        ret.insert(ret.end(), array2.begin(), array2.end());
    }

    std::sort(ret.begin(), ret.end());
    ret.erase(std::unique(ret.begin(), ret.end()), ret.end());
}

//-----------------------------------------------------------------------------
// Finds the indices of a subset of dates within a larger set.
void datetime_helper::index_subset_dates(
    const std::vector<datetime>& subset_dates,
    const std::vector<datetime>& dates,
    std::vector<size_t>&         indices)
{
    indices.clear();
    indices.reserve(subset_dates.size());

    size_t start = 0;
    for (const auto& d : subset_dates)
    {
        start = get_index(dates, d, start);
        indices.push_back(start);
    }
}

//-----------------------------------------------------------------------------
// Interpolates indices from subset dates to the larger date vector.
void datetime_helper::interpolate_from_subset_dates(
    const std::vector<datetime>& dates,
    const std::vector<datetime>& subset_dates,
    std::vector<size_t>&         indices)
{
    indices.clear();
    indices.reserve(dates.size() + 1);

    for (const auto& d : dates)
    {
        if (d < subset_dates.front())
        {
            indices.push_back(0);
        }
        else if (d >= subset_dates.back())
        {
            indices.push_back(subset_dates.size() - 1);
        }
        else
        {
            auto iter = std::lower_bound(subset_dates.begin(), subset_dates.end(), d);
            indices.push_back(std::distance(subset_dates.begin(), iter));
        }
    }
    indices.push_back(subset_dates.size() - 1);
}

//-----------------------------------------------------------------------------
// Finds the index of a date in a model date vector, optionally choosing the nearest right or left.
size_t datetime_helper::find_index(
    const datetime& t, std::span<const datetime> model_dates, bool right) noexcept
{
    if (t < model_dates.front())
    {
        return 0UL;
    }

    if (model_dates.back() <= t)
    {
        return model_dates.size() - 1UL;
    }

    auto offset = static_cast<size_t>(
        std::upper_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

    return right ? offset : offset - 1;
}

//-----------------------------------------------------------------------------
// Calculates an offset index for a date in a model date vector, based on direction (left or right).
size_t datetime_helper::date_offset(
    const datetime& t, const std::vector<datetime>& model_dates, bool left)
{
    /* if (t <= model_dates.front())
    {
        return 0UL;
    }

    if (t >= model_dates.back())
    {
        return model_dates.size() - 1;
    }

    auto offset = static_cast<size_t>(
        std::lower_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

    DATETIME_CHECK_DEBUG(model_dates.size() > offset, "Offset out of bounds");

    return (left && t.as_float() < model_dates[offset].as_float()) ? offset - 1 : offset;*/

    if (t <= model_dates.front())
    {
        return 0UL;
    }

    if (t >= model_dates.back())
    {
        return model_dates.size() - 1;
    }

    if (left)
    {
        auto offset = static_cast<size_t>(
            std::lower_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

        DATETIME_CHECK_DEBUG(model_dates.size() > offset, " offset out of bounds");

        return t.as_float() >= model_dates[offset].as_float() ? offset : offset - 1;
    }

    auto offset = static_cast<size_t>(
        std::lower_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

    DATETIME_CHECK_DEBUG(model_dates.size() > offset, " offset out of bounds");

    return t.as_float() <= model_dates[offset].as_float() ? offset : offset + 1;
}

//-----------------------------------------------------------------------------
std::pair<datetime, datetime> datetime_helper::date_bracket(
    const datetime& d, const tenor& frequency, int day_of_month)
{
    year_month_day mdy(d);
    const auto     month = mdy.month;
    const auto     year  = mdy.year;
    int            startMonth;
    int            endMonth;

    // Handle yearly frequency
    if (frequency.unit() == tenor_unit_enum::YEAR)
    {
        startMonth = 1;
        endMonth   = 12;
    }
    // Handle monthly frequencies
    else if (frequency.unit() == tenor_unit_enum::MONTH)
    {
        const int n = frequency.n();

        if (n == 1)
        {
            // Monthly - simple case
            startMonth = endMonth = month;
        }
        else if (n == 3)
        {
            // Quarterly
            startMonth = ((month - 1) / 3) * 3 + 1;
            endMonth   = startMonth + 2;
        }
        else if (n == 6)
        {
            // Semi-annual
            startMonth = month <= 6 ? 1 : 7;
            endMonth   = startMonth + 5;
        }
        else
        {
            DATETIME_THROW("error");
        }
    }
    else
    {
        DATETIME_THROW("error");
    }

    datetime startDate = year_month_day(year, startMonth, day_of_month).to_datetime();
    datetime endDate =
        day_of_month == 1
            ? year_month_day(year, endMonth, day_of_month).end_of_month().to_datetime()
            : year_month_day(year, endMonth, day_of_month - 1).to_datetime();

    return std::make_pair(startDate, endDate);
}
}  // namespace datetime
