#pragma once

#include <array>
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "DateModule.h"
#include "common/constants.h"
#include "common/macros.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/datetime_helper.h"

namespace quarisma
{
/**
 * @brief Represents a calendar date with year, month, and day components.
 *
 * The year_month_day class provides a convenient way to work with calendar dates,
 * offering conversion to/from datetime objects, date arithmetic, and various
 * date manipulation functions. It supports date validation, normalization,
 * and specialized operations like finding specific weekdays within months.
 *
 * @note This class uses 1-based indexing for months (1=January, 12=December)
 *       and days (1=first day of month).
 */
class year_month_day
{
    static constexpr int MILLIS_PER_MINUTE = 60000;     ///< Milliseconds in one minute
    static constexpr int MILLIS_PER_HOUR   = 3600000;   ///< Milliseconds in one hour
    static constexpr int MILLIS_PER_DAY    = 86400000;  ///< Milliseconds in one day

public:
    /**
     * @brief Default constructor creating an uninitialized date.
     *
     * Creates a year_month_day object with default values (0, 0, 0).
     * Use normalize() or assign valid values before using.
     */
    year_month_day() = default;

    /**
     * @brief Constructs a year_month_day from a datetime object.
     *
     * Converts a datetime serial number to its corresponding year, month, and day
     * components using Julian date conversion. Validates the resulting date components.
     *
     * @param d The datetime object to convert from
     * @throws Debug assertion if the resulting month or day values are invalid
     *
     * @note This constructor is noexcept but contains debug assertions that may
     *       terminate the program in debug builds if the datetime is invalid.
     */
    year_month_day(const datetime& d) noexcept : year(0), month(0), day(0)
    {
        datetime_helper::julian_date_to_dmy(static_cast<int>(d.serial()), day, month, year);

        QUARISMA_CHECK_DEBUG(month > 0 && month < 13, "wrong month", month);
        QUARISMA_CHECK_DEBUG(day > 0 && day <= month_length(), "wrong day", day);
    }

    /**
     * @brief Constructs a year_month_day with explicit year, month, and day values.
     *
     * Creates a date with the specified components. No validation is performed
     * in this constructor - use normalize() to handle invalid dates like Feb 30.
     *
     * @param y The year (e.g., 2023)
     * @param m The month (1-12, where 1=January, 12=December)
     * @param d The day of month (1-31, depending on the month)
     *
     * @note This constructor does not validate the date. Invalid dates like
     *       February 30th will be accepted but should be normalized.
     */
    year_month_day(int y, int m, int d) noexcept : year(y), month(m), day(d) {}

    /**
     * @brief Constructs a year_month_day from a string representation.
     *
     * Parses various date string formats to create a year_month_day object.
     * Supports multiple formats including ISO 8601, relative dates, and
     * business date conventions.
     *
     * @param str The string representation of the date
     * @param ref_date Optional reference date for relative date parsing
     * @throws quarisma::exception if the string format is invalid or unparseable
     *
     * @note Supported formats include "YYYY-MM-DD", "DD/MM/YYYY", relative
     *       dates like "today", "tomorrow", and tenor-based dates like "1M".
     */
    DATE_API year_month_day(std::string_view str, const datetime& ref_date = datetime());

    /**
     * @brief Normalizes the date by adjusting invalid day/month combinations.
     *
     * Handles overflow and underflow in day and month values. For example,
     * February 30th becomes March 2nd (or 1st in leap years), and month 13
     * becomes January of the next year.
     *
     * @note This function modifies the object in place and is noexcept.
     *       It's useful for date arithmetic that may result in invalid dates.
     */
    DATE_API void normalize() noexcept;

    /**
     * @brief Gets the year component of the date.
     *
     * @return The year as an integer (e.g., 2023)
     * @note This is a constexpr function for compile-time evaluation when possible.
     */
    QUARISMA_NODISCARD constexpr int Year() const noexcept { return year; }

