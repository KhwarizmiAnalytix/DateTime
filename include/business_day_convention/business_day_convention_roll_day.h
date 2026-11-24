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

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ROLL_DAY_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ROLL_DAY_H

#include "business_day_convention.h"

namespace datetime
{

/**
 * @brief Returns a date that is the nth day of the month of the base date.
 *
 * This class adjusts any input date to a specific day of the month while
 * preserving the year and month. It handles edge cases like requesting
 * the 31st day of a month that only has 30 days.
 *
 * Common use cases:
 * - Rolling payment dates to a standard day (e.g., always the 15th)
 * - Setting contract maturity dates to month-end (day 31)
 * - Standardizing settlement dates across different instruments
 *
 * The class can optionally ignore leap years when dealing with February 29th,
 * which is useful for annual recurring dates that should consistently fall
 * on February 28th in non-leap years.
 */
class DATETIME_VISIBILITY business_day_convention_roll_day : public business_day_convention
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    DATETIME_API ~business_day_convention_roll_day() override;

    /**
     * @brief Constructs a roll-to-day adjustment.
     *
     * @param roll_day The target day of the month (1-31)
     * @param ignore_leap_years If true, February 29th will be adjusted to February 28th
     *                         even in leap years, ensuring consistent behavior
     *
     * @throws std::invalid_argument if roll_day is not in the range [1, 31]
     *
     * @note When roll_day exceeds the number of days in a month (e.g., requesting
     *       day 31 in February), the adjustment will use the last valid day of that month
     * @note The ignore_leap_years parameter only affects February dates
     */
    DATETIME_API business_day_convention_roll_day(int roll_day, bool ignore_leap_years);

    /**
     * @brief Returns a date that is the nth day of the month of the base date.
     *
     * The adjustment preserves the year and month from the base date but changes
     * the day to the specified roll_day. Special handling is applied for:
     *
     * - Months with fewer days than roll_day: Uses the last day of the month
     * - February in leap years when ignore_leap_years is true: Uses February 28th
     * - Invalid day numbers: Clamps to valid range for the month
     *
     * Examples:
     * - Base: 2023-07-15, roll_day=31 → Result: 2023-07-31
     * - Base: 2023-02-15, roll_day=31 → Result: 2023-02-28 (February has only 28 days)
     * - Base: 2024-02-15, roll_day=29, ignore_leap_years=true → Result: 2024-02-28
     *
     * @param base_date The base date to adjust
     * @return A date with the same year and month as base_date, but with day set to roll_day
     *         (or the last valid day of the month if roll_day exceeds the month's length)
     */
    DATETIME_API date adjust(const date& base_date) const override;

private:
    /**
     * @brief Validates the roll_day parameter.
     *
     * Ensures that roll_day is within the valid range [1, 31].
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
    business_day_convention_roll_day() = default;

    /**
     * @brief The target day of the month (1-31).
     */
    int roll_day_ = 0;

    /**
     * @brief Whether to ignore leap years for February dates.
     *
     * When true, February 29th will be adjusted to February 28th even in leap years,
     * providing consistent behavior for annual recurring dates.
     */
    bool ignore_leap_years_ = false;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ROLL_DAY_H
