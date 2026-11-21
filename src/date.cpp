#include "date.h"
#include "common/constants.h"
#include "common/datetime_macros.h"
#include "common/hash.h"
#include "tenor.h"

#include <algorithm>
#include <iomanip>
#include <iterator>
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
    return std::chrono::sys_days{
               std::chrono::year{y + year_shift} / std::chrono::month{month_index} /
               std::chrono::day{1}} +
           std::chrono::days{d - 1};
}
}  // namespace

//-----------------------------------------------------------------------------
// Construction
//-----------------------------------------------------------------------------
date::date(sys_days d) noexcept : days_(d) {}

date::date(const std::chrono::year_month_day& ymd) noexcept
    : days_(ymd.year().ok() && ymd.month().ok() ? sys_days{ymd} : invalid_days_)
{
}

date::date(int y, int m, int d) noexcept : days_(from_civil(y, m, d)) {}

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
    return date{ymd.year() / ymd.month() / std::chrono::day{1}};
}

date date::end_of_month(bool ignore_leap_years) const noexcept
{
    return with_day(time::MAX_DAYS_PER_MONTH, ignore_leap_years);
}

date date::with_day(int day_of_month, bool ignore_leap_years) const noexcept
{
    if (invalid())
    {
        return *this;
    }
    const auto ymd     = this->ymd();
    const int  clamped = std::clamp(day_of_month, 1, days_in_month(ignore_leap_years));
    return date{ymd.year() / ymd.month() / std::chrono::day{static_cast<unsigned>(clamped)}};
}

date date::nth_weekday(int n, std::chrono::weekday wd) const noexcept
{
    if (invalid() || n < 1 || n > 5 || !wd.ok())
    {
        return {};
    }
    const auto ymd = this->ymd();
    const auto ymw = ymd.year() / ymd.month() / wd[static_cast<unsigned>(n)];
    return ymw.ok() ? date{sys_days{ymw}} : date{};
}

date date::last_weekday(std::chrono::weekday wd) const noexcept
{
    if (invalid() || !wd.ok())
    {
        return {};
    }
    const auto ymd = this->ymd();
    return date{sys_days{ymd.year() / ymd.month() / std::chrono::weekday_last{wd}}};
}

date date::previous_or_same(std::chrono::weekday wd) const noexcept
{
    return invalid() ? *this : date{days_ - (weekday() - wd)};
}

date date::next_or_same(std::chrono::weekday wd) const noexcept
{
    return invalid() ? *this : date{days_ + (wd - weekday())};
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
    return date{ym / std::min(ymd.day(), (ym / std::chrono::last).day())};
}

date date::add_years(int n) const noexcept
{
    return add_months(time::MONTHS_PER_YEAR * n);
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
    if (m < 1 || m > time::MONTHS_PER_YEAR)
    {
        return 0;
    }
    return last_day_of(std::chrono::year{y} / std::chrono::month{static_cast<unsigned>(m)});
}

int date::leap_days_between(const date& from, const date& to) noexcept
{
    return leap_days_through(to) - leap_days_through(from);
}

//-----------------------------------------------------------------------------
// Free functions
//-----------------------------------------------------------------------------
int year_of(const std::chrono::year_month_day& d) noexcept
{
    return static_cast<int>(d.year());
}

int month_of(const std::chrono::year_month_day& d) noexcept
{
    return static_cast<int>(static_cast<unsigned>(d.month()));
}

int day_of(const std::chrono::year_month_day& d) noexcept
{
    return static_cast<int>(static_cast<unsigned>(d.day()));
}

