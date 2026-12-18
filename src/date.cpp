// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "date.h"
#include "common/date_constant.h"
#include "common/datetime_macros.h"
#include "common/hash.h"
#include "tenor/tenor.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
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
    ss.imbue(std::locale::classic());  // English month names under any global locale
    std::tm tm{};
    ss >> std::get_time(&tm, fmt);
    if (ss.fail() || ss.peek() != std::char_traits<char>::eof())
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

// Parse the fixed-width civil part shared by the two ISO grammars.
std::chrono::year_month_day iso_day(std::string_view text) noexcept
{
    if (text.size() < 10 || text[4] != '-' || text[7] != '-')
    {
        return {};
    }
    const int century = two_digit_int(text, 0);
    const int year    = two_digit_int(text, 2);
    const int month   = two_digit_int(text, 5);
    const int day     = two_digit_int(text, 8);
    if (century < 0 || year < 0 || month < 1 || day < 1)
    {
        return {};
    }
    return std::chrono::year{100 * century + year} / month / day;
}

void write_pair(char* out, int value) noexcept
{
    out[0] = static_cast<char>('0' + value / 10);
    out[1] = static_cast<char>('0' + value % 10);
}

// Parse the MonYY part of both ordinary and qualified month labels.
date parse_month_yy(std::string_view str, int century)
{
    const int two_digit = two_digit_int(str, 3);
    DATETIME_CHECK_VALUE(two_digit >= 0, "Invalid 2-digit year in MonYY date: {}", str);
    const int         year = century + two_digit;
    const std::string full = "01" + std::string(str.substr(0, 3)) + std::to_string(year);
    if (auto ymd = try_chrono_parse(full, "%d%b%Y"))
    {
        return date{*ymd};
    }
    DATETIME_THROW_VALUE("Invalid MonYY date: {}", str);
}

int last_day_of(const std::chrono::year_month& ym) noexcept
{
    return static_cast<int>(static_cast<unsigned>((ym / std::chrono::last).day()));
}

int floor_div(int a, int b) noexcept
{
    return a / b - static_cast<int>((a % b != 0) && ((a < 0) != (b < 0)));
}

// Leap years in (0, y]; differences are exact for any pair of years.
int leap_years_through(int y) noexcept
{
    return floor_div(y, 4) - floor_div(y, 100) + floor_div(y, 400);
}

// February 29ths on or before `d`, relative to a fixed epoch.
int leap_days_through(const date& d) noexcept
{
    const auto ymd = d.ymd();
    const int  y   = static_cast<int>(ymd.year());
    const bool past_feb_29 =
        ymd.month() > std::chrono::February ||
        (ymd.month() == std::chrono::February && ymd.day() == std::chrono::day{29});
    return leap_years_through(y - 1) + static_cast<int>(ymd.year().is_leap() && past_feb_29);
}

std::chrono::sys_days from_civil(int y, int m, int d) noexcept
{
    const int  months_from_jan = m - 1;
    const int  year_shift      = floor_div(months_from_jan, 12);
    const auto month_index     = static_cast<unsigned>(months_from_jan - 12 * year_shift + 1);
    return std::chrono::sys_days{std::chrono::year{y + year_shift} /
                                 std::chrono::month{month_index} / std::chrono::day{1}} +
           std::chrono::days{d - 1};
}
}  // namespace

//-----------------------------------------------------------------------------
// Construction
//-----------------------------------------------------------------------------
date::date(double serial)
{
    DATETIME_CHECK_VALUE(std::isfinite(serial) && serial >= 1.0 && serial < 2958466.0,
        "Excel serial {} must be in [1, 2958466)",
        serial);
    const int day = static_cast<int>(serial);
    DATETIME_CHECK_VALUE(
        day != 60, "Excel serial {} represents the invalid date 1900-02-29", serial);

    // Excel counts a fictitious leap day between 1900-02-28 and 1900-03-01.
    constexpr sys_days epoch{std::chrono::year{1899} / 12 / 31};
    days_ = epoch + days{day > 60 ? day - 1 : day};

    // Keep the civil day even when rounding a fraction just below midnight.
    constexpr int seconds_per_day = date_constant::HOURS_PER_DAY * date_constant::SECONDS_PER_HOUR;
    seconds_                      = std::min(
        static_cast<int>(std::round((serial - day) * seconds_per_day)), seconds_per_day - 1);
}

date::date(sys_days d) noexcept : days_(d) {}

