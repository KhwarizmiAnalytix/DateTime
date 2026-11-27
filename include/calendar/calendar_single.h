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

#ifndef DATETIME_CALENDAR_CALENDAR_SINGLE_H
#define DATETIME_CALENDAR_CALENDAR_SINGLE_H

#include <array>
#include <chrono>
#include <string>
#include <vector>

#include "calendar/calendar.h"
#include "common/datetime_export.h"
#include "date.h"

namespace datetime
{
enum class DATETIME_EXPOSE weekend_enum : int
{
    NONE                            = 0,
    SATURDAY                        = 1,
    SUNDAY                          = 2,
    SATURDAY_SUNDAY                 = 3,
    FRIDAY_SATURDAY                 = 4,
    THURSDAY_FRIDAY                 = 5,
    FRIDAY_SATURDAY_SUNDAY          = 6,
    THURSDAY_FRIDAY_SATURDAY        = 7,
    THURSDAY_FRIDAY_SUNDAY          = 8,
    THURSDAY_FRIDAY_SATURDAY_SUNDAY = 9,
};

/**
 * @brief A single holiday calendar: a weekend rule plus a list of holidays.
 *
 * Strata's ImmutableHolidayCalendar. Business-day counts and shifts jump whole
 * weeks and binary-search the sorted holidays.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE calendar_single : public calendar
{
public:
    /**
     * @brief Constructs a calendar with specified weekend type and holiday dates.
     *
     * @param weekend_type The type of weekend configuration (NONE, SATURDAY, SUNDAY, or
     * SATURDAY_SUNDAY)
     * @param dates A vector of date objects representing holidays or non-business days
     */
    DATETIME_API explicit calendar_single(
        weekend_enum weekend_type = weekend_enum::NONE, const std::vector<date>& dates = {});

    DATETIME_API ~calendar_single() override;

    calendar_single(const calendar_single&)            = default;
    calendar_single& operator=(const calendar_single&) = default;
    calendar_single(calendar_single&&)                 = default;
    calendar_single& operator=(calendar_single&&)      = default;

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
    DATETIME_API date add_business_days(
        const date& from, int number_of_business_days) const override;

    /**
     * @brief Checks if a date is a business day.
     *
     * A date is considered a business day if it's not a holiday (not in the dates list)
     * and not a weekend according to the calendar's weekend_type configuration.
     *
     * @param date The date to check
     * @return true if the date is a business day, false otherwise
     */
    DATETIME_API bool is_business_day(const date& date) const override;

    /**
     * @brief Finds the next business day from a given date.
     *
     * @param date The starting date
     * @return date The next business day (could be the same date if it's already a business day)
     */
    DATETIME_API date next_business_day(const date& date) const override;

    /**
     * @brief Finds the previous business day from a given date.
     *
     * @param date The starting date
     * @return date The previous business day (could be the same date if it's already a business
     * day)
     */
    DATETIME_API date previous_business_day(const date& date) const override;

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
    DATETIME_API int number_of_business_days(
        const date& from_date, const date& to_date) const override;

    /**
     * @brief Checks if a date falls on a weekend.
     *
     * Determines if the given date is a weekend day based on the calendar's
     * weekend_type configuration (SATURDAY, SUNDAY, or SATURDAY_SUNDAY).
     *
     * @param date The date to check
     * @return true if the date is a weekend day, false otherwise
     */
    DATETIME_API bool is_weekend(const date& date) const override;

    /**
     * @brief Checks if a year is a leap year.
     *
     * @param year The year to check
     * @return true if the year is a leap year, false otherwise
     */
    DATETIME_API static bool is_leap_year(int year);

    /// True if some weekday is a weekend day.
    DATETIME_API bool has_weekends() const noexcept override;

    /// True if the calendar has at least one holiday.
    DATETIME_API bool has_holidays() const noexcept override;

    DATETIME_NODISCARD DATETIME_HIDE static inline constexpr int next_weekend_days(
        std::chrono::weekday day, bool forward_search) noexcept
    {
        const auto index = day.iso_encoding() - 1;
        return forward_search ? forward_weekend_days_[index] : backward_weekend_days_[index];
    }

    DATETIME_NODISCARD DATETIME_HIDE static constexpr std::array<int, 5> next_business_days(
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

    std::vector<date> dates_{};                           ///< List of holiday/non-business dates
    weekend_enum      weekend_type_{weekend_enum::NONE};  ///< Weekend type configuration

    bool use_weekends_{false};  ///< Flag indicating if weekends should be considered
    int  number_of_business_days_per_week_{
        7};                         ///< Number of business days per week (depends on weekend_type)
    int number_of_weekend_days_{0};  ///< Number of weekend days per week
};
}  // namespace datetime

#endif  // DATETIME_CALENDAR_CALENDAR_SINGLE_H