std::chrono::year_month_day make_ymd(int y, int m, int d) noexcept
{
    return date(y, m, d).ymd();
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
    oss << std::setfill('0');

    std::string adjusted_format(format.data(), format.size());
    std::regex  time_pattern("(%[Hh]):([a-zA-Z]+):(%[Ss])");
    adjusted_format = std::regex_replace(adjusted_format, time_pattern, "$1:%mi:$3");

    const int year  = d.year();
    const int month = d.month();
    const int day   = d.day();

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
    DATETIME_UNUSED const int y = invalid() ? 0 : year();

    switch (t.unit())
    {
    case tenor_unit_enum::MONTH:
        DATETIME_CHECK_DEBUG(y + n / 12 >= 1900 && y + n / 12 <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        return add_months(n);
    case tenor_unit_enum::DAY:
        DATETIME_CHECK_DEBUG(y + n / 366 >= 1899 && y + n / 366 <= 3000,
            "Resulting date would be outside valid range");
        return *this + n;
    case tenor_unit_enum::WEEK:
        DATETIME_CHECK_DEBUG(y + 7 * n / 366 >= 1899 && y + 7 * n / 366 <= 3000,
            "Resulting date would be outside valid range");
        return *this + std::chrono::weeks{n};
    case tenor_unit_enum::YEAR:
        DATETIME_CHECK_DEBUG(y + n >= 1900 && y + n <= 3000,
            "Resulting year would be outside valid range [1900, 3000]");
        return add_years(n);
    default:
        DATETIME_THROW("date + tenor: unsupported tenor unit ", static_cast<int>(t.unit()));
    }
}

date date::operator-(const tenor& t) const
{
    return *this + (-t);
}

//-----------------------------------------------------------------------------
date date::from_string(std::string_view str)
{
    return from_string(str, date());
}

//-----------------------------------------------------------------------------
date date::from_string(std::string_view str, const date& ref_date)
{
    DATETIME_CHECK(!str.empty(), "Date string cannot be empty");

    // ISO 8601: YYYY-MM-DD, optionally followed by a time (validated, then ignored):
    // 'T' or ' ', HH:MM[:SS[.fff…]], then an optional 'Z' or ±HH:MM offset.
    // Anything else after the date is rejected, so "2026-11-21garbage" throws.
    if (str.size() >= 10 && str[4] == '-' && str[7] == '-')
    {
        if (str.size() > 10)
        {
            static const std::regex time_suffix(
                R"([T ]\d{2}:\d{2}(:\d{2}(\.\d+)?)?(Z|[+-]\d{2}:?\d{2})?)");
            const std::string suffix(str.substr(10));
            DATETIME_CHECK(std::regex_match(suffix, time_suffix), "Invalid ISO date-time: ", str);
        }
        if (auto ymd = try_chrono_parse(str.substr(0, 10), "%Y-%m-%d"))
        {
            return date{*ymd};
        }
        DATETIME_THROW("Invalid ISO date: ", str.substr(0, 10));
    }

    // DDMonYYYY — e.g. "01Jan2024"
    if (str.size() == 9)
    {
        if (auto ymd = try_chrono_parse(str, "%d%b%Y"))
        {
            return date{*ymd};
        }
        DATETIME_THROW("Invalid DDMonYYYY date: ", str);
    }

    // MonYYYY — e.g. "Jan2024"; first of the month
    if (str.size() == 7)
    {
        if (auto ymd = try_chrono_parse("01" + std::string(str), "%d%b%Y"))
        {
            return date{*ymd};
        }
        DATETIME_THROW("Invalid MonYYYY date: ", str);
    }

    // MonYY — e.g. "Jan24"; century supplied by ref_date
    if (str.size() == 5)
    {
        DATETIME_CHECK(!ref_date.invalid(), "Reference date required for 2-digit year format");
        const int two_digit = two_digit_int(str, 3);
        DATETIME_CHECK(two_digit >= 0, "Invalid 2-digit year in MonYY date: ", str);
        const int         year = 100 * (ref_date.year() / 100) + two_digit;
        const std::string full = "01" + std::string(str.substr(0, 3)) + std::to_string(year);
        if (auto ymd = try_chrono_parse(full, "%d%b%Y"))
        {
            return date{*ymd};
        }
        DATETIME_THROW("Invalid MonYY date: ", str);
    }

    DATETIME_THROW("Unrecognized date format: ", str);
}

//-----------------------------------------------------------------------------
std::string date::to_string() const
{
    return format_date(*this, "%Y-%m-%d");
}

//-----------------------------------------------------------------------------
bool date::is_date(const std::string& str)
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

        if (sscanf(  // NOLINT(bugprone-unchecked-string-to-number-conversion)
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
            if (month < 1 || month > time::MONTHS_PER_YEAR) {
                return false;
}

if (day < 1 || day > date::days_in_month(year, month))
{
    return false;
}

            if ((str.find('T') != std::string::npos) &&
                ((hour < 0 || hour > 23) || (minute < 0 || minute > 59) ||
                 (second < 0 || second > 59) || (millis < 0 || millis > 999))) {
                return false;
}

            return true;
        }
    }

    return false;
}

