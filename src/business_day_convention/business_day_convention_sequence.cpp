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

#include "business_day_convention/business_day_convention_sequence.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_sequence::~business_day_convention_sequence() = default;

//-----------------------------------------------------------------------------
business_day_convention_sequence::business_day_convention_sequence(
    std::vector<ptr_const<business_day_convention>>&& adjustments)
    : adjustments_(std::move(adjustments))
{
    validate();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_sequence::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(!adjustments_.empty(), "Cannot adjust date with empty adjustment sequence");

    datetime current_date = base_date;

    // Apply each adjustment in sequence, using the output of the previous adjustment
    // as the input to the next adjustment
    for (const auto& adjustment : adjustments_)
    {
        DATETIME_CHECK_DEBUG(
            adjustment != nullptr,
            "Null adjustment found in sequence - all adjustments must be valid");

        current_date = adjustment->adjust(current_date);
    }

    return current_date;
}

//-----------------------------------------------------------------------------
void business_day_convention_sequence::validate() const
{
    DATETIME_CHECK(
        !adjustments_.empty(),
        "Business day convention sequence cannot be empty - at least one adjustment is required");

    // Validate that all adjustments in the sequence are valid (non-null)
    for (size_t i = 0; i < adjustments_.size(); ++i)
    {
        DATETIME_CHECK(
            adjustments_[i] != nullptr,
            "Adjustment at index ",
            i,
            " is null - all adjustments must be valid pointers");
    }
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_sequence);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_sequence);

}  // namespace datetime
