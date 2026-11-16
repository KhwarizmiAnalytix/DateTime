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
 * @brief Returns the date of the specified day of the week that is in the same week as the base date.
 * 
 * This class finds the occurrence of a target weekday within the same calendar week
 * as the base date. It's useful for adjustments that need to stay within the same
 * week while changing to a specific weekday.
 * 
 * The week is defined using the standard convention where weeks start on Sunday
 * and end on Saturday. The adjustment can move either forward or backward within
 * the week to reach the target weekday.
 * 
 * Common use cases:
 * - Converting trade dates to settlement dates within the same week
 * - Adjusting meeting dates to a preferred weekday while keeping the same week
 * - Standardizing reporting dates to a specific weekday within the reporting week
 * - Converting weekend dates to the nearest weekday within the same week
 * - Aligning multiple events to the same weekday within their respective weeks
 */
class UTIL_VISIBILITY business_day_convention_roll_same_week_day
    : public business_day_convention_weekday
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    UTIL_API ~business_day_convention_roll_same_week_day() override;

    /**
     * @brief Constructs a same-week weekday adjustment.
     * 
     * @param weekday The target day of the week within the same week as the base date
     * 
     * @throws std::invalid_argument if weekday is not a valid week_day_enum value
     * 
     * Examples:
     * - weekday=MONDAY: Monday of the same week as the base date
     * - weekday=FRIDAY: Friday of the same week as the base date
     * - weekday=WEDNESDAY: Wednesday of the same week as the base date
     */
    UTIL_API business_day_convention_roll_same_week_day(week_day_enum weekday);

    /**
     * @brief Returns the date of the specified day of the week that is in the same week as the base date.
     * 
     * The method finds the target weekday within the same calendar week as the base date.
     * The algorithm uses the standard week definition (Sunday to Saturday) and calculates
     * the offset needed to reach the target weekday.
     * 
     * The calculation:
     * 1. Determines the weekday of the base date
     * 2. Calculates the difference between the target weekday and base weekday
     * 3. Adds this difference to the base date to get the target date
     * 4. The result is always within the same calendar week (Sunday to Saturday)
     * 
     * @param base_date The base date used to determine the target week
     * @return The date of the target weekday within the same week as the base date
     * 
     * @note The result is always within the same calendar week as the base date
     * @note The adjustment can move forward or backward within the week as needed
     * @note If the base date is already on the target weekday, it returns the base date unchanged
     * 
     * Examples:
     * - Base: 2023-07-19 (Wednesday), weekday=MONDAY → Result: 2023-07-17 (Monday of same week)
     * - Base: 2023-07-19 (Wednesday), weekday=FRIDAY → Result: 2023-07-21 (Friday of same week)
     * - Base: 2023-07-19 (Wednesday), weekday=WEDNESDAY → Result: 2023-07-19 (same date)
     * - Base: 2023-07-22 (Saturday), weekday=SUNDAY → Result: 2023-07-16 (Sunday of same week)
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

protected:
    /**
     * @brief Initialization method called during construction.
     * 
     * Calls the parent class validation to ensure the weekday parameter is valid.
     */
    void initialize() { validate(); }
    business_day_convention_roll_same_week_day() = default;
    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, business_day_convention_roll_same_week_day, weekday_);
};

}  // namespace quarisma
