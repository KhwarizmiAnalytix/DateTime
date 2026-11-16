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

#include "common/serialization_macros.h"
#include "date/business_day_convention.h"
#include "date/business_day_convention_enum.h"
#include "date/calendar.h"

namespace quarisma
{

/**
 * @brief Returns the adjusted date based on the business day convention enum.
 * 
 * This class implements standard financial market business day conventions
 * using an enumeration to specify the adjustment rule. It supports common
 * conventions like Following, Modified Following, Preceding, etc.
 * 
 * The class requires a calendar to determine which days are business days
 * and holidays, except for the UNADJUSTED convention which returns dates unchanged.
 * 
 * Supported conventions include:
 * - UNADJUSTED: No adjustment
 * - FOLLOWING: Move to next business day
 * - PRECEDING: Move to previous business day  
 * - MODIFIED_FOLLOWING: Following, but stay in same month if possible
 * - MODIFIED_PRECEDING: Preceding, but stay in same month if possible
 * - And many others for specific market practices
 */
class UTIL_VISIBILITY business_day_convention_from_convention : public business_day_convention
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    UTIL_API ~business_day_convention_from_convention() override;

    /**
     * @brief Constructs a business day convention from an enum and optional calendar.
     * 
     * @param convention The business day convention enum specifying the adjustment rule
     * @param holidays Calendar defining business days and holidays (required for most conventions)
     * 
     * @note For UNADJUSTED convention, the holidays parameter can be null
     * @note For all other conventions, a valid calendar must be provided
     * 
     * @throws std::invalid_argument if holidays is null for conventions that require it
     */
    UTIL_API business_day_convention_from_convention(
        business_day_convention_enum convention = business_day_convention_enum::UNADJUSTED,
        const ptr_const<calendar>&   holidays   = nullptr);

    /**
     * @brief Adjusts the date according to the specified business day convention.
     * 
     * Applies the adjustment rule specified by the convention enum:
     * 
     * - UNADJUSTED: Returns the date unchanged
     * - FOLLOWING: Moves to the next business day if the date is a holiday/weekend
     * - PRECEDING: Moves to the previous business day if the date is a holiday/weekend
     * - MODIFIED_FOLLOWING: Like FOLLOWING, but if that moves to next month, use PRECEDING instead
     * - MODIFIED_PRECEDING: Like PRECEDING, but if that moves to previous month, use FOLLOWING instead
     * - LAST_DAY: Moves to the last day of the month
     * - FIRST_DAY: Moves to the first day of the month
     * - LAST_BUSINESS_DAY: Moves to the last business day of the month
     * - FIRST_BUSINESS_DAY: Moves to the first business day of the month
     * - FX_FORWARD: Special convention for FX forward settlements
     * - KOREAN: Special convention for Korean markets
     * - ISRAELI: Special convention for Israeli markets
     * 
     * @param d The date to adjust
     * @return The adjusted date according to the convention
     * 
     * @throws std::invalid_argument if the convention requires a calendar but none was provided
     * @throws std::runtime_error if the calendar operations fail
     */
    UTIL_API datetime adjust(const datetime& d) const override;

private:
    /**
     * @brief Validates the convention and calendar combination.
     * 
     * Ensures that:
     * - The convention enum value is valid
     * - A calendar is provided when required by the convention
     * - The calendar pointer is valid when provided
     */
    void validate() const;

    /**
     * @brief Initialization method called during construction.
     */
    void initialize() { validate(); }

    /**
     * @brief The business day convention enum specifying the adjustment rule.
     */
    business_day_convention_enum convention_ = business_day_convention_enum::UNADJUSTED;

    QUARISMA_SERIALIZATION_EXPORT(
        UTIL_API, business_day_convention_from_convention, convention_, holidays_);
};

}  // namespace quarisma
