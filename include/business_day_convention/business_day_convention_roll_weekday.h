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

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ROLL_WEEKDAY_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ROLL_WEEKDAY_H

#include "business_day_convention_weekday.h"

namespace datetime
{

/**
 * @brief Unified weekday-roll convention covering six anchoring modes.
 *
 * | Mode     | Factory string   | Behaviour                                               |
 * |----------|------------------|---------------------------------------------------------|
 * | SAME     | (WD)             | Weekday in the same ISO week as the base date           |
 * | PREVIOUS | (PREVIOUS_WD)    | Last WD on or before the base date                      |
 * | NEXT     | (NEXT_WD)        | First WD on or after the base date                      |
 * | BEFORE   | (WD<=d)          | Last WD on or before day-d of the base date's month     |
 * | AFTER    | (WD>=d)          | First WD on or after day-d of the base date's month     |
 * | STRICTLY_BEFORE | (WD<d)    | Last WD strictly before day-d of the base date's month  |
 * | STRICTLY_AFTER  | (WD>d)    | First WD strictly after day-d of the base date's month  |
 * | LAST     | (LAST_WD)        | Last occurrence of WD in the base date's month          |
 *
 * SAME, PREVIOUS, NEXT, and LAST take only a weekday; BEFORE, AFTER, STRICTLY_BEFORE and
 * STRICTLY_AFTER also take a month-day anchor (1–31, clamped to the month length at adjust time).
 * The result of these four may fall in the adjacent month: (MONDAY<=3) in February 2024 is
 * 2024-01-29.
 */
class DATETIME_VISIBILITY business_day_convention_roll_weekday
    : public business_day_convention_weekday
{
public:
    enum class mode : int
    {
        SAME,             ///< Same ISO week
        PREVIOUS,         ///< Nearest WD on or before base date
        NEXT,             ///< Nearest WD on or after base date
        BEFORE,           ///< On or before anchor day of month
        AFTER,            ///< On or after anchor day of month
        LAST,             ///< Last in month
        STRICTLY_BEFORE,  ///< Strictly before anchor day of month
        STRICTLY_AFTER    ///< Strictly after anchor day of month
    };

    DATETIME_API ~business_day_convention_roll_weekday() override;

    /**
     * @brief Constructs a SAME, PREVIOUS, NEXT, or LAST mode convention (no month-day anchor).
     * @param m        Must be mode::SAME, mode::PREVIOUS, mode::NEXT, or mode::LAST.
     * @param weekday  Target weekday.
     * @throws std::invalid_argument if m requires a month-day or weekday is invalid.
     */
    DATETIME_API business_day_convention_roll_weekday(mode m, std::chrono::weekday weekday);

    /**
     * @brief Constructs a BEFORE, AFTER, STRICTLY_BEFORE or STRICTLY_AFTER convention.
     * @param m          Must be mode::BEFORE, AFTER, STRICTLY_BEFORE or STRICTLY_AFTER.
     * @param month_day  Anchor day of the month (1–31).
     * @param weekday    Target weekday.
     * @throws std::invalid_argument if m does not accept a month-day,
     *         month_day is out of range, or weekday is invalid.
     */
    DATETIME_API business_day_convention_roll_weekday(
        mode m, int month_day, std::chrono::weekday weekday);

    DATETIME_API date adjust(const date& base_date) const override;

private:
    void validate() const;
    void initialize() { validate(); }
    business_day_convention_roll_weekday() = default;

    mode mode_      = mode::SAME;
    int  month_day_ = 0;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_ROLL_WEEKDAY_H
