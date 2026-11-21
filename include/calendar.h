/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@date.co.uk
 * Website: https://www.date.co.uk
 */

#pragma once

#include <array>
#include <chrono>
#include <vector>
#include <string>

#include "common/datetime_export.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "date.h"
#include "day_count_fraction_enum.h"

namespace datetime
{
enum class weekend_enum : int
{
    NONE                             = 0,
    SATURDAY                         = 1,
    SUNDAY                           = 2,
    SATURDAY_SUNDAY                  = 3,
    FRIDAY_SATURDAY                  = 4,
    THURSDAY_FRIDAY                  = 5,
    FRIDAY_SATURDAY_SUNDAY           = 6,
    THURSDAY_FRIDAY_SATURDAY         = 7,
    THURSDAY_FRIDAY_SUNDAY           = 8,
    THURSDAY_FRIDAY_SATURDAY_SUNDAY  = 9,
};

/**
 * @brief Calendar class used to handle business days calculations and holiday schedules.
 *
 * This class manages business days, weekends, and holidays to determine valid business days
 * and perform date calculations within a business calendar context.
 */
class DATETIME_VISIBILITY calendar
{
public:
    DATETIME_API explicit calendar(const std::string& registered_names);
    DATETIME_API static void register_calendar(const std::string& name, const calendar& value);

    /// True if @p name was registered with register_calendar.
    DATETIME_NODISCARD DATETIME_API static bool is_registered(const std::string& name);
    /**
     * @brief Constructs a calendar with specified weekend type and holiday dates.
     *
     * @param weekend_type The type of weekend configuration (NONE, SATURDAY, SUNDAY, or SATURDAY_SUNDAY)
     * @param dates A vector of date objects representing holidays or non-business days
     */
    DATETIME_API calendar(
        weekend_enum                    weekend_type = weekend_enum::NONE,
        const std::vector<date>& dates  = {});

    /**
     * @brief Constructs a calendar by combining two existing calendars.
     *
     * Creates a new calendar that combines the weekend settings and holiday dates
     * from the two source calendars. The resulting calendar uses the most restrictive
     * weekend type and the union of both calendars' holiday dates.
     *
     * @param cal1 First source calendar
     * @param cal2 Second source calendar
     */
    DATETIME_API calendar(const ptr_const<calendar>& cal1, const ptr_const<calendar>& cal2);

    virtual ~calendar() = default;

    /**
     * @brief Adds a specified number of business days to a given date.
     *
     * Same semantics as Strata's HolidayCalendar::shift and QuantLib's
     * Calendar::advance for a nonzero business-day count:
     * - n > 0: step to the next business day strictly after the current date, n times;
     * - n < 0: step to the previous business day strictly before it, |n| times;
     * - n == 0: return @p from unchanged, even if it is not a business day.
     *
     * @p from need not be a business day and is never counted. For example,
     * with a Saturday/Sunday weekend, Saturday + (-1) is the Friday before and
     * Saturday + 1 is the Monday after.
     *
     * @param from The starting date
     * @param number_of_business_days Number of business days to add (can be negative)
     * @return date The resulting date after adding the specified business days
     */
    DATETIME_API date add_business_days(const date& from, int number_of_business_days) const;

    /**
     * @brief Checks if a date is a business day.
     *
     * A date is considered a business day if it's not a holiday (not in the dates list)
     * and not a weekend according to the calendar's weekend_type configuration.
     *
     * @param date The date to check
     * @return true if the date is a business day, false otherwise
     */
    DATETIME_API bool is_business_day(const date& date) const;

    /**
     * @brief Finds the next business day from a given date.
     *
     * @param date The starting date
     * @return date The next business day (could be the same date if it's already a business day)
     */
    DATETIME_API date next_business_day(const date& date) const;

    /**
     * @brief Finds the previous business day from a given date.
     *
     * @param date The starting date
     * @return date The previous business day (could be the same date if it's already a business day)
     */
    DATETIME_API date previous_business_day(const date& date) const;