date::date(const std::chrono::year_month_day& ymd) noexcept
    : days_(ymd.year().ok() && ymd.month().ok() ? sys_days{ymd} : invalid_days_)
{
}

date::date(int y, int m, int d) noexcept : days_(from_civil(y, m, d)) {}

date::date(int y, int m, int d, int hour, int minute, int second) noexcept : date(y, m, d)
{
    const auto tod = std::chrono::seconds{
        static_cast<std::int64_t>(hour) * date_constant::SECONDS_PER_HOUR +
        static_cast<std::int64_t>(minute) * date_constant::SECONDS_PER_MINUTE + second};
    const auto tp = std::chrono::sys_seconds{days_} + tod;
    days_         = std::chrono::floor<std::chrono::days>(tp);
    seconds_      = static_cast<int>((tp - days_).count());
}

date date::on_day(sys_days days) const noexcept
{
    date result{days};
    result.seconds_ = seconds_;
    return result;
}

//-----------------------------------------------------------------------------
// Observers
//-----------------------------------------------------------------------------
bool date::invalid() const noexcept
{
    return days_ == invalid_days_;
}

date::sys_days date::to_sys_days() const noexcept
{
    return days_;
}

date::operator sys_days() const noexcept
{
    return days_;
}

std::chrono::year_month_day date::ymd() const noexcept
{
    return std::chrono::year_month_day{days_};
}

int date::year() const noexcept
{
    return static_cast<int>(ymd().year());
}

int date::month() const noexcept
{
    return static_cast<int>(static_cast<unsigned>(ymd().month()));
}

int date::day() const noexcept
{
    return static_cast<int>(static_cast<unsigned>(ymd().day()));
}

std::chrono::weekday date::weekday() const noexcept
{
    return std::chrono::weekday{days_};
}

//-----------------------------------------------------------------------------
// Month and year queries
//-----------------------------------------------------------------------------
int date::days_in_month(bool ignore_leap_years) const noexcept
{
    const auto ymd = this->ymd();
    if (ignore_leap_years && ymd.month() == std::chrono::February)
    {
        return 28;
    }
    return last_day_of(ymd.year() / ymd.month());
}

int date::days_in_year() const noexcept
{
    return ymd().year().is_leap() ? 366 : 365;
}

bool date::is_end_of_month(bool ignore_leap_years) const noexcept
{
    return day() == days_in_month(ignore_leap_years);
}

bool date::same_month(const date& other) const noexcept
{
    const auto a = ymd();
    const auto b = other.ymd();
    return a.year() == b.year() && a.month() == b.month();
}

//-----------------------------------------------------------------------------
// Navigation within the month
//-----------------------------------------------------------------------------
date date::start_of_month() const noexcept
{
    if (invalid())
    {
        return *this;
    }
    const auto ymd = this->ymd();
    return on_day(sys_days{ymd.year() / ymd.month() / std::chrono::day{1}});
}

date date::end_of_month(bool ignore_leap_years) const noexcept
{
    return with_day(date_constant::MAX_DAYS_PER_MONTH, ignore_leap_years);
}

date date::with_day(int day_of_month, bool ignore_leap_years) const noexcept
{
    if (invalid())
    {
        return *this;
    }
    const auto ymd     = this->ymd();
    const int  clamped = std::clamp(day_of_month, 1, days_in_month(ignore_leap_years));
    return on_day(
        sys_days{ymd.year() / ymd.month() / std::chrono::day{static_cast<unsigned>(clamped)}});
}

date date::nth_weekday(int n, std::chrono::weekday wd) const noexcept
{
    if (invalid() || n < 1 || n > 5 || !wd.ok())
    {
        return {};
    }
    const auto ymd = this->ymd();
    const auto ymw = ymd.year() / ymd.month() / wd[static_cast<unsigned>(n)];
    return ymw.ok() ? on_day(sys_days{ymw}) : date{};
}

date date::last_weekday(std::chrono::weekday wd) const noexcept
{
    if (invalid() || !wd.ok())
    {
        return {};
    }
    const auto ymd = this->ymd();
    return on_day(sys_days{ymd.year() / ymd.month() / std::chrono::weekday_last{wd}});
}

date date::previous_or_same(std::chrono::weekday wd) const noexcept
{
    return invalid() ? *this : on_day(days_ - (weekday() - wd));
}

date date::next_or_same(std::chrono::weekday wd) const noexcept
{
    return invalid() ? *this : on_day(days_ + (wd - weekday()));
}