//-----------------------------------------------------------------------------
namespace
{
size_t get_index(const std::vector<date>& dates, const date& d, size_t start)
{
    auto it = std::find(dates.begin() + start, dates.end(), d);  //NOLINT
    return std::distance(dates.begin(), it);
}
}  // namespace

//-----------------------------------------------------------------------------
std::pair<date, date> date_bracket(const date& d, const tenor& frequency, int day_of_month)
{
    const int  month = d.month();
    const int  year  = d.year();
    int        startMonth;
    int        endMonth;

    if (frequency.unit() == tenor_unit_enum::YEAR)
    {
        startMonth = 1;
        endMonth   = 12;
    }
    else if (frequency.unit() == tenor_unit_enum::MONTH)
    {
        const int n = frequency.n();

        if (n == 1)
        {
            startMonth = endMonth = month;
        }
        else if (n == 3)
        {
            startMonth = ((month - 1) / 3) * 3 + 1;
            endMonth   = startMonth + 2;
        }
        else if (n == 6)
        {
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
    const date endDate = day_of_month == 1 ? date{year, endMonth, 1}.end_of_month()
                                           : date{year, endMonth, day_of_month - 1};

    return std::make_pair(startDate, endDate);
}

#ifndef __DATETIME_WRAP__

//-----------------------------------------------------------------------------
void merge_dates(
    const std::vector<date>& array1,
    const std::vector<date>& array2,
    std::vector<date>&       ret)
{
    if (!array1.empty()) {
        ret.insert(ret.end(), array1.begin(), array1.end());
}
    if (!array2.empty()) {
        ret.insert(ret.end(), array2.begin(), array2.end());
}

    std::sort(ret.begin(), ret.end());
    ret.erase(std::unique(ret.begin(), ret.end()), ret.end());
}

//-----------------------------------------------------------------------------
void index_subset_dates(
    const std::vector<date>& subset_dates,
    const std::vector<date>& dates,
    std::vector<size_t>&     indices)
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
void interpolate_from_subset_dates(
    const std::vector<date>& dates,
    const std::vector<date>& subset_dates,
    std::vector<size_t>&     indices)
{
    indices.clear();
    indices.reserve(dates.size() + 1);

    for (const auto& d : dates)
    {
        if (d < subset_dates.front()) {
            indices.push_back(0);
        } else if (d >= subset_dates.back()) {
            indices.push_back(subset_dates.size() - 1);
        } else
        {
            auto iter = std::lower_bound(subset_dates.begin(), subset_dates.end(), d);
            indices.push_back(std::distance(subset_dates.begin(), iter));
        }
    }
    indices.push_back(subset_dates.size() - 1);
}

//-----------------------------------------------------------------------------
size_t find_index(const date& t, std::span<const date> model_dates, bool right) noexcept
{
    if (t < model_dates.front()) {
        return 0UL;
}

    if (model_dates.back() <= t) {
        return model_dates.size() - 1UL;
}

    auto offset = static_cast<size_t>(
        std::upper_bound(model_dates.begin(), model_dates.end(), t) - model_dates.begin());

    return right ? offset : offset - 1;
}

//-----------------------------------------------------------------------------
size_t date_offset(const date& t, const std::vector<date>& model_dates, bool left)
{
    if (t <= model_dates.front()) {
        return 0UL;
}

    if (t >= model_dates.back()) {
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

#endif  // __DATETIME_WRAP__

}  // namespace datetime

//-----------------------------------------------------------------------------
std::size_t std::hash<datetime::date>::operator()(const datetime::date& dt) const noexcept
{
    return std::hash<int>()(dt.to_sys_days().time_since_epoch().count());
}

std::size_t std::hash<std::pair<datetime::date, datetime::date>>::operator()(
    const std::pair<datetime::date, datetime::date>& value) const noexcept
{
    return datetime::hash_pair(value);
}
