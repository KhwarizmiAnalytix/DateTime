// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_H
#define DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_H

#include <cstddef>
#include <string>
#include <string_view>

#include "common/datetime_export.h"
#include "day_count_fraction/day_count_context.h"
#include "day_count_fraction/day_count_fraction_enum.h"

namespace datetime
{
class calendar;
class date;
}  // namespace datetime

namespace datetime
{

class day_count_fraction final
{
public:
    DATETIME_API day_count_fraction(day_count_fraction_enum type = day_count_fraction_enum::ACT_365,
        ptr_const<calendar>                                 holiday_list = nullptr);

    /**
     * @brief Builds a day count from its text, such as "ACT/360" or "BUS/252,BRBD".
     *
     * The name is one of from_string(std::string_view) in day_count_fraction_enum.h
     * (docs/day-count-fractions.md); case-sensitive. BUS/252 names its calendar after a
     * comma, as a calendar_registry expression: "BUS/252,BRBD", "BUS/252,BRBD+USNY".
     * Every other day count takes no calendar.
     *
     * @param str Name of the day count, then ",CALENDARS" for BUS/252.
     * @throws std::invalid_argument if the name is unknown, BUS/252 has no calendar, another
     *         day count has one, or a calendar is not registered.
     */
    DATETIME_NODISCARD DATETIME_API static day_count_fraction from_string(std::string_view str);

    ~day_count_fraction() = default;

    /**
     * @brief Year fraction from @p start to @p end; negative when @p end is earlier.
     *
     * @throws std::invalid_argument if either date is invalid, or for ACT/ACT ICMA,
     *         which needs the coupon schedule.
     */
    DATETIME_API double fraction(const date& start, const date& end) const;

    /**
     * @brief Year fraction from @p start to @p end; negative when @p end is earlier.
     *
     * @param context Coupon terms of the accrual; required by ACT/ACT ICMA.
     * @throws std::invalid_argument if a date or a coupon term is invalid.
     */
    DATETIME_API double fraction(
        const date& start, const date& end, const day_count_context& context) const;

    // Excel also offers both overloads of fraction() as DT.YEARFRAC. A method has one Excel
    // name, so these forward; without them only DT.DAY_COUNT_FRACTION.FRACTION exists.

    /// Year fraction from start to end; negative when end is earlier.
    double year_fraction(const date& start, const date& end) const { return fraction(start, end); }

    /**
     * @brief Year fraction from @p start to @p end; negative when @p end is earlier.
     *
     * @param context Coupon terms of the accrual; required by ACT/ACT ICMA.
     */
    double year_fraction(const date& start, const date& end, const day_count_context& context) const
    {
        return fraction(start, end, context);
    }

    day_count_fraction_enum type() const noexcept { return type_; }

    /**
     * @brief Canonical name of the convention, such as "ACT/360"; for BUS/252, followed by
     * the calendar's calendar::to_string(): "BUS/252,BRBD".
     *
     * from_string(to_string()) rebuilds the day count, provided the calendars it names are
     * registered. A BUS/252 on a calendar with no text gives "BUS/252" only.
     */
    DATETIME_NODISCARD DATETIME_API std::string to_string() const;

    /// Equal when the convention is the same and, for BUS/252, so is the calendar: calendars
    /// defined by this library (single, sequence, union) compare by content, any other by identity.
    DATETIME_NODISCARD DATETIME_API bool operator==(const day_count_fraction& rhs) const noexcept;

    /// Consistent with operator==.
    DATETIME_NODISCARD DATETIME_API std::size_t hash() const noexcept;

    /// Calendar of BUS/252; none (None in Python) for every other convention.
    const ptr_const<calendar>& holiday_list() const { return calendar_; }

private:
    static std::size_t hash_calendar(const calendar* value) noexcept;

    DATETIME_API void validate() const;

    DATETIME_API void initialize();

    double days_between_dates(const date& start_date, const date& end_date) const;

    day_count_fraction_enum type_;
    ptr_const<calendar>     calendar_ = nullptr;

    double denominator_;
};
}  // namespace datetime

#endif  // DATETIME_DAY_COUNT_FRACTION_DAY_COUNT_FRACTION_H
