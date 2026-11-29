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

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_FROM_CONVENTION_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_FROM_CONVENTION_H

#include "business_day_convention.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "calendar/calendar.h"

namespace datetime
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
 * - MODIFIED_FOLLOWING_BI_MONTHLY: Following, with month-end and mid-month fallback
 * - MODIFIED_PRECEDING: Preceding, but stay in same month if possible
 * - And many others for specific market practices
 */
class DATETIME_VISIBILITY business_day_convention_from_convention : public business_day_convention
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    DATETIME_API ~business_day_convention_from_convention() override;

    /**
     * @brief Constructs a business day convention from an enum and optional calendar.
     *
     * @param convention The business day convention enum specifying the adjustment rule
     * @param holidays Calendar defining business days and holidays (required for most conventions)
     * For IMMAUD/IMMCAD this is the currency calendar; when omitted it is resolved
     * from AUSY or CATO + CAMO, respectively.
     *
     * @throws std::runtime_error if requires_calendar(convention) and @p holidays is null.
     */
    DATETIME_API business_day_convention_from_convention(
        business_day_convention_enum convention = business_day_convention_enum::UNADJUSTED,
        const ptr_const<calendar>&   holidays   = nullptr);

    /**
     * @brief True if @p convention requires an explicit calendar.
     *
     * FOLLOWING, MODIFIED_FOLLOWING, PRECEDING, MODIFIED_PRECEDING, the NEAREST
     * rules, MODIFIED_FOLLOWING_BI_MONTHLY, LAST_BUSINESS_DAY, FIRST_BUSINESS_DAY,
     * FRN and TBILL do.
     * UNADJUSTED, LAST_DAY, FIRST_DAY, SFE and the IMM rules do not. IMMAUD and
     * IMMCAD accept an explicit currency calendar or resolve their defaults from
     * the registered business centres. TBILL expects the resolved USNY calendar.
     */
    DATETIME_NODISCARD DATETIME_API static bool requires_calendar(
        business_day_convention_enum convention) noexcept;

    /**
     * @brief Adjusts the date according to the specified business day convention.
     *
     * Applies the adjustment rule specified by the convention enum:
     *
     * - UNADJUSTED: Returns the date unchanged
     * - FOLLOWING: Moves to the next business day if the date is a holiday/weekend
     * - PRECEDING: Moves to the previous business day if the date is a holiday/weekend
     * - MODIFIED_FOLLOWING: Like FOLLOWING, but if that moves to next month, use PRECEDING instead
     * - MODIFIED_FOLLOWING_BI_MONTHLY: Also use PRECEDING when days 1-15 would move past day 15;
     *   the PRECEDING fallback is not constrained to the same half-month
     * - MODIFIED_PRECEDING: Like PRECEDING, but if that moves to previous month, use FOLLOWING
     * instead
     * - LAST_DAY: Moves to the last day of the month
     * - FIRST_DAY: Moves to the first day of the month
     * - LAST_BUSINESS_DAY: Moves to the last business day of the month
     * - FIRST_BUSINESS_DAY: Moves to the first business day of the month
     *
     * IMM roll conventions follow FpML RollConventionEnum and OpenGamma Strata's
     * StandardRollConventions. Each one maps any date to that month's IMM date:
     *
     * | Enum (= FpML) | Rule                                                        |
     * |---------------|-------------------------------------------------------------|
     * | `IMM`         | Third Wednesday                                             |
     * | `IMMAUD`      | Sydney business day strictly before the second Friday       |
     * | `IMMCAD`      | Two London business days before the third Wednesday, then   |
     * |               | preceding-or-same on Toronto + Montreal                     |
     * | `IMMNZD`      | First Wednesday strictly after the 9th                         |
     *
     * IMMAUD uses the currency calendar in holidays_; IMMCAD shifts on GBLO
     * and then adjusts on holidays_. If no currency calendar is supplied,
     * IMMAUD resolves AUSY and IMMCAD resolves CATO + CAMO. Registered calendars
     * are captured at construction. Unregistered business centres fall back to
     * Saturday/Sunday weekends, as in Strata. Other IMM rules need no calendar.
     *
     * IMMNZD follows FpML: when the ninth is Wednesday, it rolls to the 16th.
     *
     * IMM_CDS returns the first 20 March/June/September/December on or after
     * the date.
     *
     * FpML rolls that are not IMM dates:
     *
     * | Enum    | Rule                                                              |
     * |---------|-------------------------------------------------------------------|
     * | `FRN`   | MODIFIED_FOLLOWING (month-end rule lives in next()/previous())   |
     * | `SFE`   | Second Friday                                                     |
     * | `TBILL` | Monday of the ISO week, or Tuesday if that Monday is a holiday     |
     *
     * TBILL deliberately differs from Strata's StandardRollConventions.TBILL,
     * which takes the next-or-same Monday and then next-or-same USNY business
     * day. Here the week is kept (a Wednesday maps back to its Monday), so the
     * weekly schedule anchor is the auction date of its own week.
     *
     * @param d The date to adjust
     * @return The adjusted date according to the convention
     *
     * @throws std::invalid_argument if the convention requires a calendar but none was provided
     * @throws std::runtime_error if the calendar operations fail
     */
    DATETIME_API date adjust(const date& d) const override;

    /**
     * @brief Advances @p d by @p t and adjusts the result.
     *
     * For FRN with a nonzero month or year tenor, this is advance(@p d, @p t).
     * A last-business-day start therefore lands on the last business day of
     * the target month, and a negative tenor walks backwards through
     * previous(). Every other case, including FRN with a D, BD or W tenor,
     * uses business_day_convention::roll unchanged. In particular, roll() does
     * not apply next()'s one-month fallback to other conventions.
     *
     * @throws std::invalid_argument for FRN when advance() rejects the input.
     */
    DATETIME_API date roll(const date& d, const tenor& t) const override;

    /**
     * @brief Next date of a chained roll sequence, strictly after @p d.
     *
     * Mirrors Strata RollConvention::next. Unlike the anchor-based schedule
     * grid, each date is derived from the one before it. ISDA 2000 §4.11
     * requires this for FRN, and the schedule uses next()/previous() for FRN only.
     *
     * Rules, in order:
     * 1. @p frequency must be positive and use D, W, M or Y. Business-day steps
     *    are rejected because they are an offset, not a roll frequency.
     * 2. target = @p d + @p frequency, clamped to the month end for M/Y.
     * 3. FRN with an M/Y frequency: if @p d is the last business day of its
     *    month, the result is the last business day of target's month.
     *    Otherwise the result is adjust(target).
     * 4. If the result is not strictly after @p d, retry with
     *    adjust(@p d + 1 month), as Strata does. This covers month-pinned rules
     *    (IMM, SFE, LAST_DAY, ...) used with a sub-monthly frequency.
     * 5. If that still is not after @p d, throw.
     *
     * @param d         The current date of the sequence. Must be valid.
     * @param frequency The roll frequency. Must be positive.
     * @return The adjusted date strictly after @p d.
     *
     * @throws std::invalid_argument for an invalid date, a zero, negative or
     *         business-day frequency, a result outside the supported date
     *         range, or a convention that cannot move forward.
     */
    DATETIME_NODISCARD DATETIME_API date next(const date& d, const tenor& frequency) const;

    /**
     * @brief Previous date of a chained roll sequence, strictly before @p d.
     *
     * Mirrors Strata RollConvention::previous. Applies the same rules as
     * next(), subtracting @p frequency instead. The fallback is
     * adjust(@p d - 1 month), and the result must be strictly before @p d.
     * IMM_CDS, which only rolls forward, therefore throws for a sub-quarterly
     * frequency.
     *
     * @param d         The current date of the sequence. Must be valid.
     * @param frequency The roll frequency. Must be positive; it is subtracted.
     * @return The adjusted date strictly before @p d.
     *
     * @throws std::invalid_argument under the same conditions as next(), or
     *         if the convention cannot move backwards.
     */
    DATETIME_NODISCARD DATETIME_API date previous(const date& d, const tenor& frequency) const;

    /**
     * @brief Signed form of next() and previous().
     *
     * A positive @p step calls next(@p d, @p step). A negative one calls
     * previous(@p d, -@p step).
     *
     * @throws std::invalid_argument for a zero step, or as next()/previous().
     */
    DATETIME_NODISCARD DATETIME_API date advance(const date& d, const tenor& step) const;

    /**
     * @brief The convention this object applies.
     */
    DATETIME_NODISCARD business_day_convention_enum convention() const noexcept
    {
        return convention_;
    }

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
     * @brief Shared body of next() and previous(): @p signed_step already
     * carries the direction; the result must move strictly in that direction.
     */
    date roll_sequence(const date& d, const tenor& signed_step) const;

    /**
     * @brief Initialization method called during construction.
     */
    void initialize();

    /**
     * @brief The business day convention enum specifying the adjustment rule.
     */
    business_day_convention_enum convention_ = business_day_convention_enum::UNADJUSTED;

    /**
     * @brief London shift calendar for IMMCAD, resolved at construction.
     *
     * The currency calendar is always stored in holidays_. IMMCAD shifts on
     * GBLO before adjusting on that currency calendar.
     * Null for every other convention.
     */
    ptr_const<calendar> imm_shift_calendar_;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_FROM_CONVENTION_H
