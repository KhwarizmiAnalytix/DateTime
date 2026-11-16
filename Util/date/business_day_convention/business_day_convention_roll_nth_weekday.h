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
 * @brief Returns the date of the nth specified day of the week of the month of the base date.
 * 
 * This class finds the nth occurrence of a specific weekday within the same month
 * as the base date. It's commonly used for financial instruments that mature or
 * settle on specific weekdays of the month.
 * 
 * Common use cases:
 * - Stock options that expire on the third Friday of each month
 * - Board meetings scheduled for the second Tuesday of each month
 * - Futures contracts that settle on the first Wednesday of the delivery month
 * - Quarterly earnings announcements on the fourth Thursday
 * 
 * The class validates that the requested nth occurrence exists in the month,
 * throwing an exception if, for example, you request the 5th Monday of a month
 * that only has 4 Mondays.
 */
class UTIL_VISIBILITY business_day_convention_roll_nth_weekday
    : public business_day_convention_weekday
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    UTIL_API ~business_day_convention_roll_nth_weekday() override;

    /**
     * @brief Constructs an nth weekday adjustment.
     * 
     * @param n The occurrence number (1-5, where 1 is the first occurrence)
     * @param weekday The target day of the week
     * 
     * @throws std::invalid_argument if n is not in the range [1, 5]
     * @throws std::invalid_argument if weekday is not a valid week_day_enum value
     * 
     * @note While n can be up to 5, not all months have 5 occurrences of every weekday.
     *       The adjust() method will validate that the nth occurrence exists for the
     *       specific month being processed.
     * 
     * Examples:
     * - n=1, weekday=MONDAY: First Monday of the month
     * - n=3, weekday=FRIDAY: Third Friday of the month  
     * - n=2, weekday=WEDNESDAY: Second Wednesday of the month
     */
    UTIL_API business_day_convention_roll_nth_weekday(int n, week_day_enum weekday);

private:
public:
    /**
     * @brief Returns the date of the nth specified day of the week of the month of the base date.
     * 
     * The method finds the nth occurrence of the target weekday within the same
     * month and year as the base date. The algorithm:
     * 
     * 1. Identifies the first day of the month containing the base date
     * 2. Finds the first occurrence of the target weekday in that month
     * 3. Adds (n-1) weeks to get the nth occurrence
     * 4. Validates that the result is still within the same month
     * 
     * @param base_date The base date (year and month are preserved)
     * @return The date of the nth occurrence of the target weekday in the same month
     * 
     * @throws std::runtime_error if the nth occurrence doesn't exist in the month
     *         (e.g., requesting the 5th Monday of a month with only 4 Mondays)
     * 
     * Examples:
     * - Base: 2023-07-15, n=3, weekday=FRIDAY → Result: 2023-07-21 (3rd Friday of July 2023)
     * - Base: 2023-02-10, n=1, weekday=MONDAY → Result: 2023-02-06 (1st Monday of February 2023)
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    /**
     * @brief Validates the n parameter.
     * 
     * Ensures that n is within the valid range [1, 5]. While not all months
     * have 5 occurrences of every weekday, the validation allows the full
     * range since the specific month validation happens in adjust().
     */
    void validate() const;

    /**
     * @brief Initialization method called during construction.
     */
    void initialize() { validate(); }

    // Default constructor for serialization
    business_day_convention_roll_nth_weekday() = default;

    /**
     * @brief Default constructor for serialization support.
     */

    /**
     * @brief The occurrence number (1-5).
     * 
     * Specifies which occurrence of the weekday to find:
     * - 1: First occurrence in the month
     * - 2: Second occurrence in the month
     * - 3: Third occurrence in the month
     * - 4: Fourth occurrence in the month
     * - 5: Fifth occurrence in the month (may not exist in all months)
     */
    int n_ = -1;

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, business_day_convention_roll_nth_weekday, weekday_, n_);
};

}  // namespace quarisma
