#pragma once

#include <chrono>
#include <compare>
#include <concepts>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "common/datetime_export.h"
#include "common/constants.h"
#include "common/datetime_macros.h"
#include "datetime_enums.h"

namespace datetime
{
/// "No weekday" marker for rules whose weekday is not set (std::chrono::weekday{8}.ok() is false).
inline constexpr std::chrono::weekday invalid_weekday{8};

/**
 * @brief Calendar date backed by std::chrono::sys_days.
 *
 * Thin value wrapper that keeps the historical datetime API (serial numbers,
 * invalid sentinel, integer day arithmetic) while storing a
 * std::chrono::sys_days. It converts implicitly to and from sys_days and
 * from std::chrono::year_month_day, so chrono algorithms can be used directly.
 *
 * Legacy serial numbers use the Excel/OLE epoch: serial 0 is 1899-12-30 and
 * serial 25569 is 1970-01-01 (exact for every date from 1900-03-01 onwards).
 * Time of day is not represented; fractional serials are truncated.
 */
class DATETIME_VISIBILITY datetime
{
public:
    using sys_days = std::chrono::sys_days;
    using days     = std::chrono::days;

    /// Serial number of the chrono epoch (1970-01-01).
    static constexpr int serial_epoch_offset = 25569;

    struct pair_hash
    {
        template <class T1, class T2>
        std::size_t operator()(const std::pair<T1, T2>& p) const
        {
            return hash_pair(p);
        }

        template <class T1, class T2>
        static std::size_t hash(const std::pair<T1, T2>& p)
        {
            return datetime::hash_pair(p);
        }
    };

    template <class T>
    static void hash_combine(std::size_t& seed, const T& value) noexcept
    {
        seed ^= std::hash<T>{}(value) + 0x9e3779b9u + (seed << 6) + (seed >> 2);
    }

    template <class T1, class T2>
    static std::size_t hash_pair(const std::pair<T1, T2>& p) noexcept
    {
        std::size_t seed = std::hash<T1>{}(p.first);
        hash_combine(seed, p.second);
        return seed;
    }

    /// Invalid (empty) date.
    constexpr datetime() noexcept = default;

    /// Wraps a chrono day point.
    constexpr datetime(sys_days d) noexcept : days_(d) {}  // NOLINT(google-explicit-constructor)

    /**
     * @brief Converts a chrono civil date.
     *
     * A day past the end of the month rolls into the next month (chrono
     * semantics); an invalid year or month yields an invalid datetime.
     */
    constexpr datetime(const std::chrono::year_month_day& ymd) noexcept  // NOLINT(google-explicit-constructor)
        : days_(ymd.year().ok() && ymd.month().ok() ? sys_days{ymd} : invalid_days())
    {
    }

    /**
     * @brief Builds a date from integer components, rolling over out-of-range
     * months and days: (2020, 13, 1) is 2021-01-01, (2020, 3, 0) is 2020-02-29.
     */
    constexpr datetime(int y, int m, int d) noexcept : days_(from_civil(y, m, d)) {}

    /// Legacy serial number constructor. NaN and 0 produce an invalid date.
    template <typename T>
        requires std::is_arithmetic_v<T>
    constexpr explicit datetime(T serial) noexcept : days_(from_serial(serial))
    {
    }

    DATETIME_NODISCARD constexpr bool invalid() const noexcept { return days_ == invalid_days(); }
    DATETIME_NODISCARD constexpr bool empty() const noexcept { return invalid(); }

    DATETIME_NODISCARD constexpr sys_days to_sys_days() const noexcept { return days_; }
    constexpr operator sys_days() const noexcept { return days_; }  // NOLINT(google-explicit-constructor)

    DATETIME_NODISCARD constexpr std::chrono::year_month_day ymd() const noexcept
    {
        return std::chrono::year_month_day{days_};
    }

    DATETIME_NODISCARD constexpr std::chrono::weekday weekday() const noexcept
    {
        return std::chrono::weekday{days_};
    }

    /// Legacy serial number (days since 1899-12-30).
    DATETIME_NODISCARD constexpr int serial() const noexcept
    {
        return days_.time_since_epoch().count() + serial_epoch_offset;
    }