//-----------------------------------------------------------------------------
// Arithmetic
//-----------------------------------------------------------------------------
date date::add_months(int n) const noexcept
{
    if (invalid())
    {
        return *this;
    }
    const auto ymd = this->ymd();
    const auto ym  = ymd.year() / ymd.month() + std::chrono::months{n};
    return on_day(sys_days{ym / std::min(ymd.day(), (ym / std::chrono::last).day())});
}

date date::add_years(int n) const noexcept
{
    return add_months(date_constant::MONTHS_PER_YEAR * n);
}

date& date::operator+=(days n) noexcept
{
    if (!invalid())
    {
        days_ += n;
    }
    return *this;
}

date& date::operator-=(days n) noexcept
{
    return *this += -n;
}

date& date::operator++() noexcept
{
    return *this += days{1};
}

date& date::operator--() noexcept
{
    return *this -= days{1};
}

date date::operator++(int) noexcept
{
    auto tmp = *this;
    ++*this;
    return tmp;
}

date date::operator--(int) noexcept
{
    auto tmp = *this;
    --*this;
    return tmp;
}

date date::operator+(days n) const noexcept
{
    auto tmp = *this;
    return tmp += n;
}

date date::operator-(days n) const noexcept
{
    auto tmp = *this;
    return tmp -= n;
}

date::days date::operator-(const date& rhs) const noexcept
{
    return days_ - rhs.days_;
}

//-----------------------------------------------------------------------------
// Static calendar facts
//-----------------------------------------------------------------------------
bool date::is_leap_year(int y) noexcept
{
    return std::chrono::year{y}.is_leap();
}

int date::days_in_month(int y, int m) noexcept
{
    if (m < 1 || m > date_constant::MONTHS_PER_YEAR)
    {
        return 0;
    }
    return last_day_of(std::chrono::year{y} / std::chrono::month{static_cast<unsigned>(m)});
}

int date::leap_days_between(const date& from, const date& to) noexcept
{
    return leap_days_through(to) - leap_days_through(from);
}

std::ostream& operator<<(std::ostream& os, const date& dt)
{
    os << dt.to_string();
    return os;
}

