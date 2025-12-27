#include "date/year_month_day.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <regex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/constants.h"
#include "date/datetime.h"
#include "date/tenor.h"
#include "util/exception.h"
#ifndef NDEBUG
//#define CHECK_DATE_FORMAT
#endif  // !NDEBUG

using namespace xsigma::time;

namespace xsigma
{
namespace
{
const char* months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char* full_months[] = {
    "January",
    "February",
    "March",
    "April",
    "May",
    "June",
    "July",
    "August",
    "September",
    "October",
    "November",
    "December"};

const std::unordered_map<std::string_view, size_t> month_map{
    {"jan", 0},
    {"feb", 1},
    {"mar", 2},
    {"apr", 3},
    {"may", 4},
    {"jun", 5},
    {"jul", 6},
    {"aug", 7},
    {"sep", 8},
    {"oct", 9},
    {"nov", 10},
    {"dec", 11}};

size_t find_index(std::string_view month)
{
    std::string temp(month);
    std::transform(temp.begin(), temp.end(), temp.begin(), ::tolower);
    if (auto it = month_map.find(temp); it != month_map.end())
    {
        return it->second + 1;
    }
    return static_cast<size_t>(-1);
}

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
XSIGMA_NODISCARD std::optional<int> string_view_to_int(std::string_view str)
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
// Constructs a year_month_day object from a string.
year_month_day::year_month_day(std::string_view str, const datetime& ref_date)  // NOLINT
{
    XSIGMA_CHECK_DEBUG(!str.empty(), "Date string cannot be empty");

    auto parse_component = [](std::string_view s, XSIGMA_UNUSED const char* name) -> int
    {
        auto value = string_view_to_int(s);
        XSIGMA_CHECK_DEBUG(value.has_value(), "Invalid ", name, " format");
        XSIGMA_CHECK_DEBUG(*value >= 0, name, " must be non-negative");
        return *value;
    };

    year = month = day = 0;

    switch (str.length())
    {
    case 5:  //"MonYY"
        day   = 1;
        month = find_index(str.substr(0, 3));
        XSIGMA_CHECK_DEBUG(
            month != static_cast<size_t>(-1), "Invalid month abbreviation in date string");
        XSIGMA_CHECK_DEBUG(!ref_date.invalid(), "Reference date required for 2-digit year format");
        year =
            100 * (year_month_day(ref_date).year / 100) + parse_component(str.substr(3, 2), "Year");
        break;

    case 7:  //"MonYYYY"
        day   = 1;
        month = find_index(str.substr(0, 3));
        XSIGMA_CHECK_DEBUG(
            month != static_cast<size_t>(-1), "Invalid month abbreviation in date string");
        year = parse_component(str.substr(4, 4), "Year");
        XSIGMA_CHECK_DEBUG(year >= 1900 && year <= 3000, "Year must be between 1900 and 3000");
        break;
    case 9:  //"DDMonYYYY"
        day   = parse_component(str.substr(0, 2), "day");
        month = find_index(str.substr(2, 3));
        XSIGMA_CHECK_DEBUG(
            month != static_cast<size_t>(-1), "Invalid month abbreviation in date string");
        year = parse_component(str.substr(5, 4), "Year");
        XSIGMA_CHECK_DEBUG(year >= 1900 && year <= 3000, "Year must be between 1900 and 3000");
        XSIGMA_CHECK_DEBUG(day >= 1 && day <= 31, "Day must be between 1 and 31");
        break;
    case 23:  // YYYY-MM-DDTHH:MM:SS.mmm
    case 19:  // YYYY-MM-DDTHH:MM:SS
    case 10:  // YYYY-MM-DD
        XSIGMA_CHECK_DEBUG(
            str[4] == '-' && str[7] == '-', "Invalid ISO date format - missing separators");
        year  = parse_component(str.substr(0, 4), "Year");
        month = parse_component(str.substr(5, 2), "Month");
        day   = parse_component(str.substr(8, 2), "Day");
        XSIGMA_CHECK_DEBUG(year >= 1900 && year <= 3000, "Year must be between 1900 and 3000");
        XSIGMA_CHECK_DEBUG(month >= 1 && month <= 12, "Month must be between 1 and 12");
        XSIGMA_CHECK_DEBUG(day >= 1 && day <= 31, "Day must be between 1 and 31");
        break;
    default:
        XSIGMA_THROW("Invalid date string format - unsupported length");
    }

    // Final validation of the constructed date
    XSIGMA_CHECK_DEBUG(month >= 1 && month <= 12, "Constructed month is invalid");
    XSIGMA_CHECK_DEBUG(
        day >= 1 && day <= month_length(), "Constructed day is invalid for the month/year");
}

//-----------------------------------------------------------------------------
// Normalizes the month and day fields.
void year_month_day::normalize() noexcept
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
year_month_day year_month_day::nth_week_day_of_month(int n, xsigma::week_day_enum day_of_week) const
{
    XSIGMA_CHECK_DEBUG(n != 0 && (n >= -4 || n <= 4));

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

    XSIGMA_CHECK(
        (mdy.day < 32 && mdy.day > 0) && (mdy.month > 0 && mdy.month < 13),
        "invalid date ",
        mdy.day,
        " or month ",
        mdy.month);

    return mdy;
}

//-----------------------------------------------------------------------------
// Moves the date to the nth occurrence of a specific weekday in the month.
year_month_day year_month_day::on_or_before_weekday(
    int month_day, xsigma::week_day_enum day_of_week) const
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

    XSIGMA_CHECK(
        (mdy.day < 32 && mdy.day > 0) && (mdy.month > 0 && mdy.month < 13),
        "invalid date ",
        mdy.day,
        " or month ",
        mdy.month);

    return mdy;
}

//-----------------------------------------------------------------------------
// Moves the date to the nth occurrence of a specific weekday in the month.
year_month_day year_month_day::on_or_after_weekday(
    int month_day, xsigma::week_day_enum day_of_week) const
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

    XSIGMA_CHECK(
        (mdy.day < 32 && mdy.day > 0) && (mdy.month > 0 && mdy.month < 13),
        "invalid date ",
        mdy.day,
        " or month ",
        mdy.month);

    return mdy;
}

//-----------------------------------------------------------------------------
// Moves the date to the last occurrence of a specific weekday in the month.
year_month_day year_month_day::last_week_day_of_month(xsigma::week_day_enum day_of_week) const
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
int year_month_day::whole_months_between(const year_month_day& to) const noexcept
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
// Converts the year_month_day object to a string in the specified format.
std::string year_month_day::to_string(xsigma::iso_date_enum format) const
{
    switch (format)
    {
    case iso_date_enum::ISO8601_DATETIME_MILLIS:
        return to_string("%Y-%m-%d");
    case iso_date_enum::ISO8601_DATETIME:
        return to_string("%Y-%m-%dT%H:%mi:%S");
    case iso_date_enum::ISO8601_DATE:
        return to_string("%Y-%m-%d");
    case iso_date_enum::ISO8601_TIME_MILLIS:
    case iso_date_enum::ISO8601_TIME:
    default:
        return "";
    }
}

//-----------------------------------------------------------------------------
// Converts the year_month_day object to a string using the specified format.
std::string year_month_day::to_string(std::string_view format) const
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
            case 'B':
                oss << std::setw(3) << std::setfill('0') << full_months[month - 1];
                break;
            case 'b':
                oss << std::setw(3) << std::setfill('0') << months[month - 1];
                break;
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
}  // namespace xsigma