    /**
     * @brief Counts the number of business days between two dates.
     *
     * Counts business days in the half-open interval [from_date, to_date):
     * from_date is included, to_date is excluded. This matches Strata's
     * HolidayCalendar::daysBetween and QuantLib's businessDaysBetween defaults,
     * and is the count BUS/252 uses.
     *
     * If to_date < from_date the result is the negated count of
     * [to_date, from_date). Strata throws in that case instead.
     *
     * @param from_date The starting date (included)
     * @param to_date The ending date (excluded)
     * @return int The number of business days in [from_date, to_date)
     */
    DATETIME_API int number_of_business_days(const date& from_date, const date& to_date) const;

    /**
     * @brief Checks if a date falls on a weekend.
     *
     * Determines if the given date is a weekend day based on the calendar's
     * weekend_type configuration (SATURDAY, SUNDAY, or SATURDAY_SUNDAY).
     *
     * @param date The date to check
     * @return true if the date is a weekend day, false otherwise
     */
    DATETIME_API bool is_weekend(const date& date) const;

    /**
     * @brief Calculates the total number of business days in a specified year.
     *
     * @param year The year to calculate business days for
     * @return int The number of business days in the specified year
     */
    DATETIME_API int number_of_business_days_in_year(int year) const;

    /**
     * @brief Checks if a year is a leap year.
     *
     * @param year The year to check
     * @return true if the year is a leap year, false otherwise
     */
    DATETIME_API static bool is_leap_year(int year);

    bool has_weekends() const noexcept { return use_weekends_; }

    bool has_holidays() const noexcept { return !dates_.empty(); }

    DATETIME_NODISCARD static inline constexpr int next_weekend_days(
        std::chrono::weekday day, bool forward_search) noexcept
    {
        const auto index = day.iso_encoding() - 1;
        return forward_search ? forward_weekend_days_[index] : backward_weekend_days_[index];
    }

    DATETIME_NODISCARD static constexpr std::array<int, 5> next_business_days(
        std::chrono::weekday day) noexcept
    {
        constexpr std::array<std::array<int, 5>, 7> by_weekday = {monday_days_,
            tuesday_days_,
            wednesday_days_,
            thursday_days_,
            friday_days_,
            saturday_days_,
            sunday_days_};
        return by_weekday[day.iso_encoding() - 1];
    }

private:
    static inline constexpr std::array<int, 7> forward_weekend_days_  = {5, 4, 3, 2, 1, 0, -1};
    static inline constexpr std::array<int, 7> backward_weekend_days_ = {
        -1, -2, -3, -4, -5, -6, -7};

    static inline constexpr std::array<int, 5> monday_days_    = {0, 1, 2, 3, 4};
    static inline constexpr std::array<int, 5> tuesday_days_   = {0, 1, 2, 3, 6};
    static inline constexpr std::array<int, 5> wednesday_days_ = {0, 1, 2, 5, 6};
    static inline constexpr std::array<int, 5> thursday_days_  = {0, 1, 4, 5, 6};
    static inline constexpr std::array<int, 5> friday_days_    = {0, 3, 4, 5, 6};
    static inline constexpr std::array<int, 5> saturday_days_  = {-1, 2, 3, 4, 5};
    static inline constexpr std::array<int, 5> sunday_days_    = {-2, 1, 2, 3, 4};

    /**
     * @brief Initializes the calendar's internal settings.
     *
     * This function is called by constructors to set up the calendar:
     * - Sorts and deduplicates the holiday dates list
     * - Sets up the use_weekends_ flag
     * - Configures the number of business days per week based on weekend type
     */
    DATETIME_API void initialize();

    std::vector<date> dates_{};  ///< List of holiday/non-business dates
    weekend_enum          weekend_type_{weekend_enum::NONE};  ///< Weekend type configuration

    bool use_weekends_{false};  ///< Flag indicating if weekends should be considered
    int  number_of_business_days_per_week_{
        7};                         ///< Number of business days per week (depends on weekend_type)
    int number_of_weekend_days_{0};  ///< Number of weekend days per week
};
}  // namespace datetime
