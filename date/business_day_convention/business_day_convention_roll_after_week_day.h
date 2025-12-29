/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#pragma once

#include "business_day_convention_weekday.h"

namespace quarisma
{

/**
 * @brief Returns the date of the specified day of the week that is on or after a specific day of the month.
 * This class finds the next occurrence of a target weekday that falls on or after
 * a specified day of the month. It combines day-of-month targeting with weekday constraints,
 * making it useful for scheduling rules that require minimum dates with weekday requirements.
 * Common use cases:
 * - Contract start dates that cannot begin before the 10th but must be on a Monday
 * - Earnings announcements that must be after the 15th and on a Tuesday
 * - Settlement dates that require a minimum notice period and specific weekdays
 * - Meeting schedules that target mid-month dates but require specific weekdays
 * - Payment processing that cannot occur before month-end closing but needs weekday timing
 * The adjustment always moves forward in time (or stays on the same date) to find
 * the target weekday, ensuring the result never precedes the specified month day.
 */
class UTIL_VISIBILITY business_day_convention_roll_after_week_day
    : public business_day_convention_weekday
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    UTIL_API ~business_day_convention_roll_after_week_day() override;

    /**
     * @brief Constructs an after-weekday adjustment.
     * @param month_day The target day of the month (1-31) that serves as the lower bound
     * @param weekday The target day of the week to find on or after the month_day
     * @throws std::invalid_argument if month_day is not in the range [1, 31]
     * @throws std::invalid_argument if weekday is not a valid week_day_enum value
     * @note If month_day exceeds the number of days in a particular month,
     *       the adjustment will use the last valid day of that month as the lower bound
     * Examples:
     * - month_day=10, weekday=MONDAY: Monday on or after the 10th
     * - month_day=15, weekday=FRIDAY: Friday on or after the 15th
     * - month_day=25, weekday=WEDNESDAY: Wednesday on or after the 25th
     */
    UTIL_API business_day_convention_roll_after_week_day(int month_day, week_day_enum weekday);

private:
    // Default constructor for serialization
    business_day_convention_roll_after_week_day()
        : business_day_convention_weekday(week_day_enum::INVALID), month_day_(-1)
    {
    }

public:
    /**
     * @brief Returns the date of the specified day of the week that is on or after the target day.
     * The method finds the next occurrence of the target weekday that falls
     * on or after the specified day of the month. The algorithm:
     * 1. Determines the target day within the same month and year as the base date
     * 2. If the target day exceeds the month's length, uses the last day of the month
     * 3. Starting from the target day, searches forward until finding the target weekday
     * 4. If the search extends beyond the current month, continues into the next month
     * 5. Returns the found date
     * Unlike the "before" variant, this adjustment may result in a date in the following
     * month if no suitable weekday is found within the current month.
     * @param base_date The base date (year and month are used as reference)
     * @return The date of the target weekday on or after the specified month day
     * @note The result may be in the month following the base date if necessary
     * @note The result is always on or after the target month day (adjusted for month length)
     * Examples:
     * - Base: 2023-07-10, month_day=15, weekday=MONDAY → Result: 2023-07-17 (Monday on or after 15th)
     * - Base: 2023-07-10, month_day=15, weekday=FRIDAY → Result: 2023-07-21 (Friday on or after 15th)
     * - Base: 2023-07-10, month_day=29, weekday=MONDAY → Result: 2023-07-31 (Monday on or after 29th)
     * - Base: 2023-07-10, month_day=30, weekday=TUESDAY → Result: 2023-08-01 (Tuesday on or after 30th, spills to next month)
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    /**
     * @brief Validates the month_day parameter.
     * Ensures that month_day is within the valid range [1, 31].
     * While months may have fewer than 31 days, the validation allows
     * the full range since the adjust() method handles month-specific limits.
     */
    void validate() const;

    /**
     * @brief Initialization method called during construction.
     */
    void initialize() { validate(); }

    /**
     * @brief Default constructor for serialization support.
     */

    /**
     * @brief The target day of the month (1-31) that serves as the lower bound.
     * The adjustment will find the target weekday on or after this day.
     * If this day exceeds the month's length, the last day of the month is used.
     */
    int month_day_ = -1;

    QUARISMA_SERIALIZATION_EXPORT(
        UTIL_API, business_day_convention_roll_after_week_day, weekday_, month_day_);
};

}  // namespace quarisma
