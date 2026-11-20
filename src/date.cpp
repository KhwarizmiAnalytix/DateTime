#include "date.h"
#include "common/datetime_macros.h"
#include "tenor.h"

#include <iomanip>
#include <optional>
#include <regex>
#include <sstream>
#include <string>

namespace datetime
{
namespace
{
const char* months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char* full_months[] = {"January",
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

// Parses `str` with `fmt` via std::get_time and converts to year_month_day.
std::optional<std::chrono::year_month_day> try_chrono_parse(std::string_view str, const char* fmt)
{
    std::istringstream ss{std::string(str)};
    std::tm            tm{};
    ss >> std::get_time(&tm, fmt);
    if (ss.fail())
    {
        return std::nullopt;
    }
    const auto ymd = std::chrono::year{tm.tm_year + 1900} /
                     std::chrono::month{static_cast<unsigned>(tm.tm_mon + 1)} /
                     std::chrono::day{static_cast<unsigned>(tm.tm_mday)};
    if (!ymd.ok())
    {
        return std::nullopt;
    }
    return ymd;
}

// Parses two decimal digits from `str` at `pos`; returns -1 on failure.
int two_digit_int(std::string_view str, std::size_t pos)
{
    if (pos + 2 > str.size())
    {
        return -1;
    }
    const char hi = str[pos], lo = str[pos + 1];
    if (hi < '0' || hi > '9' || lo < '0' || lo > '9')
    {
        return -1;
    }
    return (hi - '0') * 10 + (lo - '0');
}
}  // namespace

//-----------------------------------------------------------------------------
std::chrono::year_month_day parse_date(std::string_view str, const date& ref_date)
{
    DATETIME_CHECK(!str.empty(), "Date string cannot be empty");

    // ISO 8601: YYYY-MM-DD, optionally followed by time (ignored).
    if (str.size() >= 10 && str[4] == '-' && str[7] == '-')
    {
        if (auto ymd = try_chrono_parse(str.substr(0, 10), "%Y-%m-%d"))
        {
            return *ymd;
        }
        DATETIME_THROW("Invalid ISO date: ", str.substr(0, 10));
    }

    // DDMonYYYY — e.g. "01Jan2024"
    if (str.size() == 9)
    {
        if (auto ymd = try_chrono_parse(str, "%d%b%Y"))
        {
            return *ymd;
        }
        DATETIME_THROW("Invalid DDMonYYYY date: ", str);
    }

    // MonYYYY — e.g. "Jan2024"; first of the month
    if (str.size() == 7)
    {
        if (auto ymd = try_chrono_parse("01" + std::string(str), "%d%b%Y"))
        {
            return *ymd;
        }
        DATETIME_THROW("Invalid MonYYYY date: ", str);
    }

    // MonYY — e.g. "Jan24"; century supplied by ref_date
    if (str.size() == 5)
    {
        DATETIME_CHECK(!ref_date.invalid(), "Reference date required for 2-digit year format");
        const int two_digit = two_digit_int(str, 3);
        DATETIME_CHECK(two_digit >= 0, "Invalid 2-digit year in MonYY date: ", str);
        const int         year = 100 * (year_of(ref_date.ymd()) / 100) + two_digit;
        const std::string full = "01" + std::string(str.substr(0, 3)) + std::to_string(year);
        if (auto ymd = try_chrono_parse(full, "%d%b%Y"))
        {
            return *ymd;
        }
        DATETIME_THROW("Invalid MonYY date: ", str);
    }

    DATETIME_THROW("Unrecognized date format: ", str);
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
date date::operator+(const tenor& t) const
{
    DATETIME_CHECK_DEBUG(!invalid(), "Base date is invalid");
    DATETIME_CHECK_DEBUG(!t.empty(), "Tenor is empty or invalid");

    const int n = t.n();

    switch (t.unit())
    {
    case tenor_unit_enum::MONTH:
    {
        const auto ymd = this->ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + n / 12 >= 1900 && year_of(ymd) + n / 12 <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        const auto ym = ymd.year() / ymd.month() + std::chrono::months{n};
        return date{ym / std::min(ymd.day(), (ym / std::chrono::last).day())};
    }
    case tenor_unit_enum::DAY:
    {
        const auto ymd = this->ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + n / 366 >= 1899 && year_of(ymd) + n / 366 <= 3000,
            "Resulting date would be outside valid range");
        return *this + n;
    }
    case tenor_unit_enum::WEEK:
    {
        const auto ymd = this->ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + 7 * n / 366 >= 1899 && year_of(ymd) + 7 * n / 366 <= 3000,
            "Resulting date would be outside valid range");
        return *this + std::chrono::weeks{n};
    }
    case tenor_unit_enum::YEAR:
    {
        const auto ymd = this->ymd();
        DATETIME_CHECK_DEBUG(
            year_of(ymd) + n >= 1900 && year_of(ymd) + n <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        const auto ym = (ymd.year() + std::chrono::years{n}) / ymd.month();
        return date{ym / std::min(ymd.day(), (ym / std::chrono::last).day())};
    }
    default:
        DATETIME_THROW("error");
    }
}

date date::operator-(const tenor& t) const
{
    return *this + (-t);
}

//-----------------------------------------------------------------------------
date date::from_string(std::string_view str)
{
    return date{parse_date(str)};
}

date date::from_string(std::string_view str, const date& ref_date)
{
    return date{parse_date(str, ref_date)};
}

//-----------------------------------------------------------------------------
std::string date::to_string() const
{
    return format_date(ymd(), "%Y-%m-%d");
}
}  // namespace datetime