    /**
     * @brief Gets the month component of the date with validation.
     *
     * @return The month as an integer (1-12, where 1=January, 12=December)
     * @throws Debug assertion if month is not in valid range [1, 12]
     *
     * @note In debug builds, this function validates the month value and
     *       may terminate the program if the month is invalid.
     */
    QUARISMA_NODISCARD int Month() const
    {
        QUARISMA_CHECK_DEBUG(month > 0 && month < 13, "wrong month", month);
        return month;
    }

    /**
     * @brief Gets the day component of the date with validation.
     *
     * @return The day of month as an integer (1-31, depending on the month)
     * @throws Debug assertion if day is not valid for the current month/year
     *
     * @note In debug builds, this function validates the day value against
     *       the current month and year, considering leap years.
     */
    QUARISMA_NODISCARD int Day() const
    {
        QUARISMA_CHECK_DEBUG(day > 0 && day <= month_length(), "wrong day", day);
        return day;
    }

    /**
     * @brief Converts the year_month_day to a datetime object.
     *
     * @return A datetime object representing the same date with time 00:00:00.000
     * @note This function is noexcept and uses Julian date conversion internally
     */
    QUARISMA_NODISCARD datetime to_datetime() const noexcept
    {
        auto d = static_cast<double>(datetime_helper::julian_date(day, month, year));

        return datetime(d);
    }

    /**
     * @brief Implicit conversion operator to datetime.
     *
     * Allows year_month_day objects to be used directly where datetime is expected.
     *
     * @return A datetime object representing the same date with time 00:00:00.000
     * @note This enables seamless integration with datetime-based APIs
     */
    QUARISMA_NODISCARD operator datetime() const noexcept
    {
        auto d = static_cast<double>(datetime_helper::julian_date(day, month, year));

        return datetime(d);
    }

    /**
     * @brief Determines the day of the week for this date using Zeller's congruence.
     *
     * Uses the mathematical algorithm known as Zeller's congruence to calculate
     * the day of the week for any given date in the Gregorian calendar.
     *
     * @return The day of the week as a week_day_enum value (1=Monday, 7=Sunday)
     * @note This is a constexpr function that can be evaluated at compile time.
     *       The algorithm handles the Gregorian calendar transition correctly.
     *
     * @see https://en.wikipedia.org/wiki/Zeller%27s_congruence
     */
    QUARISMA_NODISCARD constexpr week_day_enum week_day() const noexcept
    {
        int y = year;
        int m = month;

        // Adjust year and month for January and February
        if (m < 3)
        {
            y -= 1;
        }
        //https://en.wikipedia.org/wiki/Zeller%27s_congruence
        constexpr std::array<int, time::MONTHS_PER_YEAR> ZELLER_MONTH_VALUES = {
            0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};

        int dow = (y + y / 4 - y / 100 + y / 400 + ZELLER_MONTH_VALUES[m - 1] + day) % 7;

        return static_cast<quarisma::week_day_enum>((dow == 0) ? 7 : dow);
    }

    /**
     * @brief Gets the number of days in the current month.
     *
     * @param ignore_leap_years If true, treats February as always having 28 days
     * @return The number of days in this date's month (28-31)
     * @note Considers leap years for February unless ignore_leap_years is true.
     *       This is a constexpr function for compile-time evaluation.
     */
    QUARISMA_NODISCARD constexpr inline int month_length(
        bool ignore_leap_years = false) const noexcept
    {
        return datetime_helper::month_length(
            month, !ignore_leap_years && datetime_helper::is_leap_year(year));
    }

    /**
     * @brief Checks if this date is the last day of its month.
     *
     * @param ignore_leap_years If true, treats February as always having 28 days
     * @return true if the day component equals the maximum day for this month/year
     * @note This is a constexpr function that considers leap years unless disabled.
     */
    QUARISMA_NODISCARD constexpr inline bool is_end_of_month(
        bool ignore_leap_years = false) const noexcept
    {
        return (day == month_length(ignore_leap_years));
    }

