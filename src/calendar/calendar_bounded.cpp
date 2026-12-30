// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_bounded.h"

#include <utility>

#include "common/datetime_macros.h"

namespace datetime
{

//-----------------------------------------------------------------------------
calendar_bounded::~calendar_bounded() = default;

//-----------------------------------------------------------------------------
calendar_bounded::calendar_bounded(
    ptr_const<calendar> holidays, const date& first_date, const date& last_date)
    : holidays_(std::move(holidays)), first_date_(first_date), last_date_(last_date)
{
    validate();
    first_date_ = date(first_date_.to_sys_days());
    last_date_  = date(last_date_.to_sys_days());
}

//-----------------------------------------------------------------------------
void calendar_bounded::validate() const
{
    DATETIME_CHECK_VALUE(holidays_ != nullptr, "calendar_bounded: calendar is null");
    DATETIME_CHECK_VALUE(!first_date_.invalid() && !last_date_.invalid() &&
                             first_date_.to_sys_days() <= last_date_.to_sys_days(),
        "A calendar's coverage needs valid dates, the first on or before the last");
}

//-----------------------------------------------------------------------------
void calendar_bounded::require_covered(const date& day) const
{
    DATETIME_CHECK_VALUE(day.invalid() || (day.to_sys_days() >= first_date_.to_sys_days() &&
                                              day.to_sys_days() <= last_date_.to_sys_days()),
        "Date {} is outside the calendar's coverage from {} to {}",
        day.to_string(),
        first_date_.to_string(),
        last_date_.to_string());
}

//-----------------------------------------------------------------------------
date calendar_bounded::add_business_days(const date& from, int number_of_business_days) const
{
    const date result = holidays_->add_business_days(from, number_of_business_days);
    if (number_of_business_days != 0 && !from.invalid())
    {
        // The days examined run from the one after @p from to the result.
        require_covered(from + (number_of_business_days > 0 ? 1 : -1));
        require_covered(result);
    }
    return result;
}

//-----------------------------------------------------------------------------
bool calendar_bounded::is_business_day(const date& date) const
{
    require_covered(date);
    return holidays_->is_business_day(date);
}

//-----------------------------------------------------------------------------
date calendar_bounded::next_business_day(const date& date) const
{
    require_covered(date);
    const datetime::date result = holidays_->next_business_day(date);
    require_covered(result);
    return result;
}

//-----------------------------------------------------------------------------
date calendar_bounded::previous_business_day(const date& date) const
{
    require_covered(date);
    const datetime::date result = holidays_->previous_business_day(date);
    require_covered(result);
    return result;
}

//-----------------------------------------------------------------------------
int calendar_bounded::number_of_business_days(const date& from_date, const date& to_date) const
{
    if (!from_date.invalid() && !to_date.invalid() &&
        from_date.to_sys_days() != to_date.to_sys_days())
    {
        const bool forward = from_date.to_sys_days() < to_date.to_sys_days();
        require_covered(forward ? from_date : to_date);
        require_covered((forward ? to_date : from_date) - 1);
    }
    return holidays_->number_of_business_days(from_date, to_date);
}

//-----------------------------------------------------------------------------
std::vector<date> calendar_bounded::business_days(const date& from_date, const date& to_date) const
{
    if (!from_date.invalid() && !to_date.invalid() &&
        from_date.to_sys_days() < to_date.to_sys_days())
    {
        require_covered(from_date);
        require_covered(to_date - 1);
    }
    return holidays_->business_days(from_date, to_date);
}

//-----------------------------------------------------------------------------
bool calendar_bounded::is_weekend(const date& date) const
{
    return holidays_->is_weekend(date);
}

//-----------------------------------------------------------------------------
bool calendar_bounded::has_weekends() const
{
    return holidays_->has_weekends();
}

//-----------------------------------------------------------------------------
bool calendar_bounded::has_holidays() const
{
    return holidays_->has_holidays();
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(calendar_bounded);
DATETIME_REGISTER_DERIVED_SERIALIZATION(calendar_bounded);

}  // namespace datetime
