// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_sequence.h"
#include "common/datetime_macros.h"
#include "src/calendar/calendar_equality.h"
#include "src/date_range.h"

#include "calendar/calendar.h"
#include "date.h"
#include "tenor/tenor.h"

#include <cstddef>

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
date business_day_convention_sequence::roll(const date& d, const tenor& t) const
{
    DATETIME_CHECK_VALUE(t.unit() != tenor_unit_enum::INVALID, "Cannot roll by an invalid tenor");
    // Each branch checks the range of its start or result.
    if (d.invalid())
    {
        return d;
    }

    if (t.n() == 0)
    {
        return detail::debug_checked_date(adjust(d));
    }

    if (t.unit() == tenor_unit_enum::DAY)
    {
        return d + t;
    }

    if (t.unit() == tenor_unit_enum::BUSINESS_DAY)
    {
        std::vector<ptr_const<calendar>> calendars;
        collect_calendars(calendars);
        DATETIME_CHECK_VALUE(!calendars.empty(),
            "Calendar is required for business day tenor calculations but was not provided");
        for (std::size_t i = 1; i < calendars.size(); ++i)
        {
            DATETIME_CHECK_VALUE(detail::same_calendar(calendars.front(), calendars[i]),
                "A business day roll on a sequence needs one calendar, but its steps name "
                "different calendars");
        }
        return detail::debug_checked_date(calendars.front()->add_business_days(d, t.n()));
    }

    // The first step owns the period: FRN, say, depends on the start date.
    date current = adjustments_.front()->roll(d, t);
    for (std::size_t i = 1; i < adjustments_.size(); ++i)
    {
        current = adjustments_[i]->adjust(current);
    }
    return detail::debug_checked_date(current);
}

//-----------------------------------------------------------------------------
void business_day_convention_sequence::collect_calendars(
    std::vector<ptr_const<calendar>>& out) const
{
    for (const auto& adjustment : adjustments_)
    {
        if (const auto* nested =
                dynamic_cast<const business_day_convention_sequence*>(adjustment.get()))
        {
            nested->collect_calendars(out);
        }
        else if (const auto& holidays = holidays_of(*adjustment))
        {
            out.push_back(holidays);
        }
    }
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
