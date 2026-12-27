// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_offset.h"
#include "common/datetime_macros.h"
#include "src/date_range.h"

#include "calendar/calendar.h"

#include <stdexcept>

namespace datetime
{

business_day_convention_offset::business_day_convention_offset(
    tenor amount, ptr_const<calendar> holidays)
    : business_day_convention(std::move(holidays)), amount_(amount)
{
    initialize();
}

void business_day_convention_offset::validate() const
{
    DATETIME_CHECK_VALUE(!amount_.empty(), "business_day_convention_offset requires a tenor");
    DATETIME_CHECK_VALUE(amount_.unit() != tenor_unit_enum::BUSINESS_DAY || holidays_ != nullptr,
        "business_day_convention_offset requires a calendar for business days");
}

business_day_convention_offset::~business_day_convention_offset() = default;

date business_day_convention_offset::adjust(const date& base_date) const
{
    if (base_date.invalid())
    {
        return base_date;
    }
    if (amount_.unit() != tenor_unit_enum::BUSINESS_DAY)
    {
        return base_date + amount_;
    }
    detail::debug_checked_date(base_date);
    return detail::debug_checked_date(holidays_->add_business_days(base_date, amount_.n()));
}

}  // namespace datetime