    /// Legacy accessor: serial number as a double (always a whole number).
    DATETIME_NODISCARD constexpr double as_float() const noexcept
    {
        return static_cast<double>(serial());
    }

    DATETIME_NODISCARD constexpr bool is_weekend() const noexcept
    {
        const auto wd = weekday();
        return wd == std::chrono::Saturday || wd == std::chrono::Sunday;
    }

    /// Most recent date (including this one) falling on @p wd.
    DATETIME_NODISCARD constexpr datetime previous_or_same(std::chrono::weekday wd) const noexcept
    {
        return invalid() ? *this : datetime{days_ - (weekday() - wd)};
    }

    /// Next date (including this one) falling on @p wd.
    DATETIME_NODISCARD constexpr datetime next_or_same(std::chrono::weekday wd) const noexcept
    {
        return invalid() ? *this : datetime{days_ + (wd - weekday())};
    }

    DATETIME_NODISCARD DATETIME_API std::string to_string() const;

    /// Parses a date string; same formats as parse_date().
    DATETIME_NODISCARD DATETIME_API static datetime from_string(std::string_view str);
    DATETIME_NODISCARD DATETIME_API static datetime from_string(
        std::string_view str, const datetime& ref_date);

    constexpr datetime& operator+=(days n) noexcept
    {
        if (!invalid())
        {
            days_ += n;
        }
        return *this;
    }
    constexpr datetime& operator-=(days n) noexcept { return *this += -n; }

    template <std::integral T>
    constexpr datetime& operator+=(T n) noexcept
    {
        return *this += days{static_cast<int>(n)};
    }
    template <std::integral T>
    constexpr datetime& operator-=(T n) noexcept
    {
        return *this -= days{static_cast<int>(n)};
    }

    constexpr datetime& operator++() noexcept { return *this += days{1}; }
    constexpr datetime& operator--() noexcept { return *this -= days{1}; }
    constexpr datetime  operator++(int) noexcept
    {
        auto tmp = *this;
        ++*this;
        return tmp;
    }
    constexpr datetime operator--(int) noexcept
    {
        auto tmp = *this;
        --*this;
        return tmp;
    }

    DATETIME_NODISCARD constexpr datetime operator+(days n) const noexcept
    {
        auto tmp = *this;
        return tmp += n;
    }
    DATETIME_NODISCARD constexpr datetime operator-(days n) const noexcept
    {
        auto tmp = *this;
        return tmp -= n;
    }
    template <std::integral T>
    DATETIME_NODISCARD constexpr datetime operator+(T n) const noexcept
    {
        return *this + days{static_cast<int>(n)};
    }
    template <std::integral T>
    DATETIME_NODISCARD constexpr datetime operator-(T n) const noexcept
    {
        return *this - days{static_cast<int>(n)};
    }

    /// Signed number of days from @p rhs to this date.
    DATETIME_NODISCARD constexpr days operator-(const datetime& rhs) const noexcept
    {
        return days_ - rhs.days_;
    }

    DATETIME_NODISCARD constexpr auto operator<=>(const datetime&) const noexcept = default;
    DATETIME_NODISCARD constexpr bool operator==(const datetime&) const noexcept  = default;


private:
    static constexpr sys_days invalid_days() noexcept
    {
        return sys_days{days{std::numeric_limits<days::rep>::min()}};
    }

    static constexpr int floor_div(int a, int b) noexcept
    {
        return a / b - static_cast<int>((a % b != 0) && ((a < 0) != (b < 0)));
    }

    static constexpr sys_days from_civil(int y, int m, int d) noexcept
    {
        const int months_from_jan = m - 1;
        const int year_shift      = floor_div(months_from_jan, 12);
        const auto month_index    = static_cast<unsigned>(months_from_jan - 12 * year_shift + 1);
        return sys_days{
                   std::chrono::year{y + year_shift} / std::chrono::month{month_index} /
                   std::chrono::day{1}} +
               days{d - 1};
    }

    template <typename T>
    static constexpr sys_days from_serial(T serial) noexcept
    {
        if constexpr (std::is_floating_point_v<T>)
        {
            if (serial != serial || serial == T{0})  // NaN or zero
            {
                return invalid_days();
            }
            auto whole = static_cast<int>(serial);
            if (static_cast<T>(whole) > serial)  // floor for negative fractions
            {
                --whole;
            }
            return sys_days{days{whole - serial_epoch_offset}};
        }
        else
        {
            if (serial == T{0})
            {
                return invalid_days();
            }
            return sys_days{days{static_cast<int>(serial) - serial_epoch_offset}};
        }
    }

