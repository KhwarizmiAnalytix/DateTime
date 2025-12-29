#include "date/datetime_helper.h"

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
#include "date/datetime.h"
#include "date/month_day_year.h"
#include "date/tenor.h"
#include "util/exception.h"

namespace quarisma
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
    const auto n = multiplier == 1 ? t.n() : multiplier * t.n();

    switch (t.unit())
    {
    case tenor_unit::MONTH:
    {
        month_day_year tmp(d);
        tmp.year += n / 12;
        tmp.month += n % 12;
        tmp.normalize();
        return tmp.to_datetime();
    }
    case tenor_unit::DAY:
        return datetime(d.as_float() + static_cast<double>(n));

    case tenor_unit::WEEK:
        return datetime(d.as_float() + 7.0 * static_cast<double>(n));

    case tenor_unit::YEAR:
    {
        month_day_year tmp(d);
        tmp.year += n;
        return tmp.to_datetime();
    }
    default:
        QUARISMA_THROW("Invalid tenor type!");
    }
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
    quarisma::week_day_type day_of_week,
    int                   n,
    bool                  is_week)
{
    month_day_year mdy_up(start_date);

    // Set the month to the next possible IMM month
    mdy_up.month = ((mdy_up.month - 1) / months_in_period + 1) * months_in_period;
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
    quarisma::week_day_type day_of_week,
    int                   n,
    bool                  is_week)
{
    month_day_year mdy_up(start_date);

    // Set the month to the next possible IMM month
    mdy_up.month = ((mdy_up.month - 1) / months_in_period + 1) * months_in_period;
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
datetime datetime_helper::credit_imm_date(
    const datetime& d, int months_in_period, int day_of_month) noexcept
{
    int year;
    int month;
    int day;

    datetime_helper::julian_date_to_dmy(static_cast<int>(d.serial()), day, month, year);

    QUARISMA_CHECK_DEBUG(day > 0 && day < 32, "wrong day", day);
    QUARISMA_CHECK_DEBUG(month > 0 && month < 13, "wrong month", month);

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
    return datetime(
        static_cast<double>(datetime_helper::julian_date(day_of_month, month, year)) +
        d.day_fraction());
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
    const datetime& t, quarisma::span<const datetime> model_dates, bool right) noexcept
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

    QUARISMA_CHECK_DEBUG(model_dates.size() > offset, "Offset out of bounds");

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

        QUARISMA_CHECK_DEBUG(model_dates.size() > offset, " offset out of bounds");

        return t.as_float() >= model_dates[offset].as_float() ? offset : offset - 1;
    }

    auto offset = static_cast<size_t>(
        std::lower_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

    QUARISMA_CHECK_DEBUG(model_dates.size() > offset, " offset out of bounds");

    return t.as_float() <= model_dates[offset].as_float() ? offset : offset + 1;
}
}  // namespace quarisma
