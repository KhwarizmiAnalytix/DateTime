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
 * @brief Returns the date of the specified day of the week that is on or before a specific day of the month.
 * 
 * This class finds the most recent occurrence of a target weekday that falls on or before
 * a specified day of the month. It combines day-of-month targeting with weekday constraints,
 * making it useful for complex scheduling rules.
 * 
 * Common use cases:
 * - Tax deadlines that must be on or before the 15th, but adjusted to the preceding Friday if needed
 * - Contract settlements that target the 20th but must fall on a Wednesday or earlier
 * - Meeting schedules that aim for mid-month dates but require specific weekdays
 * - Payment dates that cannot exceed a certain day of the month but must be on business days
 * 
 * The adjustment always moves backward in time (or stays on the same date) to find
 * the target weekday, ensuring the result never exceeds the specified month day.
 */
class UTIL_VISIBILITY business_day_convention_roll_before_week_day
    : public business_day_convention_weekday
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    UTIL_API ~business_day_convention_roll_before_week_day() override;

    /**
     * @brief Constructs a before-weekday adjustment.
     * 
     * @param month_day The target day of the month (1-31) that serves as the upper bound
     * @param weekday The target day of the week to find on or before the month_day
     * 
     * @throws std::invalid_argument if month_day is not in the range [1, 31]
     * @throws std::invalid_argument if weekday is not a valid week_day_enum value
     * 
     * @note If month_day exceeds the number of days in a particular month,
     *       the adjustment will use the last valid day of that month as the upper bound
     * 
     * Examples:
     * - month_day=15, weekday=FRIDAY: Friday on or before the 15th
     * - month_day=20, weekday=MONDAY: Monday on or before the 20th
     * - month_day=31, weekday=WEDNESDAY: Wednesday on or before the last day of the month
     */
    UTIL_API business_day_convention_roll_before_week_day(int month_day, week_day_enum weekday);

private:
    // Default constructor for serialization
    business_day_convention_roll_before_week_day()
        : business_day_convention_weekday(week_day_enum::INVALID), month_day_(-1)
    {
    }

public:
    /**
     * @brief Returns the date of the specified day of the week that is on or before the target day.
     * 
     * The method finds the most recent occurrence of the target weekday that falls
     * on or before the specified day of the month. The algorithm:
     * 
     * 1. Determines the target day within the same month and year as the base date
     * 2. If the target day exceeds the month's length, uses the last day of the month
     * 3. Starting from the target day, searches backward until finding the target weekday
     * 4. Returns the found date
     * 
     * The search is guaranteed to find a result within the same month since it will
     * search back at most 6 days (one full week minus one day).
     * 
     * @param base_date The base date (year and month are preserved)
     * @return The date of the target weekday on or before the specified month day
     * 
     * @note The result is always within the same month as the base date
     * @note The result is always on or before the target month day (adjusted for month length)
     * 
     * Examples:
     * - Base: 2023-07-10, month_day=15, weekday=FRIDAY → Result: 2023-07-14 (Friday on or before 15th)
     * - Base: 2023-07-10, month_day=15, weekday=MONDAY → Result: 2023-07-10 (Monday on or before 15th)
     * - Base: 2023-02-10, month_day=31, weekday=TUESDAY → Result: 2023-02-28 (Tuesday on or before last day of Feb)
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    /**
     * @brief Validates the month_day parameter.
     * 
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
     * @brief The target day of the month (1-31) that serves as the upper bound.
     * 
     * The adjustment will find the target weekday on or before this day.
     * If this day exceeds the month's length, the last day of the month is used.
     */
    int month_day_ = -1;

    QUARISMA_SERIALIZATION_EXPORT(
        UTIL_API, business_day_convention_roll_before_week_day, weekday_, month_day_);
};

}  // namespace quarisma