    sys_days days_{invalid_days()};
};

// ----------------------------------------------------------------------------
// Helpers on std::chrono::year_month_day (no direct chrono equivalent).
// Weekday rules (nth / last / before / after a weekday) are
// business_day_convention classes.
// ----------------------------------------------------------------------------

/// Integer accessors for chrono civil dates.
DATETIME_NODISCARD constexpr int year_of(const std::chrono::year_month_day& d) noexcept
{
    return static_cast<int>(d.year());
}
DATETIME_NODISCARD constexpr int month_of(const std::chrono::year_month_day& d) noexcept
{
    return static_cast<int>(static_cast<unsigned>(d.month()));
}
DATETIME_NODISCARD constexpr int day_of(const std::chrono::year_month_day& d) noexcept
{
    return static_cast<int>(static_cast<unsigned>(d.day()));
}

/**
 * @brief Builds a civil date from integer components, rolling over
 * out-of-range months and days (same rules as datetime(int, int, int)).
 */
DATETIME_NODISCARD constexpr std::chrono::year_month_day make_ymd(int y, int m, int d) noexcept
{
    return datetime(y, m, d).ymd();
}

/// Number of days in the month of @p d; February has 28 days if @p ignore_leap_years.
DATETIME_NODISCARD constexpr int month_length(
    const std::chrono::year_month_day& d, bool ignore_leap_years = false) noexcept
{
    if (ignore_leap_years && d.month() == std::chrono::February)
    {
        return 28;
    }
    return static_cast<int>(static_cast<unsigned>((d.year() / d.month() / std::chrono::last).day()));
}

DATETIME_NODISCARD constexpr bool is_end_of_month(
    const std::chrono::year_month_day& d, bool ignore_leap_years = false) noexcept
{
    return day_of(d) == month_length(d, ignore_leap_years);
}

DATETIME_NODISCARD constexpr std::chrono::year_month_day end_of_month(
    const std::chrono::year_month_day& d, bool ignore_leap_years = false) noexcept
{
    return d.year() / d.month() /
           std::chrono::day{static_cast<unsigned>(month_length(d, ignore_leap_years))};
}

DATETIME_NODISCARD constexpr std::chrono::year_month_day first_day_of_month(
    const std::chrono::year_month_day& d) noexcept
{
    return d.year() / d.month() / std::chrono::day{1};
}

/**
 * @brief Parses "MonYY", "MonYYYY", "DDMonYYYY", "YYYY-MM-DD",
 * "YYYY-MM-DDTHH:MM:SS" or "YYYY-MM-DDTHH:MM:SS.mmm" (time is ignored).
 *
 * @param ref_date Supplies the century for the two-digit "MonYY" form.
 * @throws std::runtime_error on malformed input.
 */
DATETIME_NODISCARD DATETIME_API std::chrono::year_month_day parse_date(
    std::string_view str, const datetime& ref_date = datetime());

DATETIME_NODISCARD DATETIME_API std::string format_date(
    const std::chrono::year_month_day& d, iso_date_enum format = iso_date_enum::ISO8601_DATE);

/// Formats with %Y, %m, %d, %b (Jan) and %B (January); other specifiers pass through.
DATETIME_NODISCARD DATETIME_API std::string format_date(
    const std::chrono::year_month_day& d, std::string_view format);
inline std::ostream& operator<<(std::ostream& os, const datetime& dt)
{
    os << dt.to_string();
    return os;
}

}  // namespace datetime

namespace std
{
template <>
struct hash<datetime::datetime>
{
    std::size_t operator()(const datetime::datetime& dt) const noexcept
    {
        return std::hash<int>()(dt.to_sys_days().time_since_epoch().count());
    }
};

template <>
struct hash<std::pair<datetime::datetime, datetime::datetime>>
{
    size_t operator()(const std::pair<datetime::datetime, datetime::datetime>& value) const noexcept
    {
        return datetime::datetime::hash_pair(value);
    }
};
}  // namespace std
