#pragma once

#include <cmath>
#include <cstddef>
#include <functional>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>

#include "common/datetime_export.h"
#include "common/constants.h"
#include "common/datetime_macros.h"
#include "datetime_enums.h"

#if DATETIME_HAS_THREE_WAY_COMPARISON
#include <compare>
#endif

namespace datetime
{
[[nodiscard]] inline constexpr bool is_almost_zero(double x) noexcept
{
    return std::fabs(x) <= std::numeric_limits<double>::epsilon();
}

/**
 * @brief Represents a date and time as a floating-point serial number.
 *
 * The datetime class stores dates and times as a double-precision floating-point
 * number where the integer part represents the number of days since a reference
 * date (typically January 1, 1900 in Excel format), and the fractional part
 * represents the time of day as a fraction of 24 hours.
 *
 * This representation allows for efficient date arithmetic and is compatible
 * with Excel's date system. The class provides various constructors, comparison
 * operators, and utility functions for date/time manipulation.
 *
 * @note The serial number format:
 *       - Integer part: days since reference date
 *       - Fractional part: time as fraction of day (0.5 = noon, 0.25 = 6 AM)
 */
class DATETIME_VISIBILITY datetime
{
public:
    /**
     * @brief Hash function for std::pair objects used with datetime.
     *
     * Provides a hash implementation for pairs that can be used in hash-based
     * containers like std::unordered_map when datetime is used as a key.
     */
    struct pair_hash
    {
        /**
         * @brief Hash operator for std::pair objects.
         *
         * @tparam T1 First type in the pair
         * @tparam T2 Second type in the pair
         * @param p The pair to hash
         * @return Hash value for the pair
         */
        template <class T1, class T2>
        std::size_t operator()(const std::pair<T1, T2>& p) const
        {
            return hash(p);
        }

        /**
         * @brief Static hash function for std::pair objects.
         *
         * @tparam T1 First type in the pair
         * @tparam T2 Second type in the pair
         * @param p The pair to hash
         * @return Hash value for the pair
         */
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

    /**
     * @brief Constructs a datetime from a double-precision serial number.
     *
     * @param data The serial number representing date and time (default: NaN for invalid date)
     * @note This is the primary constructor for datetime objects. The value
     *       represents days since the reference date with fractional time.
     *       Default value creates an invalid datetime.
     */
    DATETIME_FUNCTION_CONSTEXPR explicit datetime(
        double data = std::numeric_limits<double>::quiet_NaN()) noexcept
        : data_(data)
    {
    }

    /**
     * @brief Checks if this datetime represents an invalid date/time.
     *
     * @return true if the datetime is invalid (NaN or approximately zero)
     * @note Invalid datetimes are created with NaN or represent dates that
     *       cannot be properly processed. This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR bool invalid() const noexcept
    {
        return is_almost_zero(data_) || std::isnan(data_);
    };

    /**
     * @brief Gets the integer part of the serial number (days since reference).
     *
     * @return The number of whole days since the reference date as size_t
     * @note This truncates the fractional part, effectively giving midnight
     *       of the date. This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR size_t serial() const noexcept
    {
        return static_cast<size_t>(data_);
    }

    /**
     * @brief Gets the datetime as a floating-point number.
     *
     * @return The complete serial number as a double (days + time fraction)
     * @note This provides access to the raw internal representation.
     *       This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR double as_float() const noexcept { return data_; }

    /**
     * @brief Gets the fractional part representing the time of day.
     *
     * @return The time component as a fraction of 24 hours (0.0 to 0.999...)
     * @note 0.0 = midnight, 0.25 = 6 AM, 0.5 = noon, 0.75 = 6 PM
     *       This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR double day_fraction() const noexcept
    {
        return data_ - static_cast<double>(serial());
    }

    /**
     * @brief Determines the day of the week for this datetime.
     *
     * @return The day of the week as a week_day_enum value (1=Monday, 7=Sunday)
     * @note Uses modular arithmetic based on the serial number to calculate
     *       the weekday. This is a constexpr function for compile-time evaluation.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR week_day_enum week_day() const noexcept
    {
        const size_t n = (serial() - 1) % 7;
        return static_cast<week_day_enum>((n == 0) ? 7 : n);
    }

    /**
     * @brief Finds the most recent date that falls on the specified weekday.
     *
     * @param wd The target day of the week
     * @return A datetime representing the previous or same weekday
     * @note If this datetime already falls on the specified weekday, returns
     *       the same datetime. Otherwise, returns the most recent past date
     *       with that weekday. This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR datetime
    previous_or_same(week_day_enum wd) const noexcept
    {
        int diff = ((int)week_day() - (int)wd + 7) % 7;
        return (diff == 0) ? *this : datetime(data_ - diff);
    }

    /**
     * @brief Finds the next date that falls on the specified weekday.
     *
     * @param wd The target day of the week
     * @return A datetime representing the next or same weekday
     * @note If this datetime already falls on the specified weekday, returns
     *       the same datetime. Otherwise, returns the next future date
     *       with that weekday. This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR datetime
    next_or_same(week_day_enum wd) const noexcept
    {
        int diff = ((int)wd - (int)week_day() + 7) % 7;
        return (diff == 0) ? *this : datetime(data_ + diff);
    }

    /**
     * @brief Converts the datetime to a string representation.
     *
     * @return A string representation of the date in a standard format
     * @note The exact format depends on the implementation but typically
     *       follows ISO 8601 or a similar standard date format.
     */
    bool empty() const noexcept { return invalid(); }
    bool is_weekend() const noexcept { return week_day() == week_day_enum::SATURDAY || week_day() == week_day_enum::SUNDAY; }

