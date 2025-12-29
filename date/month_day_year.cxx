#include "date/month_day_year.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "common/constants.h"
#include "date/datetime.h"
#include "date/tenor.h"
#include "util/exception.h"

#ifndef NDEBUG
//#define CHECK_DATE_FORMAT
#endif  // !NDEBUG

using namespace quarisma::time;

namespace quarisma
{
namespace
{
//-----------------------------------------------------------------------------
size_t append_int(char* buffer, int value, int width)
{
    char* end      = buffer + width;
    auto [ptr, ec] = std::to_chars(buffer, end, value);
    std::fill(buffer, ptr, '0');
    return width;
}

//-----------------------------------------------------------------------------
size_t append_month(char* buffer, int month)
{
    static const char* months[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    std::memcpy(buffer, months[month - 1], 3);
    return 3;
}

//-----------------------------------------------------------------------------
size_t append_ampm(char* buffer, int hour)
{
    if (hour < 12)
    {
        buffer[0] = 'A';
        buffer[1] = 'M';
    }
    else
    {
        buffer[0] = 'P';
        buffer[1] = 'M';
    }
    return 2;
}
//-----------------------------------------------------------------------------
// Converts a string to an integer, returning -1 if the string is not numeric.
QUARISMA_NODISCARD std::optional<int> string_view_to_int(std::string_view str)
{
    if (std::all_of(str.cbegin(), str.cend(), [](char c) { return std::isdigit(c) != 0; }))
    {
        int n = 0;
        for (char c : str)
        {
            n = n * 10 + (c - '0');
        }
        return n;
    }
    return std::nullopt;
}
}  // namespace

//-----------------------------------------------------------------------------
// Constructs a month_day_year object from a string.
month_day_year::month_day_year(std::string_view str)  // NOLINT
{
    auto parse_component = [](std::string_view s, const char* name) -> int {
        auto value = string_view_to_int(s);
        QUARISMA_CHECK(value.has_value(), "Invalid ", name, " format");
        QUARISMA_CHECK(*value >= 0, name, " must be non-negative");
        return *value;
    };

    year = month = day = 0;

    switch (str.length())
    {
    case 23:  // YYYY-MM-DDTHH:MM:SS.mmm
    case 19:  // YYYY-MM-DDTHH:MM:SS
    case 10:  // YYYY-MM-DD
        year  = parse_component(str.substr(0, 4), "Year");
        month = parse_component(str.substr(5, 2), "Month");
        day   = parse_component(str.substr(8, 2), "Day");
        break;
    default:
        QUARISMA_THROW("Invalid date string format");
    }
}

//-----------------------------------------------------------------------------
// Normalizes the month and day fields.
void month_day_year::normalize() noexcept
{
    // Normalize month and year
    int year_adjust = (month - 1) / MONTHS_PER_YEAR;
    year += year_adjust;
    month -= year_adjust * MONTHS_PER_YEAR;
    if (month < 1)
    {
        month += MONTHS_PER_YEAR;
        --year;
    }

    // Normalize day
    while (true)
    {
        int max_days = month_length();
        if (day <= max_days)
        {
            break;
        }
        day -= max_days;
        if (++month > MONTHS_PER_YEAR)
        {
            month = 1;
            ++year;
        }
    }

    while (day < 1)
    {
        if (--month < 1)
        {
            month = MONTHS_PER_YEAR;
            --year;
        }
        day += month_length();
    }
}

//-----------------------------------------------------------------------------
// Moves the date to the nth occurrence of a specific weekday in the month.
month_day_year month_day_year::nth_week_day_of_month(int n, quarisma::week_day_type day_of_week) const
{
    QUARISMA_CHECK_DEBUG(n != 0 && (n >= -4 || n <= 4));

    auto mdy = *this;

    const auto first_week_day_of_month = static_cast<int>(first_day_of_month().week_day());

    const auto m = n > 0 ? (n - 1) : n;

    mdy.day = 1 + m * 7 + static_cast<int>(day_of_week) - first_week_day_of_month;

    if (static_cast<int>(day_of_week) < first_week_day_of_month)
    {
        mdy.day += n > 0 ? 7 : -7;
    }
    if (n <= 0)
    {
        mdy.normalize();
    }

    QUARISMA_CHECK(
        (mdy.day < 32 && mdy.day > 0) && (mdy.month > 0 && mdy.month < 13),
        "invalid date ",
        mdy.day,
        " or month ",
        mdy.month);

    return mdy;
}

//-----------------------------------------------------------------------------
// Moves the date to the nth occurrence of a specific weekday in the month.
month_day_year month_day_year::on_or_before_weekday(
    int month_day, quarisma::week_day_type day_of_week) const
{
    auto mdy = *this;

    int days_past_target = (int)day_of_week - (int)week_day();

    if (days_past_target < 0)
    {
        days_past_target += 7;
    }

    mdy.day += days_past_target;

    while (mdy.day > month_day)
    {
        mdy.day -= 7;
    }

    QUARISMA_CHECK(
        (mdy.day < 32 && mdy.day > 0) && (mdy.month > 0 && mdy.month < 13),
        "invalid date ",
        mdy.day,
        " or month ",
        mdy.month);

    return mdy;
}

//-----------------------------------------------------------------------------
// Moves the date to the nth occurrence of a specific weekday in the month.
month_day_year month_day_year::on_or_after_weekday(
    int month_day, quarisma::week_day_type day_of_week) const
{
    auto mdy = *this;

    int days_before_target = (int)day_of_week - (int)week_day();

    if (days_before_target < 0)
    {
        days_before_target += 7;
    }

    mdy.day += days_before_target;

    while (mdy.day < month_day)
    {
        mdy.day += 7;
    }

    QUARISMA_CHECK(
        (mdy.day < 32 && mdy.day > 0) && (mdy.month > 0 && mdy.month < 13),
        "invalid date ",
        mdy.day,
        " or month ",
        mdy.month);

    return mdy;
}

//-----------------------------------------------------------------------------
// Moves the date to the last occurrence of a specific weekday in the month.
month_day_year month_day_year::last_week_day_of_month(quarisma::week_day_type day_of_week) const
{
    auto mdy = end_of_month(false);

    auto days_from_last_week_day = static_cast<int>(mdy.week_day()) - static_cast<int>(day_of_week);

    if (days_from_last_week_day < 0)
    {
        days_from_last_week_day += 7;
    }
    mdy.day -= days_from_last_week_day;
    return mdy;
}

//-----------------------------------------------------------------------------
// Returns the number of whole months between two dates.
int month_day_year::whole_months_between(const month_day_year& to) const noexcept
{
    auto num_months = (to.year - year) * MONTHS_PER_YEAR + (to.month - month);
    if ((num_months > 0) && (to.day < day) && !(to.month_length() == to.day))
    {
        // This month is not complete and we are not going from 29 Feb to 28 Feb of a non-leap year
        num_months--;
    }
    else if ((num_months < 0) && (to.day > day))
    {
        // Going backwards this month is not complete
        num_months++;
    }
    return num_months;
}

//-----------------------------------------------------------------------------
// Converts the month_day_year object to a string in the specified format.
std::string month_day_year::to_string(quarisma::iso_type format) const
{
    switch (format)
    {
    case iso_type::ISO8601_DATETIME_MILLIS:
        return to_string("%Y-%m-%d");
    case iso_type::ISO8601_DATETIME:
        return to_string("%Y-%m-%dT%H:%mi:%S");
    case iso_type::ISO8601_DATE:
        return to_string("%Y-%m-%d");
    case iso_type::ISO8601_TIME_MILLIS:
    case iso_type::ISO8601_TIME:
    default:
        return "";
    }
}

//-----------------------------------------------------------------------------
// Converts the month_day_year object to a string using the specified format.
std::string month_day_year::to_string(std::string_view format) const
{
    std::ostringstream oss;
    oss.fill('0');

    std::string adjusted_format(format.data(), format.size());
    std::regex  time_pattern("(%[Hh]):([a-zA-Z]+):(%[Ss])");
    adjusted_format = std::regex_replace(adjusted_format, time_pattern, "$1:%mi:$3");

    for (size_t i = 0; i < adjusted_format.size(); ++i)
    {
        if (adjusted_format[i] == '%' && i + 1 < adjusted_format.size())
        {
            std::string specifier = adjusted_format.substr(i, 3);
            std::transform(specifier.begin(), specifier.end(), specifier.begin(), ::tolower);

            switch (adjusted_format[i + 1])
            {
            case 'Y':
            case 'y':
                oss << std::setw(4) << year;
                break;
            case 'M':
            case 'm':
                oss << std::setw(2) << std::setfill('0') << month;
                break;
            case 'D':
            case 'd':
                oss << std::setw(2) << std::setfill('0') << day;
                break;
            default:
                oss << '%' << adjusted_format[i + 1];
                break;
            }
            ++i;  // Skip the next character as it's part of the format specifier
        }
        else
        {
            oss << adjusted_format[i];
        }
    }
    return oss.str();
}
}  // namespace quarisma
