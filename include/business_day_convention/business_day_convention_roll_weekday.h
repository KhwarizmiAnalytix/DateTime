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

#include "business_day_convention_weekday.h"

namespace datetime
{

/**
 * @brief Unified weekday-roll convention covering four anchoring modes.
 *
 * | Mode   | Factory string   | Behaviour                                               |
 * |--------|------------------|---------------------------------------------------------|
 * | SAME   | WEEKDAY(WD)      | Weekday in the same ISO week as the base date           |
 * | BEFORE | BWEEKDAY(d,WD)   | Last WD on or before day-d of the base date's month     |
 * | AFTER  | AWEEKDAY(d,WD)   | First WD on or after day-d of the base date's month     |
 * | LAST   | LWEEKDAY(WD)     | Last occurrence of WD in the base date's month          |
 *
 * SAME and LAST take only a weekday; BEFORE and AFTER also take a month-day
 * anchor (1–31, clamped to the month length at adjust time).
 */
class DATETIME_VISIBILITY business_day_convention_roll_weekday
    : public business_day_convention_weekday
{
public:
    enum class mode
    {
        same,   ///< Same ISO week
        before, ///< On or before anchor day
        after,  ///< On or after anchor day
        last    ///< Last in month
    };

    DATETIME_API ~business_day_convention_roll_weekday() override;

    /**
     * @brief Constructs a SAME or LAST mode convention (no month-day anchor).
     * @param m        Must be mode::same or mode::last.
     * @param weekday  Target weekday.
     * @throws std::invalid_argument if m requires a month-day or weekday is invalid.
     */
    DATETIME_API business_day_convention_roll_weekday(mode m, std::chrono::weekday weekday);

    /**
     * @brief Constructs a BEFORE or AFTER mode convention.
     * @param m          Must be mode::before or mode::after.
     * @param month_day  Anchor day of the month (1–31).
     * @param weekday    Target weekday.
     * @throws std::invalid_argument if m does not accept a month-day,
     *         month_day is out of range, or weekday is invalid.
     */
    DATETIME_API business_day_convention_roll_weekday(mode               m,
                                                      int                month_day,
                                                      std::chrono::weekday weekday);

    DATETIME_API datetime adjust(const datetime& base_date) const override;

private:
    void validate_rule() const;
    business_day_convention_roll_weekday() = default;

    mode mode_      = mode::same;
    int  month_day_ = 0;
};

}  // namespace datetime
