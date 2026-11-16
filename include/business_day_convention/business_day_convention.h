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

#include "common/datetime_export.h"
#include "datetime.h"
#include "tenor.h"

namespace datetime
{
class calendar;

/**
 * @brief Top-level interface for date adjustments (i.e. transformations on a date).
 *
 * This abstract base class defines the interface for all business day convention
 * implementations. Business day conventions are used to adjust dates according
 * to various financial market rules and practices.
 *
 * The primary purpose is to transform a given date into another date based on
 * specific business rules, such as moving to the next business day, rolling to
 * a specific day of the month, or adjusting based on holiday calendars.
 */
class DATETIME_VISIBILITY business_day_convention
{
public:
    /**
     * @brief Adjusts the given date according to the specific business day convention.
     *
     * This is the core method that must be implemented by all derived classes.
     * Each implementation defines its own logic for how to transform the input date.
     *
     * @param base_date The base date to adjust
     * @return The adjusted date according to the convention's rules
     */
    virtual datetime adjust(const datetime& base_date) const = 0;

    /**
     * @brief Advances a date by a given tenor, applying the business day convention.
     *
     * This method combines date arithmetic with business day adjustment. It first
     * adds the tenor to the base date, then applies the business day convention
     * to ensure the result follows business day rules.
     *
     * @param d The starting date
     * @param t The tenor to add (e.g., "1M" for one month, "3D" for three days)
     * @param end_of_month If true, preserves end-of-month behavior for monthly tenors
     * @return The advanced and adjusted date
     */
    DATETIME_API datetime advance(const datetime& d, const tenor& t, bool end_of_month = false) const;

    /**
     * @brief Virtual destructor to ensure proper cleanup of derived classes.
     */
    DATETIME_API virtual ~business_day_convention();

protected:
    /**
     * @brief Protected constructor for derived classes.
     *
     * @param holidays Calendar used for business day calculations (can be null for conventions that don't need it)
     */
    explicit business_day_convention(const ptr_const<calendar>& holidays = nullptr)
        : holidays_(holidays)
    {
    }

    /**
     * @brief Calendar used for business day calculations.
     *
     * This calendar defines which days are considered business days and holidays.
     * It is used by the advance() method when dealing with business day tenors.
     */
    ptr_const<calendar> holidays_;
};

}  // namespace datetime
