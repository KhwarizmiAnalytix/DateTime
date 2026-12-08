// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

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
    initialize();
}

//-----------------------------------------------------------------------------
date business_day_convention_sequence::adjust(const date& base_date) const
{
    date current_date = base_date;

    // Apply each adjustment in sequence, using the output of the previous adjustment
    // as the input to the next adjustment
    for (const auto& adjustment : adjustments_)
    {
        current_date = adjustment->adjust(current_date);
    }

    return current_date;
}

//-----------------------------------------------------------------------------
ptr_const<business_day_convention> business_day_convention_sequence::compose(
    ptr_const<business_day_convention> first, ptr_const<business_day_convention> second)
{
    if (!first)
    {
        return second;
    }
    if (!second)
    {
        return first;
    }
    return util::make_ptr_const<business_day_convention_sequence>(
        std::vector<ptr_const<business_day_convention>>{std::move(first), std::move(second)});
}

//-----------------------------------------------------------------------------
void business_day_convention_sequence::validate() const
{
    DATETIME_CHECK_VALUE(!adjustments_.empty(),
        "Business day convention sequence cannot be empty - at least one adjustment is required");

    // Validate that all adjustments in the sequence are valid (non-null)
    for (const auto& adjustment : adjustments_)
    {
        DATETIME_CHECK_VALUE(
            adjustment != nullptr, "Adjustment is null - all adjustments must be valid pointers");
    }
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_sequence);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_sequence);

}  // namespace datetime
