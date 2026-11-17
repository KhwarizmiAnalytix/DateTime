#include "common/datetime_macros.h"
#include "datetime.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <numeric>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <unordered_map>

namespace datetime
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

const std::unordered_map<std::string_view, int> month_map{
    {"jan", 1},
    {"feb", 2},
    {"mar", 3},
    {"apr", 4},
    {"may", 5},
    {"jun", 6},
    {"jul", 7},
    {"aug", 8},
    {"sep", 9},
    {"oct", 10},
    {"nov", 11},
    {"dec", 12}};

// Returns the 1-based month for a three-letter abbreviation, or -1.
int find_month(std::string_view month)
{
    std::string temp(month);
    std::transform(temp.begin(), temp.end(), temp.begin(), ::tolower);
    if (auto it = month_map.find(temp); it != month_map.end())
    {
        return it->second;
    }
    return -1;
}

// Converts a string to an integer, returning nullopt if the string is not numeric.
DATETIME_NODISCARD std::optional<int> string_view_to_int(std::string_view str)
{
    if (std::all_of(str.cbegin(), str.cend(), [](char c) { return std::isdigit(c) != 0; }))
    {
        return std::accumulate(
            str.cbegin(), str.cend(), 0, [](int value, char c) { return value * 10 + (c - '0'); });
    }
    return std::nullopt;
}

std::chrono::year_month_day civil(int y, int m, int d)
{
    return std::chrono::year{y} / std::chrono::month{static_cast<unsigned>(m)} /
           std::chrono::day{static_cast<unsigned>(d)};
}
}  // namespace

//-----------------------------------------------------------------------------
std::chrono::year_month_day parse_date(std::string_view str, const datetime& ref_date)
{
    DATETIME_CHECK(!str.empty(), "Date string cannot be empty");

    auto parse_component = [](std::string_view s, DATETIME_UNUSED const char* name) -> int
    {
        auto value = string_view_to_int(s);
        DATETIME_CHECK(value.has_value(), "Invalid ", name, " format");
        DATETIME_CHECK(*value >= 0, name, " must be non-negative");
        return *value;
    };

    int year  = 0;
    int month = 0;
    int day   = 0;

    switch (str.length())
    {
    case 5:  //"MonYY"
        day   = 1;
        month = find_month(str.substr(0, 3));
        DATETIME_CHECK(month >= 0, "Invalid month abbreviation in date string");
        DATETIME_CHECK(!ref_date.invalid(), "Reference date required for 2-digit year format");
        year = 100 * (year_of(ref_date.ymd()) / 100) + parse_component(str.substr(3, 2), "Year");
        break;

    case 7:  //"MonYYYY"
        day   = 1;
        month = find_month(str.substr(0, 3));
        DATETIME_CHECK(month >= 0, "Invalid month abbreviation in date string");
        year = parse_component(str.substr(3, 4), "Year");
        DATETIME_CHECK(year >= 1900 && year <= 3000, "Year must be between 1900 and 3000");
        break;
    case 9:  //"DDMonYYYY"
        day   = parse_component(str.substr(0, 2), "day");
        month = find_month(str.substr(2, 3));
        DATETIME_CHECK(month >= 0, "Invalid month abbreviation in date string");
        year = parse_component(str.substr(5, 4), "Year");
        DATETIME_CHECK(year >= 1900 && year <= 3000, "Year must be between 1900 and 3000");
        DATETIME_CHECK(day >= 1 && day <= 31, "Day must be between 1 and 31");
        break;
    case 23:  // YYYY-MM-DDTHH:MM:SS.mmm
    case 19:  // YYYY-MM-DDTHH:MM:SS
    case 10:  // YYYY-MM-DD
        DATETIME_CHECK(
            str[4] == '-' && str[7] == '-', "Invalid ISO date format - missing separators");
        year  = parse_component(str.substr(0, 4), "Year");
        month = parse_component(str.substr(5, 2), "Month");
        day   = parse_component(str.substr(8, 2), "Day");
        DATETIME_CHECK(year >= 1900 && year <= 3000, "Year must be between 1900 and 3000");
        DATETIME_CHECK(month >= 1 && month <= 12, "Month must be between 1 and 12");
        DATETIME_CHECK(day >= 1 && day <= 31, "Day must be between 1 and 31");
        break;
    default:
        DATETIME_THROW("error");
    }

    DATETIME_CHECK(month >= 1 && month <= 12, "Constructed month is invalid");
    const auto result = civil(year, month, day);
    DATETIME_CHECK(result.ok(), "Constructed day is invalid for the month/year");
    return result;
}

//-----------------------------------------------------------------------------
std::string format_date(const std::chrono::year_month_day& d, iso_date_enum format)
{
    switch (format)
    {
    case iso_date_enum::ISO8601_DATETIME_MILLIS:
        return format_date(d, "%Y-%m-%d");
    case iso_date_enum::ISO8601_DATETIME:
        return format_date(d, "%Y-%m-%dT%H:%mi:%S");
    case iso_date_enum::ISO8601_DATE:
        return format_date(d, "%Y-%m-%d");
    case iso_date_enum::ISO8601_TIME_MILLIS:
    case iso_date_enum::ISO8601_TIME:
    default:
        return "";
    }
}

//-----------------------------------------------------------------------------
std::string format_date(const std::chrono::year_month_day& d, std::string_view format)
{
    std::ostringstream oss;
    oss << std::setfill('0');

    std::string adjusted_format(format.data(), format.size());
    std::regex  time_pattern("(%[Hh]):([a-zA-Z]+):(%[Ss])");
    adjusted_format = std::regex_replace(adjusted_format, time_pattern, "$1:%mi:$3");

    const int month = month_of(d);

    for (size_t i = 0; i < adjusted_format.size(); ++i)
    {
        if (adjusted_format[i] == '%' && i + 1 < adjusted_format.size())
        {
            switch (adjusted_format[i + 1])
            {
            case 'Y':
            case 'y':
                oss << std::setw(4) << year_of(d);
                break;
            case 'M':
            case 'm':
                oss << std::setw(2) << std::setfill('0') << month;
                break;
            case 'D':
            case 'd':
                oss << std::setw(2) << std::setfill('0') << day_of(d);
                break;
            case 'B':
                oss << std::setw(3) << std::setfill('0') << full_months[month - 1];
                break;
            case 'b':
                oss << std::setw(3) << std::setfill('0') << months[month - 1];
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

//-----------------------------------------------------------------------------
std::string datetime::to_string() const
{
    return format_date(ymd());
}
}  // namespace datetime
