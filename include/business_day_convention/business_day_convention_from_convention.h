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
     *
     * @throws std::runtime_error if requires_calendar(convention) and @p holidays is null.
     */
    DATETIME_API business_day_convention_from_convention(
        business_day_convention_enum convention = business_day_convention_enum::UNADJUSTED,
        const ptr_const<calendar>&   holidays   = nullptr);

    /**
     * @brief True if @p convention adjusts against its own calendar.
     *
     * FOLLOWING, MODIFIED_FOLLOWING, PRECEDING, MODIFIED_PRECEDING,
     * LAST_BUSINESS_DAY and FIRST_BUSINESS_DAY do.
     * UNADJUSTED, LAST_DAY, FIRST_DAY and the IMM rules do not; the IMM rules
     * read the registered business-centre calendars instead.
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
     * | `IMMNZD`      | First Wednesday on or after the 9th                         |
     *
     * IMM rules do not use the convention's own calendar. IMMAUD and IMMCAD
     * read the calendars registered (calendar_registry::register_calendar) under the
     * FpML business-centre codes `AUSY`, `GBLO`, `CATO` and `CAMO`. They are
     * resolved once, when the convention is constructed. If a code is not
     * registered, a Saturday/Sunday weekend calendar is used instead, as in Strata.
     *
     * IMMNZD treats the 9th as inclusive, as Strata does. FpML's text says
     * "first Wednesday after the ninth", so a month whose 9th is a Wednesday
     * rolls to the 9th here, not the 16th.
     *
     * IMM_CDS is not supported yet.
     *
     * @param d The date to adjust
     * @return The adjusted date according to the convention
     *
     * @throws std::invalid_argument if the convention requires a calendar but none was provided
     * @throws std::runtime_error if the calendar operations fail
     */
    DATETIME_API date adjust(const date& d) const override;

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
    void initialize();

    /**
     * @brief The business day convention enum specifying the adjustment rule.
     */
    business_day_convention_enum convention_ = business_day_convention_enum::UNADJUSTED;

    /**
     * @brief Market calendars for IMMAUD and IMMCAD, resolved at construction.
     *
     * IMMAUD: shift = AUSY. IMMCAD: shift = GBLO, adjust = CATO + CAMO.
     * Null for every other convention.
     */
    ptr_const<calendar> imm_shift_calendar_;
    ptr_const<calendar> imm_adjust_calendar_;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_FROM_CONVENTION_H