//-----------------------------------------------------------------------------
std::string format_date(const date& d, std::string_view format)
{
    std::ostringstream oss;
    oss.imbue(std::locale::classic());  // no digit grouping under any global locale
    oss << std::setfill('0');

    std::string adjusted_format(format.data(), format.size());
    // %M is the month. Between an hour and a second it is the minute, including %H:%M:%S.
    if (format.find(':') != std::string_view::npos)
    {
        static const std::regex time_pattern(R"((%[Hh]):%?[A-Za-z]+:(%[Ss]))");
        adjusted_format = std::regex_replace(adjusted_format, time_pattern, "$1:%mi:$2");
    }

    const int year   = d.year();
    const int month  = d.month();
    const int day    = d.day();
    const int hour   = d.hour();
    const int minute = d.minute();
    const int second = d.second();

    for (size_t i = 0; i < adjusted_format.size(); ++i)
    {
        if (adjusted_format[i] == '%' && i + 1 < adjusted_format.size())
        {
            switch (adjusted_format[i + 1])
            {
            case 'Y':
            case 'y':
                oss << std::setw(4) << year;
                break;
            case 'M':
                oss << std::setw(2) << std::setfill('0') << month;
                break;
            case 'D':
            case 'd':
                oss << std::setw(2) << std::setfill('0') << day;
                break;
            case 'H':
            case 'h':
                oss << std::setw(2) << std::setfill('0') << hour;
                break;
            case 'S':
            case 's':
                oss << std::setw(2) << std::setfill('0') << second;
                break;
            case 'm':
                if (i + 2 < adjusted_format.size() && adjusted_format[i + 2] == 'i')
                {
                    oss << std::setw(2) << std::setfill('0') << minute;
                    ++i;  // %mi
                    break;
                }
                oss << std::setw(2) << std::setfill('0') << month;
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
    DATETIME_CHECK_VALUE(!t.empty(), "Tenor is empty or invalid");
    if (invalid())
    {
        return *this;
    }

    // 64-bit range checks, so that neither the month index nor the day count
    // can leave std::chrono's year range or overflow.
    const auto n = static_cast<std::int64_t>(t.n());
    if (t.is_month_based_interval())
    {
        const auto months =
            n * (t.unit() == tenor_unit_enum::YEAR ? date_constant::MONTHS_PER_YEAR : 1);
        // Decode once for both the check and the result (add_months would decode again).
        const auto from   = ymd();
        const auto target = std::int64_t{12} * static_cast<int>(from.year()) +
                            static_cast<unsigned>(from.month()) - 1 + months;
        DATETIME_CHECK_VALUE(target >= -32767LL * 12 && target <= 32767LL * 12 + 11,
            "date + tenor: result is outside the supported year range");
        const auto to = from.year() / from.month() + std::chrono::months{static_cast<int>(months)};
        return on_day(sys_days{to / std::min(from.day(), (to / std::chrono::last).day())});
    }

    DATETIME_CHECK_VALUE(t.unit() == tenor_unit_enum::DAY || t.unit() == tenor_unit_enum::WEEK,
        "date + tenor: unsupported tenor unit {}",
        static_cast<int>(t.unit()));
    const auto count  = n * (t.unit() == tenor_unit_enum::WEEK ? date_constant::DAYS_PER_WEEK : 1);
    const auto target = days_.time_since_epoch().count() + count;
    DATETIME_CHECK_VALUE(target >= date(-32767, 1, 1).days_.time_since_epoch().count() &&
                             target <= date(32767, 12, 31).days_.time_since_epoch().count(),
        "date + tenor: result is outside the supported year range");
    return *this + days{static_cast<int>(count)};
}

date date::operator-(const tenor& t) const
{
    // -INT_MIN is not an int.
    DATETIME_CHECK_VALUE(t.n() != std::numeric_limits<int>::min(),
        "date - tenor: tenor number is outside the supported range");
    return *this + (-t);
}

//-----------------------------------------------------------------------------
date date::start_fwd(std::string_view label)
{
    DATETIME_CHECK_VALUE(label.size() == 6, "Expected BMMMYY or EMMMYY");
    const bool beginning = label.front() == 'B' || label.front() == 'b';
    DATETIME_CHECK_VALUE(
        beginning || label.front() == 'E' || label.front() == 'e', "Expected BMMMYY or EMMMYY");
    const date first = parse_month_yy(label.substr(1), 2000);
    return beginning ? first : first.end_of_month();
}

//-----------------------------------------------------------------------------
date date::from_string(std::string_view str)
{
    return from_string(str, date());
}

//-----------------------------------------------------------------------------
date date::from_string(std::string_view str, const date& ref_date)
{
    DATETIME_CHECK_VALUE(!str.empty(), "Date string cannot be empty");

    // ISO 8601: YYYY-MM-DD, optionally followed by a time that is stored:
    // 'T' or ' ', HH:MM[:SS[.fff…]], then an optional 'Z' or ±HH:MM offset.
    // The offset is not applied and a fraction is dropped. Anything else after
    // the date is rejected, so "2026-11-21garbage" throws.
    if (str.size() >= 10 && str[4] == '-' && str[7] == '-')
    {
        const auto civil = iso_day(str);
        DATETIME_CHECK_VALUE(civil.ok(), "Invalid ISO date: {}", str.substr(0, 10));
        if (str.size() == 10)
        {
            return date{civil};
        }
        const auto time   = str.substr(10);
        const int  hour   = two_digit_int(time, 1);
        const int  minute = two_digit_int(time, 4);
        DATETIME_CHECK_VALUE(time.size() >= 6 && (time[0] == 'T' || time[0] == ' ') &&
                                 time[3] == ':' && hour >= 0 && hour < 24 && minute >= 0 &&
                                 minute < 60,
            "Invalid ISO date-time: {}",
            str);
        int  second = 0;
        auto rest   = time.substr(6);
        if (rest.starts_with(':'))
        {
            second = two_digit_int(rest, 1);
            DATETIME_CHECK_VALUE(second >= 0 && second < 60, "Invalid ISO date-time: {}", str);
            rest.remove_prefix(3);
            if (rest.starts_with('.'))
            {
                rest.remove_prefix(1);
                const auto digits = rest.find_first_not_of("0123456789");
                DATETIME_CHECK_VALUE(
                    !rest.empty() && digits != 0, "Invalid ISO date-time: {}", str);
                rest.remove_prefix(std::min(digits, rest.size()));
            }
        }
        if (!rest.empty() && rest != "Z")
        {
            const int hours   = two_digit_int(rest, 1);
            const int minutes = two_digit_int(rest, rest.size() == 5 ? 3 : 4);
            DATETIME_CHECK_VALUE((rest.front() == '+' || rest.front() == '-') &&
                                     (rest.size() == 5 || (rest.size() == 6 && rest[3] == ':')) &&
                                     hours >= 0 && hours < 24 && minutes >= 0 && minutes < 60,
                "Invalid ISO date-time: {}",
                str);
        }
        date result{civil};
        result.seconds_ = hour * date_constant::SECONDS_PER_HOUR +
                          minute * date_constant::SECONDS_PER_MINUTE + second;
        return result;
    }

    // DDMonYYYY — e.g. "01Jan2024"
    if (str.size() == 9)
    {
        DATETIME_CHECK_VALUE(
            two_digit_int(str, 0) >= 0 && two_digit_int(str, 5) >= 0 && two_digit_int(str, 7) >= 0,
            "Invalid DDMonYYYY date: {}",
            str);
        if (auto ymd = try_chrono_parse(str, "%d%b%Y"))
        {
            return date{*ymd};
        }
        DATETIME_THROW_VALUE("Invalid DDMonYYYY date: {}", str);
    }

    // MonYYYY — e.g. "Jan2024"; first of the month
    if (str.size() == 7)
    {
        DATETIME_CHECK_VALUE(two_digit_int(str, 3) >= 0 && two_digit_int(str, 5) >= 0,
            "Invalid MonYYYY date: {}",
            str);
        if (auto ymd = try_chrono_parse("01" + std::string(str), "%d%b%Y"))
        {
            return date{*ymd};
        }
        DATETIME_THROW_VALUE("Invalid MonYYYY date: {}", str);
    }

    if (str.size() == 6)
    {
        return start_fwd(str);
    }

    // MonYY — e.g. "Jan24"; century supplied by ref_date
    if (str.size() == 5)
    {
        DATETIME_CHECK_VALUE(
            !ref_date.invalid(), "Reference date required for 2-digit year format");
        return parse_month_yy(str, 100 * (ref_date.year() / 100));
    }

    DATETIME_THROW_VALUE("Unrecognized date format: {}", str);
}

//-----------------------------------------------------------------------------
std::string date::to_string() const
{
    const auto civil = ymd();
    const int  y     = static_cast<int>(civil.year());
    if (y < 0 || y > 9999)
    {
        // Keep the generic formatter's sign and minimum-width rules.
        return format_date(*this, seconds_ == 0 ? "%Y-%m-%d" : "%Y-%m-%dT%H:%mi:%S");
    }
    std::string result(seconds_ == 0 ? "0000-00-00" : "0000-00-00T00:00:00");
    char*       out = result.data();
    write_pair(out, y / 100);
    write_pair(out + 2, y % 100);
    write_pair(out + 5, static_cast<unsigned>(civil.month()));
    write_pair(out + 8, static_cast<unsigned>(civil.day()));
    if (seconds_ != 0)
    {
        write_pair(out + 11, hour());
        write_pair(out + 14, minute());
        write_pair(out + 17, second());
    }
    return result;
}

//-----------------------------------------------------------------------------
bool date::is_date(const std::string& str)
{
    // Stricter than from_string: seconds required, optional exactly three
    // fractional digits, no zone or space separator.
    if ((str.size() != 10 && str.size() != 19 && str.size() != 23) || !iso_day(str).ok())
    {
        return false;
    }
    if (str.size() == 10)
    {
        return true;
    }
    const int hour   = two_digit_int(str, 11);
    const int minute = two_digit_int(str, 14);
    const int second = two_digit_int(str, 17);
    return str[10] == 'T' && str[13] == ':' && str[16] == ':' && hour >= 0 && hour < 24 &&
           minute >= 0 && minute < 60 && second >= 0 && second < 60 &&
           (str.size() == 19 ||
               (str[19] == '.' && two_digit_int(str, 20) >= 0 && str[22] >= '0' && str[22] <= '9'));
}

}  // namespace datetime

//-----------------------------------------------------------------------------
std::size_t std::hash<datetime::date>::operator()(const datetime::date& dt) const noexcept
{
    std::size_t seed = std::hash<int>()(dt.to_sys_days().time_since_epoch().count());
    datetime::hash_combine(seed, dt.hour());
    datetime::hash_combine(seed, dt.minute());
    datetime::hash_combine(seed, dt.second());
    return seed;
}

std::size_t std::hash<std::pair<datetime::date, datetime::date>>::operator()(
    const std::pair<datetime::date, datetime::date>& value) const noexcept
{
    return datetime::hash_pair(value);
}
