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
 * @brief Returns the date of the last specified day of the week of the month of the base date.
 * 
 * This class finds the last occurrence of a specific weekday within the same month
 * as the base date. It's particularly useful for financial instruments that have
 * month-end related settlement or expiration dates.
 * 
 * Common use cases:
 * - Monthly futures contracts that expire on the last Friday of the month
 * - Dividend payment dates set to the last business day (often Friday) of the quarter
 * - Month-end reporting deadlines that must fall on a specific weekday
 * - Salary payments scheduled for the last Friday of each month
 * - Bond interest payments due on the last Wednesday of the month
 * 
 * Unlike the nth weekday convention, this always finds a valid date since every
 * month contains at least one occurrence of each weekday.
 */
class UTIL_VISIBILITY business_day_convention_roll_last_week_day
    : public business_day_convention_weekday
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    UTIL_API ~business_day_convention_roll_last_week_day() override;

    /**
     * @brief Constructs a last weekday adjustment.
     * 
     * @param weekday The target day of the week to find the last occurrence of
     * 
     * @throws std::invalid_argument if weekday is not a valid week_day_enum value
     * 
     * Examples:
     * - weekday=FRIDAY: Last Friday of the month
     * - weekday=MONDAY: Last Monday of the month
     * - weekday=WEDNESDAY: Last Wednesday of the month
     */
    UTIL_API business_day_convention_roll_last_week_day(week_day_enum weekday);

    /**
     * @brief Returns the date of the last specified day of the week of the month of the base date.
     * 
     * The method finds the last occurrence of the target weekday within the same
     * month and year as the base date. The algorithm:
     * 
     * 1. Identifies the last day of the month containing the base date
     * 2. Works backwards from the last day until it finds the target weekday
     * 3. Returns that date
     * 
     * This approach is more efficient than finding all occurrences and selecting
     * the last one, and it guarantees a result since every month contains at least
     * one occurrence of each weekday.
     * 
     * @param base_date The base date (year and month are preserved)
     * @return The date of the last occurrence of the target weekday in the same month
     * 
     * @note This method never throws exceptions related to date availability,
     *       since every month is guaranteed to have at least one occurrence of each weekday
     * 
     * Examples:
     * - Base: 2023-07-15, weekday=FRIDAY → Result: 2023-07-28 (last Friday of July 2023)
     * - Base: 2023-02-10, weekday=MONDAY → Result: 2023-02-27 (last Monday of February 2023)
     * - Base: 2024-02-15, weekday=THURSDAY → Result: 2024-02-29 (last Thursday of February 2024, leap year)
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

protected:
    /**
     * @brief Initialization method called during construction.
     * 
     * Calls the parent class validation to ensure the weekday parameter is valid.
     */
    void initialize() { validate(); }
    business_day_convention_roll_last_week_day() = default;
    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, business_day_convention_roll_last_week_day, weekday_);
};

}  // namespace quarisma
