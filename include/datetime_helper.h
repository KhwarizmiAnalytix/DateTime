#include <span>
#pragma once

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
        week_day_type day, bool forward_search) noexcept
    {
        int index = static_cast<int>(day) - 1;  // Assuming week_day_type is 1-based
        return forward_search ? forward_weekend_days[index] : backward_weekend_days[index];
    }

    DATETIME_NODISCARD static constexpr std::array<int, 5> next_business_days(
        week_day_type day) noexcept
    {
        switch (day)
        {
        case week_day_type::MONDAY:
            return monday_days;
        case week_day_type::TUESDAY:
            return tuesday_days;
        case week_day_type::WEDNESDAY:
            return wednesday_days;
        case week_day_type::THURSDAY:
            return thursday_days;
        case week_day_type::FRIDAY:
            return friday_days;
        case week_day_type::SATURDAY:
            return saturday_days;
        default:  // SUNDAY
            return sunday_days;
        }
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
        return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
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
        week_day_enum day = date.week_day();

        switch (weekend_type)
        {
        case weekend_type_enum::SATURDAY_SUNDAY:
            return day == week_day_enum::SATURDAY || day == week_day_enum::SUNDAY;
        case weekend_type_enum::NONE:
            return false;
        case weekend_type_enum::FRIDAY_SATURDAY:
            return day == week_day_enum::FRIDAY || day == week_day_enum::SATURDAY;
        case weekend_type_enum::SATURDAY:
            return day == week_day_enum::SATURDAY;
        case weekend_type_enum::SUNDAY:
            return day == week_day_enum::SUNDAY;
        case weekend_type_enum::THURSDAY_FRIDAY:
            return day == week_day_enum::THURSDAY || day == week_day_enum::FRIDAY;
        case weekend_type_enum::FRIDAY_SATURDAY_SUNDAY:
            return day == week_day_enum::SUNDAY || day == week_day_enum::FRIDAY ||
                   day == week_day_enum::SATURDAY;
        case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY:
            return day == week_day_enum::THURSDAY || day == week_day_enum::FRIDAY ||
                   day == week_day_enum::SATURDAY;
        case weekend_type_enum::THURSDAY_FRIDAY_SUNDAY:
            return day == week_day_enum::THURSDAY || day == week_day_enum::FRIDAY ||
                   day == week_day_enum::SUNDAY;
        case weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY:
            return day == week_day_enum::THURSDAY || day == week_day_enum::FRIDAY ||
                   day == week_day_enum::SATURDAY || day == week_day_enum::SUNDAY;
        default:
            DATETIME_THROW("error");
        }
    }

    DATETIME_API static std::pair<datetime, datetime> date_bracket(
        const datetime& d, const tenor& frequency, int day_of_month);

    DATETIME_NODISCARD static inline constexpr bool is_same_day(int d, int roll_day) noexcept
    {
        return julian_date_to_day(d) == roll_day;
    }

    DATETIME_API static datetime nearst_imm_dates(
        const datetime&       start_date,
        int                   months_in_period = 3,
        week_day_enum day_of_week      = week_day_enum::WEDNESDAY,
        int                   n                = 3,
        bool                  is_week          = true);

    DATETIME_API static datetime next_imm_date(
        const datetime&       start_date,
        int                   months_in_period = 3,
        week_day_enum day_of_week      = week_day_enum::WEDNESDAY,
        int                   n                = 3,
        bool                  is_week          = true);

    DATETIME_NODISCARD DATETIME_API static datetime credit_imm_date(
        const datetime& d, int months_in_period = 3, int day_of_month = 20) noexcept;

#ifndef __DATETIME_WRAP__

    DATETIME_NODISCARD DATETIME_API static datetime add_imm_tenor(
        const datetime& d, int multiplier = 1);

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
    friend class datetime;
    friend class year_month_day;

    DATETIME_DELETE_CLASS(datetime_helper);

    static constexpr int EXCEL_DAYS_OFFSET  = 2447094;
    static constexpr int DAYS_OFFSET        = 2415019 + 68569;
    static constexpr int DAYS_PER_400_YEARS = 146097;
    static constexpr int DAYS_PER_4_YEARS   = 1461;
    static constexpr int DAYS_PER_80_MONTHS = 2447;

    static constexpr void JulianToDMY(double Jul, int& d, int& m, int& y)
    {
        int l = Jul + 2415020ul;
        l += 68569l;
        unsigned long n = (4 * l) / 146097l;
        l -= (146097l * n + 3) / 4;
        unsigned long i = (4000 * (l + 1)) / 1461001l;
        l -= (1461 * i) / 4 - 31;
        unsigned long j = (80 * l) / 2447;

        d = (l - (2447 * j) / 80);
        l = j / 11;
        m = (j + 2 - (12 * l));
        y = (100 * (n - 49) + i + l);
    }

    DATETIME_NODISCARD static constexpr int julian_date_to_day(int date) noexcept
    {
        int       l = date + DAYS_OFFSET;
        const int n = (4 * l) / DAYS_PER_400_YEARS;
        l -= (DAYS_PER_400_YEARS * n + 3) / 4;
        const int i = (4000 * (l + 1)) / DAYS_PER_4_YEARS / 1000;
        l           = l - (DAYS_PER_4_YEARS * i) / 4 + 31;
        const int j = (80 * l) / DAYS_PER_80_MONTHS;

        return l - (DAYS_PER_80_MONTHS * j) / 80;
    }

    static void julian_date_to_dmy(int serial_date, int& n_day, int& n_month, int& n_year) noexcept
    {
        int       l = serial_date + DAYS_OFFSET;
        const int n = (4 * l) / DAYS_PER_400_YEARS;
        l -= (DAYS_PER_400_YEARS * n + 3) / 4;
        const int i = (4000 * (l + 1)) / DAYS_PER_4_YEARS / 1000;
        l           = l - (DAYS_PER_4_YEARS * i) / 4 + 31;
        const int j = (80 * l) / DAYS_PER_80_MONTHS;

        n_day   = l - (DAYS_PER_80_MONTHS * j) / 80;
        l       = j / 11;
        n_month = j + 2 - time::MONTHS_PER_YEAR * l;
        n_year  = 100 * (n - 49) + i + l;

        if (n_month == 2)
        {
            n_day = is_leap_year(n_year) ? std::min(n_day, 29) : std::min(n_day, 28);
        }

        DATETIME_CHECK_DEBUG(n_month > 0 && n_month < 13, "wrong month", n_month);
        DATETIME_CHECK_DEBUG(n_day > 0 && n_day < ((n_month == 2) ? 30 : 32), "wrong day", n_day);
    }

    DATETIME_NODISCARD static inline int julian_date(int d, int m, int y) noexcept
    {
        DATETIME_CHECK_DEBUG(d > 0 && d < 32, "wrong day", d);
        DATETIME_CHECK_DEBUG(m > 0 && m < 13, "wrong month", m);
        if (m <= 2)
        {
            --y;
            m += 12;
        }
        return ((1461 * (y + 4800)) >> 2) + ((367 * (m - 2)) / 12) -
               ((3 * ((y + 4900) / 100)) >> 2) + d - EXCEL_DAYS_OFFSET;
    }
};
}  // namespace datetime
