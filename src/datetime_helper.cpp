#include "common/datetime_macros.h"
#include "datetime_helper.h"

#include <chrono>
#include <span>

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
#include "date.h"
#include "tenor.h"

namespace datetime
{
namespace
{
//-----------------------------------------------------------------------------
// Helper function to get the index of a date in a vector of dates starting from a given position.
size_t get_index(const std::vector<date>& dates, const date& date, size_t start)
{
    auto it = std::find(dates.begin() + start, dates.end(), date);  //NOLINT
    return std::distance(dates.begin(), it);
}
}  // namespace

//-----------------------------------------------------------------------------
// Adds a tenor to a given date based on the tenor unit.
date datetime_helper::add_tenor(const date& d, const tenor& t, int multiplier)
{
    //fixme: adding 29-02-xxxx year goes to 01-03-xxxy
    DATETIME_CHECK_DEBUG(!d.invalid(), "Base date is invalid");
    DATETIME_CHECK_DEBUG(!t.empty(), "Tenor is empty or invalid");
    DATETIME_CHECK_DEBUG(
        multiplier >= -1000 && multiplier <= 1000, "Multiplier must be between -1000 and 1000");

    const auto n = multiplier == 1 ? t.n() : multiplier * t.n();

    switch (t.unit())
    {
    case tenor_unit_enum::MONTH:
    {
        const auto ymd = d.ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + n / 12 >= 1900 && year_of(ymd) + n / 12 <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        // Clamp day to month length (EOM convention: Jan-31 + 1M = Feb-28/29, not Mar-01)
        const auto ym = ymd.year() / ymd.month() + std::chrono::months{n};
        return date{ym / std::min(ymd.day(), (ym / std::chrono::last).day())};
    }
    case tenor_unit_enum::DAY:
    {
        const auto ymd = d.ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + n / 366 >= 1899 && year_of(ymd) + n / 366 <= 3000,
            "Resulting date would be outside valid range");
        return d + n;
    }
    case tenor_unit_enum::WEEK:
    {
        const auto ymd = d.ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + 7 * n / 366 >= 1899 && year_of(ymd) + 7 * n / 366 <= 3000,
            "Resulting date would be outside valid range");
        return d + std::chrono::weeks{n};
    }

    case tenor_unit_enum::YEAR:
    {
        const auto ymd = d.ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + n >= 1900 && year_of(ymd) + n <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        // Clamp Feb-29 to Feb-28 when target year is not a leap year
        const auto ym = (ymd.year() + std::chrono::years{n}) / ymd.month();
        return date{ym / std::min(ymd.day(), (ym / std::chrono::last).day())};
    }

    default:
        DATETIME_THROW("error");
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

            if (day < 1 || day > date::month_length(month, date::is_leap_year(year)))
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
// Merges two vectors of dates and removes duplicates.
void datetime_helper::merge_dates(
    const std::vector<date>& array1,
    const std::vector<date>& array2,
    std::vector<date>&       ret)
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
    const std::vector<date>& subset_dates,
    const std::vector<date>& dates,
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
    const std::vector<date>& dates,
    const std::vector<date>& subset_dates,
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
    const date& t, std::span<const date> model_dates, bool right) noexcept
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
    const date& t, const std::vector<date>& model_dates, bool left)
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

    return (left && t < model_dates[offset]) ? offset - 1 : offset;*/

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

        return t >= model_dates[offset] ? offset : offset - 1;
    }

    auto offset = static_cast<size_t>(
        std::lower_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

    DATETIME_CHECK_DEBUG(model_dates.size() > offset, " offset out of bounds");

    return t <= model_dates[offset] ? offset : offset + 1;
}

//-----------------------------------------------------------------------------
std::pair<date, date> datetime_helper::date_bracket(
    const date& d, const tenor& frequency, int day_of_month)
{
    const auto mdy   = d.ymd();
    const auto month = month_of(mdy);
    const auto year  = year_of(mdy);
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

    const date startDate(year, startMonth, day_of_month);
    const date endDate = day_of_month == 1
                                 ? date{end_of_month(make_ymd(year, endMonth, 1))}
                                 : date{year, endMonth, day_of_month - 1};

    return std::make_pair(startDate, endDate);
}
}  // namespace datetime
