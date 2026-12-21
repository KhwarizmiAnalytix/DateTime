// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_SEQUENCE_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_SEQUENCE_H

#include <vector>

#include "business_day_convention.h"

namespace datetime
{

/**
 * @brief A collection of zero or more business_day_conventions that are applied in sequence to the
 * base date.
 *
 * This class allows chaining multiple business day conventions together, applying them
 * sequentially to a base date. Each convention in the sequence receives the output
 * of the previous convention as its input.
 *
 * Example usage:
 * - First adjust to the 15th day of the month
 * - Then adjust to the next Wednesday
 * - Finally apply a holiday calendar adjustment
 *
 * The sequence ensures that complex date adjustment rules can be composed from
 * simpler, reusable components.
 */
class DATETIME_VISIBILITY business_day_convention_sequence : public business_day_convention
{
public:
    /**
     * @brief Virtual destructor for proper cleanup.
     */
    DATETIME_API ~business_day_convention_sequence() override;

    /**
     * @brief Constructs a sequence of date adjustments.
     *
     * Creates a sequence that will apply the given adjustments in order.
     * Each adjustment receives the result of the previous adjustment as input.
     *
     * @param adjustments A vector of business_day_convention pointers to apply in sequence
     *
     * @throws std::invalid_argument if the adjustments vector is empty
     *
     * @note The adjustments are stored as const pointers, ensuring they cannot be
     *       modified after construction, which provides thread safety guarantees.
     */
    DATETIME_API explicit business_day_convention_sequence(
        std::vector<ptr_const<business_day_convention>>&& adjustments);

    /**
     * @brief Applies the sequence of date adjustments to the base date.
     *
     * Iterates through all adjustments in the sequence, applying each one
     * to the result of the previous adjustment. The first adjustment receives
     * the original base_date as input.
     *
     * @param base_date The base date to adjust
     * @return The final adjusted date after applying all adjustments in sequence
     *
     * @note If the sequence is empty, returns the base_date unchanged
     * @note Each adjustment in the sequence must be valid (non-null)
     */
    DATETIME_API date adjust(const date& base_date) const override;

    /**
     * @brief Advances a date by a tenor, then applies the later conventions.
     *
     * - Invalid tenor: throws. Missing date: returned unchanged.
     * - Zero tenor: adjust(d).
     * - Calendar-day tenor (D): d + t, with no adjustment.
     * - Business-day tenor (B): t business days on the one calendar that the
     *   steps name. No further adjustment, as for a single convention. Throws
     *   when no step has a calendar or when the steps name different calendars,
     *   since choosing one of them would be arbitrary.
     * - W, M, Y: the first step rolls d, so a start-dependent rule such as FRN
     *   keeps its month-end behaviour; each later step adjusts the result.
     *
     * A nested sequence counts as its steps in order.
     */
    DATETIME_API date roll(const date& d, const tenor& t) const override;

    /**
     * @brief Composes two optional conventions: @p first, then @p second.
     *
     * Null operands are identity and are skipped, so the result is null when both
     * are null, the non-null operand when only one is set, and a two-step
     * sequence otherwise. Models an FpML offset followed by its date adjustment
     * (cf. Strata DaysAdjustment, whose trailing BusinessDayAdjustment is part of
     * the same object).
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<business_day_convention> compose(
        ptr_const<business_day_convention> first, ptr_const<business_day_convention> second);

private:
    business_day_convention_sequence() = default;
    /**
     * @brief Validates the adjustment sequence during construction.
     *
     * Ensures that:
     * - The adjustments vector is not empty
     * - All adjustment pointers are valid (non-null)
     */
    void validate() const;

    /**
     * @brief Initialization method called during construction.
     */
    void initialize() { validate(); }

    /// Appends the non-null calendar of every step, descending into nested sequences.
    void collect_calendars(std::vector<ptr_const<calendar>>& out) const;

    /**
     * @brief The sequence of business day conventions to apply.
     *
     * These are applied in order, with each receiving the output of the previous
     * adjustment as its input.
     */
    std::vector<ptr_const<business_day_convention>> adjustments_;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_SEQUENCE_H
