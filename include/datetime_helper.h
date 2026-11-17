#pragma once

#include <cassert>

#include <chrono>
#include <span>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "common/datetime_export.h"
#include "common/constants.h"
#include "common/datetime_macros.h"
#include "datetime.h"
#include "datetime_enums.h"

namespace datetime
{
class datetime;
class tenor;

/**
 * @brief Utility class providing static helper functions for date and time operations.
 *
 * The datetime_helper class contains a collection of static utility functions
 * for common date/time calculations, conversions, and validations. It provides
 * functionality for leap year calculations, month length determination, date
 * arithmetic with tenors, and specialized financial date calculations like
 * IMM (International Money Market) dates.
 *
 * All functions are static and the class is not meant to be instantiated.
 * Many functions are constexpr for compile-time evaluation when possible.
 */
class datetime_helper
{
    static inline constexpr std::array<int, 7> forward_weekend_days  = {5, 4, 3, 2, 1, 0, -1};
    static inline constexpr std::array<int, 7> backward_weekend_days = {-1, -2, -3, -4, -5, -6, -7};


    static inline constexpr std::array<int, 5> monday_days    = {0, 1, 2, 3, 4};
    static inline constexpr std::array<int, 5> tuesday_days   = {0, 1, 2, 3, 6};
    static inline constexpr std::array<int, 5> wednesday_days = {0, 1, 2, 5, 6};
    static inline constexpr std::array<int, 5> thursday_days  = {0, 1, 4, 5, 6};
    static inline constexpr std::array<int, 5> friday_days    = {0, 3, 4, 5, 6};
    static inline constexpr std::array<int, 5> saturday_days  = {-1, 2, 3, 4, 5};
    static inline constexpr std::array<int, 5> sunday_days    = {-2, 1, 2, 3, 4};


public:
    DATETIME_NODISCARD static inline constexpr int next_weekend_days(
        std::chrono::weekday day, bool forward_search) noexcept
    {
        const auto index = day.iso_encoding() - 1;  // Monday = 0 ... Sunday = 6
        return forward_search ? forward_weekend_days[index] : backward_weekend_days[index];
    }

    DATETIME_NODISCARD static constexpr std::array<int, 5> next_business_days(
        std::chrono::weekday day) noexcept
    {
        constexpr std::array<std::array<int, 5>, 7> by_weekday = {
            monday_days,
            tuesday_days,
            wednesday_days,
            thursday_days,
            friday_days,
            saturday_days,
            sunday_days};
        return by_weekday[day.iso_encoding() - 1];
    }


    /// Array containing the number of days in each month (non-leap year)
    static constexpr std::array<int, time::MONTHS_PER_YEAR> DAYS_IN_MONTH = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

public:
    /**
     * @brief Adds a tenor (time period) to a datetime.
     *
     * @param d The base datetime to add the tenor to
     * @param t The tenor to add (e.g., "3M", "1Y", "2W")
     * @param multiplier Optional multiplier for the tenor (default: 1)
     * @return A new datetime representing the result of the addition
     *
     * @note Handles month-based tenors correctly, accounting for varying month lengths
     *       and leap years. Day-based tenors are added as simple numeric additions.
     */
    DATETIME_NODISCARD DATETIME_API static datetime add_tenor(
        const datetime& d, const tenor& t, int multiplier = 1);

    /**
     * @brief Determines if a given year is a leap year.
     *
     * @param year The year to check
     * @return true if the year is a leap year according to Gregorian calendar rules
     *
     * @note Uses the standard leap year algorithm:
     *       - Divisible by 4: leap year
     *       - Divisible by 100: not a leap year
     *       - Divisible by 400: leap year
     *       This is a constexpr function for compile-time evaluation.
     */
    DATETIME_NODISCARD static inline constexpr bool is_leap_year(long year) noexcept
    {
        return std::chrono::year{static_cast<int>(year)}.is_leap();
    }

    /**
     * @brief Gets the number of days in a specific month.
     *
     * @param month The month number (1-12, where 1=January, 12=December)
     * @param leap_year Whether to consider the year as a leap year
     * @return The number of days in the month (28-31), or 0 for invalid months
     *
     * @note February returns 29 days if leap_year is true, 28 otherwise.
     *       This is a constexpr function for compile-time evaluation.
     */
    DATETIME_NODISCARD static inline constexpr int month_length(int month, bool leap_year) noexcept
    {
        if (month < 1 || month > time::MONTHS_PER_YEAR)
            return 0;
        return (month == 2 && leap_year) ? 29 : DAYS_IN_MONTH[month - 1];
    }

