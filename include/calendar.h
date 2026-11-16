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
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#pragma once

#include <vector>
#include <string>

#include "common/datetime_export.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "datetime.h"
#include "datetime_enums.h"
#include "day_count_convention_enum.h"

namespace datetime
{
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
    /**
     * @brief Constructs a calendar with specified weekend type and holiday dates.
     *
     * @param weekend_type The type of weekend configuration (NONE, SATURDAY, SUNDAY, or SATURDAY_SUNDAY)
     * @param dates A vector of datetime objects representing holidays or non-business days
     */
    DATETIME_API calendar(
        weekend_type_enum                    weekend_type = weekend_type_enum::NONE,
        const std::vector<datetime>& dates        = {});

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
     * This function moves forward or backward a specified number of business days
     * from a starting date, skipping weekends and holidays according to the calendar's
     * configuration.
     *
     * @param from The starting date
     * @param number_of_business_days Number of business days to add (can be negative)
     * @return datetime The resulting date after adding the specified business days
     */
    DATETIME_API datetime add_business_days(const datetime& from, int number_of_business_days) const;

    /**
     * @brief Checks if a date is a business day.
     *
     * A date is considered a business day if it's not a holiday (not in the dates list)
     * and not a weekend according to the calendar's weekend_type configuration.
     *
     * @param date The date to check
     * @return true if the date is a business day, false otherwise
     */
    DATETIME_API bool is_business_day(const datetime& date) const;

    /**
     * @brief Finds the next business day from a given date.
     *
     * @param date The starting date
     * @return datetime The next business day (could be the same date if it's already a business day)
     */
    DATETIME_API datetime next_business_day(const datetime& date) const;

    /**
     * @brief Finds the previous business day from a given date.
     *
     * @param date The starting date
     * @return datetime The previous business day (could be the same date if it's already a business day)
     */
    DATETIME_API datetime previous_business_day(const datetime& date) const;

    /**
     * @brief Counts the number of business days between two dates.
     *
     * This function calculates how many business days exist between the from_date and to_date,
     * excluding weekends and holidays according to the calendar's configuration.
     *
     * @param from_date The starting date
     * @param to_date The ending date
     * @return int The number of business days between the two dates
     */
    DATETIME_API int number_of_business_days(const datetime& from_date, const datetime& to_date) const;

    /**
     * @brief Checks if a date falls on a weekend.
     *
     * Determines if the given date is a weekend day based on the calendar's
     * weekend_type configuration (SATURDAY, SUNDAY, or SATURDAY_SUNDAY).
     *
     * @param date The date to check
     * @return true if the date is a weekend day, false otherwise
     */
    DATETIME_API bool is_weekend(const datetime& date) const;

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

private:
    /**
     * @brief Initializes the calendar's internal settings.
     *
     * This function is called by constructors to set up the calendar:
     * - Sorts and deduplicates the holiday dates list
     * - Sets up the use_weekends_ flag
     * - Configures the number of business days per week based on weekend type
     */
    DATETIME_API void initialize();

    std::vector<datetime> dates_{};  ///< List of holiday/non-business dates
    weekend_type_enum     weekend_type_{weekend_type_enum::NONE};  ///< Weekend type configuration

    bool use_weekends_{false};  ///< Flag indicating if weekends should be considered
    int  number_of_business_days_per_week_{
        7};                         ///< Number of business days per week (depends on weekend_type)
    int number_of_weekend_days_{0};  ///< Number of weekend days per week
};
}  // namespace datetime