    /**
     * @brief Creates a new date representing the last day of this date's month.
     *
     * @param ignore_leap_years If true, treats February as always having 28 days
     * @return A year_month_day object set to the last day of the current month/year
     * @note Returns a new object without modifying the current one.
     */
    QUARISMA_NODISCARD year_month_day end_of_month(bool ignore_leap_years = false) const noexcept
    {
        return year_month_day(year, month, month_length(ignore_leap_years));
    };

    /**
     * @brief Creates a new date representing the first day of this date's month.
     *
     * @return A year_month_day object set to the 1st day of the current month/year
     * @note Returns a new object without modifying the current one.
     */
    QUARISMA_NODISCARD inline year_month_day first_day_of_month() const noexcept
    {
        return year_month_day(year, month, 1);
    };

    /**
     * @brief Finds the nth occurrence of a specific weekday in this date's month.
     *
     * @param n The occurrence number (1=first, 2=second, etc.)
     * @param day_of_week The target day of the week
     * @return A year_month_day representing the nth occurrence of the weekday
     * @throws May throw if the nth occurrence doesn't exist in the month
     *
     * @note For example, nth_week_day_of_month(3, FRIDAY) finds the 3rd Friday
     *       of the current month. If n is negative, counts from the end.
     */
    DATE_API year_month_day nth_week_day_of_month(int n, quarisma::week_day_enum day_of_week) const;

    /**
     * @brief Finds the specified weekday on or before a given day of the month.
     *
     * @param month_day The target day of the month to search from
     * @param day_of_week The desired day of the week
     * @return A year_month_day representing the found date
     *
     * @note Searches backwards from month_day to find the most recent occurrence
     *       of the specified weekday within the same month.
     */
    DATE_API year_month_day
    on_or_before_weekday(int month_day, quarisma::week_day_enum day_of_week) const;

    /**
     * @brief Finds the specified weekday on or after a given day of the month.
     *
     * @param month_day The target day of the month to search from
     * @param day_of_week The desired day of the week
     * @return A year_month_day representing the found date
     *
     * @note Searches forwards from month_day to find the next occurrence
     *       of the specified weekday within the same month.
     */
    DATE_API year_month_day
    on_or_after_weekday(int month_day, quarisma::week_day_enum day_of_week) const;

    /**
     * @brief Finds the last occurrence of a specific weekday in this date's month.
     *
     * @param day_of_week The target day of the week
     * @return A year_month_day representing the last occurrence of the weekday
     *
     * @note This is equivalent to finding the 4th or 5th occurrence, whichever
     *       exists, of the specified weekday in the month.
     */
    DATE_API year_month_day last_week_day_of_month(quarisma::week_day_enum day_of_week) const;

    /**
     * @brief Calculates the number of whole months between this date and another.
     *
     * @param to The target date to calculate the difference to
     * @return The number of complete months between the dates (can be negative)
     * @note This function is noexcept and considers only complete months.
     *       Partial months are not counted.
     */
    QUARISMA_NODISCARD DATE_API int whole_months_between(const year_month_day& to) const noexcept;

    /**
     * @brief Converts the date to a string using the specified ISO format.
     *
     * @param format The ISO date format to use (default: ISO8601_DATE)
     * @return A string representation of the date
     *
     * @note Supports various ISO 8601 formats including date-only, datetime,
     *       and datetime with milliseconds.
     */
    QUARISMA_NODISCARD DATE_API std::string to_string(
        iso_date_enum format = iso_date_enum::ISO8601_DATE) const;

    /**
     * @brief Converts the date to a string using a custom format specification.
     *
     * @param format A format string specifying the desired output format
     * @return A string representation of the date according to the format
     *
     * @note Supports custom format strings with placeholders for year, month,
     *       day, and other date components.
     */
    QUARISMA_NODISCARD DATE_API std::string to_string(std::string_view format) const;

public:
    int month = 0;  ///< Month component (1-12, where 1=January, 12=December)
    int day   = 0;  ///< Day component (1-31, depending on the month)
    int year  = 0;  ///< Year component (e.g., 2023)
};
}  // namespace quarisma
