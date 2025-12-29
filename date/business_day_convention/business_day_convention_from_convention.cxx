/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#include "date/business_day_convention/business_day_convention_from_convention.h"

#include "date/calendar.h"
#include "date/datetime_helper.h"
#include "date/year_month_day.h"

namespace quarisma
{

//-----------------------------------------------------------------------------
business_day_convention_from_convention::~business_day_convention_from_convention() = default;

//-----------------------------------------------------------------------------
business_day_convention_from_convention::business_day_convention_from_convention(
    business_day_convention_enum convention, const ptr_const<calendar>& holidays)
    : business_day_convention(holidays), convention_(convention)
{
    initialize();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_from_convention::adjust(const datetime& d) const
{
    switch (convention_)
    {
    case business_day_convention_enum::UNADJUSTED:
        // No adjustment - return the date unchanged
        return d;

    case business_day_convention_enum::FOLLOWING:
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for FOLLOWING convention but was not provided");
        return holidays_->next_business_day(d);

    case business_day_convention_enum::MODIFIED_FOLLOWING:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for MODIFIED_FOLLOWING convention but was not provided");

        auto adjusted = holidays_->next_business_day(d);

        // If adjustment moved to next month, use preceding instead to stay in same month
        if (year_month_day(adjusted).month != year_month_day(d).month)
        {
            adjusted = holidays_->previous_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::PRECEDING:
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for PRECEDING convention but was not provided");
        return holidays_->previous_business_day(d);

    case business_day_convention_enum::MODIFIED_PRECEDING:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for MODIFIED_PRECEDING convention but was not provided");

        auto adjusted = holidays_->previous_business_day(d);

        // If adjustment moved to previous month, use following instead to stay in same month
        if (year_month_day(adjusted).month != year_month_day(d).month)
        {
            adjusted = holidays_->next_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::LAST_DAY:
    {
        year_month_day ymd(d);
        return ymd.end_of_month().to_datetime();
    }

    case business_day_convention_enum::FIRST_DAY:
    {
        year_month_day ymd(d);
        return ymd.first_day_of_month().to_datetime();
    }

    case business_day_convention_enum::LAST_BUSINESS_DAY:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for LAST_BUSINESS_DAY convention but was not provided");

        year_month_day ymd(d);
        auto           last_day = ymd.end_of_month().to_datetime();
        return holidays_->previous_business_day(last_day);
    }

    case business_day_convention_enum::FIRST_BUSINESS_DAY:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for FIRST_BUSINESS_DAY convention but was not provided");

        year_month_day ymd(d);
        auto           first_day = ymd.first_day_of_month().to_datetime();
        return holidays_->next_business_day(first_day);
    }

    case business_day_convention_enum::FX_FORWARD:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for FX_FORWARD convention but was not provided");

        // FX forward convention: if date is a business day, return it; otherwise move to next business day
        if (holidays_->is_business_day(d))
        {
            return d;
        }
        return holidays_->next_business_day(d);
    }

    case business_day_convention_enum::KOREAN:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr, "Calendar required for KOREAN convention but was not provided");

        auto adjusted = holidays_->next_business_day(d);

        // Korean convention: if adjustment results in Saturday, move to preceding business day
        if (adjusted.week_day() == week_day_enum::SATURDAY)
        {
            adjusted = holidays_->previous_business_day(adjusted);
        }
        return adjusted;
    }

    case business_day_convention_enum::ISRAELI:
    {
        QUARISMA_CHECK_DEBUG(
            holidays_ != nullptr, "Calendar required for ISRAELI convention but was not provided");

        // Israeli convention: if date is business day, move to next; otherwise move to previous
        if (holidays_->is_business_day(d))
        {
            return holidays_->next_business_day(d);
        }
        else
        {
            return holidays_->previous_business_day(d);
        }
    }

    default:
        QUARISMA_CHECK(false, "Unsupported business day convention: ", static_cast<int>(convention_));
        return d;  // Should never reach here
    }
}

//-----------------------------------------------------------------------------
void business_day_convention_from_convention::validate() const
{
    // Check if the convention requires a calendar
    bool requires_calendar =
        (convention_ != business_day_convention_enum::UNADJUSTED &&
         convention_ != business_day_convention_enum::LAST_DAY &&
         convention_ != business_day_convention_enum::FIRST_DAY);

    if (requires_calendar)
    {
        QUARISMA_CHECK(
            holidays_ != nullptr,
            "Calendar is required for convention ",
            static_cast<int>(convention_),
            " but was not provided");
    }

    // Validate that the convention enum value is within expected range
    QUARISMA_CHECK_DEBUG(
        static_cast<int>(convention_) >= 0,
        "Invalid business day convention enum value: ",
        static_cast<int>(convention_));
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(business_day_convention_from_convention);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(business_day_convention_from_convention);

}  // namespace quarisma
