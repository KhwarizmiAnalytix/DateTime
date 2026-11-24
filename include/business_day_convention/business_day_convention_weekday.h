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

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_WEEKDAY_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_WEEKDAY_H

#include "business_day_convention.h"

namespace datetime
{

/**
 * @brief Abstract base class for business_day_conventions that adjust dates to specific weekdays.
 *
 * This class provides common functionality for all weekday-based date adjustments.
 * It stores the target weekday and provides validation, while derived classes
 * implement the specific logic for how to find that weekday relative to the base date.
 *
 * Weekday-based adjustments are commonly used in financial markets for:
 * - Option expiration dates (e.g., third Friday of the month)
 * - Meeting dates (e.g., first Tuesday of each quarter)
 * - Settlement dates (e.g., next Wednesday after trade date)
 * - Holiday adjustments (e.g., if holiday falls on weekend, move to Monday)
 *
 * The class ensures that the target weekday is valid and provides a consistent
 * interface for all weekday-based adjustments.
 */
class DATETIME_VISIBILITY business_day_convention_weekday : public business_day_convention
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    DATETIME_API ~business_day_convention_weekday() override;

    /**
     * @brief Pure virtual method to adjust date to the target weekday.
     *
     * Each derived class must implement its own logic for finding the target weekday
     * relative to the base date. This could be:
     * - The nth occurrence of the weekday in the month
     * - The last occurrence of the weekday in the month
     * - The weekday on or before/after a specific date
     * - The weekday in the same week as the base date
     *
     * @param base_date The base date to adjust
     * @return The adjusted date that falls on the target weekday
     */
    date adjust(const date& base_date) const override = 0;

protected:
    /**
     * @brief Constructs a weekday-based adjustment with the specified target weekday.
     *
     * @param weekday The target day of the week for the adjustment
     *
     * @throws std::invalid_argument if weekday is not a valid std::chrono::weekday value
     *
     * @note This constructor is protected since this is an abstract base class
     */
    DATETIME_API business_day_convention_weekday(std::chrono::weekday weekday);

    /**
     * @brief Validates that the weekday parameter is valid.
     *
     * Ensures that the weekday enum value is within the valid range
     * (SUNDAY through SATURDAY).
     */
    void validate() const;

    /**
     * @brief The target day of the week for the adjustment.
     *
     * This specifies which day of the week the adjusted date should fall on.
     * All derived classes use this value to determine their specific adjustment logic.
     */
    std::chrono::weekday weekday_ = invalid_weekday;

    /**
     * @brief Default constructor for serialization support.
     */
    business_day_convention_weekday() = default;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_WEEKDAY_H