    DATETIME_NODISCARD DATETIME_API std::string to_string() const;

    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    DATETIME_FUNCTION_CONSTEXPR datetime& operator=(T shift) noexcept
    {
        data_ = static_cast<double>(shift);
        return *this;
    }

    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    DATETIME_FUNCTION_CONSTEXPR datetime& operator+=(T shift) noexcept
    {
        data_ += static_cast<double>(shift);
        return *this;
    }
    DATETIME_FUNCTION_CONSTEXPR datetime& operator++() noexcept
    {
        ++data_;
        return *this;
    }
    DATETIME_FUNCTION_CONSTEXPR datetime& operator--() noexcept
    {
        --data_;
        return *this;
    }

    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR datetime operator+(T days) const noexcept
    {
        return datetime(data_ + static_cast<double>(days));
    }

    template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR datetime operator-(T days) const noexcept
    {
        return datetime(data_ - static_cast<double>(days));
    }

    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR double operator-(const datetime& rhs) const noexcept
    {
        return data_ - rhs.data_;
    };

#if DATETIME_HAS_THREE_WAY_COMPARISON
    DATETIME_NODISCARD constexpr std::partial_ordering operator<=>(const datetime& rhs) const noexcept
    {
        return data_ <=> rhs.data_;
    }
    DATETIME_NODISCARD constexpr bool operator==(const datetime& rhs) const noexcept = default;
#else
    bool operator<(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
    bool operator>(const datetime& rhs) const noexcept { return data_ > rhs.data_; }
    bool operator<=(const datetime& rhs) const noexcept { return data_ <= rhs.data_; }
    bool operator>=(const datetime& rhs) const noexcept { return data_ >= rhs.data_; }
    bool operator==(const datetime& rhs) const noexcept { return data_ == rhs.data_; }
    bool operator!=(const datetime& rhs) const noexcept { return data_ != rhs.data_; }
#endif

    DATETIME_FUNCTION_CONSTEXPR operator double() const noexcept { return data_; };

    datetime(const datetime&)                                   = default;
    datetime&                    operator=(const datetime&)     = default;
    datetime(datetime&&) noexcept  = default;
    datetime& operator=(datetime&&) noexcept = default;
    ~datetime()                                                 = default;

    friend std::ostream& operator<<(std::ostream& os, const datetime& dt);

private:
    double data_;
};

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
#if 1
        return std::hash<double>()(dt.as_float());
#else
        // For invalid dates, use a simple hash of the float value
        if (dt.invalid())
        {
            return std::hash<double>()(dt.as_float());
        }

        // Use a simple approximation to extract date components
        // This is much faster than creating a year_month_day object
        double data = dt.as_float();

        // Approximate year (1 year ≈ 365.25 days)
        int year = static_cast<int>(data / 365.25) + 1900;  // Rough estimate of year

        // Approximate day of year (0-365)
        double day_of_year_approx = std::fmod(data, 365.25);
        int    day_of_year        = static_cast<int>(day_of_year_approx);

        // Approximate month (0-11)
        int month = day_of_year / 30;  // Rough estimate of month

        // Approximate day of month (1-31)
        int day = day_of_year % 30 + 1;  // Rough estimate of day

        // Time component (fractional part)
        double time_part    = dt.day_fraction();
        int    milliseconds = 0;
        if (time_part > 0.0)
        {
            milliseconds = static_cast<int>(time_part * 24.0 * 60.0 * 60.0 * 1000.0);
        }

        std::size_t seed = 0;
        datetime::hash_combine(seed, year);
        datetime::hash_combine(seed, month);
        datetime::hash_combine(seed, day);
        if (milliseconds > 0)
        {
            datetime::hash_combine(seed, milliseconds);
        }

        return seed;
#endif
    }
};
}  // namespace std

namespace std
{
template <>
struct hash<std::pair<datetime::datetime, datetime::datetime>>
{
    size_t operator()(const std::pair<datetime::datetime, datetime::datetime>& value) const noexcept
    {
        return datetime::datetime::hash_pair(value);
    }
};
}
