// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_shift.h"
#include "common/datetime_macros.h"

#include "calendar/calendar.h"

#include <stdexcept>

namespace datetime
{

business_day_convention_shift::business_day_convention_shift(int days, ptr_const<calendar> holidays)
    : business_day_convention(std::move(holidays)), days_(days)
{
    initialize();
}

void business_day_convention_shift::validate() const
{
    DATETIME_CHECK_VALUE(
        !(holidays_ == nullptr), "business_day_convention_shift requires a calendar");
}

business_day_convention_shift::~business_day_convention_shift() = default;

date business_day_convention_shift::adjust(const date& base_date) const
{
    if (days_ == 0)
    {
        return base_date;
    }
    return holidays_->add_business_days(base_date, days_);
}

}  // namespace datetime