    /**
     * @brief Validates if a string represents a valid date format.
     *
     * @param str The string to validate
     * @return true if the string can be parsed as a valid date
     *
     * @note Supports various date formats including ISO 8601, common regional
     *       formats, and relative date expressions.
     */
    DATETIME_NODISCARD DATETIME_API static bool is_date(const std::string& str);

    /**
     * @brief Determines if a date falls on a weekend according to the specified weekend type.
     *
     * @param date The datetime to check
     * @param weekend_type The weekend configuration to use
     * @return true if the date is a weekend day according to the weekend type
     *
     * @note Different weekend types support various cultural weekend patterns:
     *       - NONE: No weekends (all days are business days)
     *       - SATURDAY: Only Saturday is a weekend
     *       - SUNDAY: Only Sunday is a weekend
     *       - SATURDAY_SUNDAY: Both Saturday and Sunday are weekends
     *       - FRIDAY_SATURDAY: Friday and Saturday are weekends
     *       - THURSDAY_FRIDAY: Thursday and Friday are weekends
     *       - And various other combinations for different cultural contexts
     *       This is a constexpr function for compile-time evaluation.
     */
    DATETIME_NODISCARD static DATETIME_FUNCTION_CONSTEXPR bool is_weekend(
        const datetime& date, weekend_type_enum weekend_type)
    {
        std::chrono::weekday day = date.weekday();

        switch (weekend_type)
        {
        case weekend_type_enum::SATURDAY_SUNDAY:
            return day == std::chrono::Saturday || day == std::chrono::Sunday;
        case weekend_type_enum::NONE:
            return false;
        case weekend_type_enum::FRIDAY_SATURDAY:
            return day == std::chrono::Friday || day == std::chrono::Saturday;
        case weekend_type_enum::SATURDAY:
            return day == std::chrono::Saturday;
        case weekend_type_enum::SUNDAY:
            return day == std::chrono::Sunday;
        case weekend_type_enum::THURSDAY_FRIDAY:
            return day == std::chrono::Thursday || day == std::chrono::Friday;
        case weekend_type_enum::FRIDAY_SATURDAY_SUNDAY:
            return day == std::chrono::Sunday || day == std::chrono::Friday ||
                   day == std::chrono::Saturday;
        case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY:
            return day == std::chrono::Thursday || day == std::chrono::Friday ||
                   day == std::chrono::Saturday;
        case weekend_type_enum::THURSDAY_FRIDAY_SUNDAY:
            return day == std::chrono::Thursday || day == std::chrono::Friday ||
                   day == std::chrono::Sunday;
        case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
            return day == std::chrono::Thursday || day == std::chrono::Friday ||
                   day == std::chrono::Saturday || day == std::chrono::Sunday;
        default:
            DATETIME_THROW("error");
        }
    }

    DATETIME_API static std::pair<datetime, datetime> date_bracket(
        const datetime& d, const tenor& frequency, int day_of_month);

    DATETIME_NODISCARD static inline constexpr bool is_same_day(int d, int roll_day) noexcept
    {
        return static_cast<unsigned>(datetime(d).ymd().day()) == static_cast<unsigned>(roll_day);
    }

#ifndef __DATETIME_WRAP__

    DATETIME_API static void merge_dates(
        const std::vector<datetime>& array1,
        const std::vector<datetime>& array2,
        std::vector<datetime>&       ret);

    DATETIME_API static void index_subset_dates(
        const std::vector<datetime>& subset_dates,
        const std::vector<datetime>& dates,
        std::vector<size_t>&         indices);

    DATETIME_API static void interpolate_from_subset_dates(
        const std::vector<datetime>& dates,
        const std::vector<datetime>& subset_dates,
        std::vector<size_t>&         indices);

    DATETIME_API static size_t find_index(
        const datetime& t, std::span<const datetime> model_dates, bool right) noexcept;

    //left=true: t is in [model_dates[k-1], model_dates[k][ then return k-1
    //left=false: t is in ]model_dates[k-1], model_dates[k]] then return k
    DATETIME_API static size_t date_offset(
        const datetime& t, const std::vector<datetime>& model_dates, bool left = true);

#endif

private:
    DATETIME_DELETE_CLASS(datetime_helper);
};
}  // namespace datetime
