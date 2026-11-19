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

#include "business_day_convention/business_day_convention_from_convention.h"

#include "calendar.h"
#include "datetime_helper.h"
#include "date.h"

namespace datetime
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
date business_day_convention_from_convention::adjust(const date& d) const
{
    switch (convention_)
    {
    case business_day_convention_enum::UNADJUSTED:
        // No adjustment - return the date unchanged
        return d;

    case business_day_convention_enum::FOLLOWING:
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for FOLLOWING convention but was not provided");
        return holidays_->next_business_day(d);

    case business_day_convention_enum::MODIFIED_FOLLOWING:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for MODIFIED_FOLLOWING convention but was not provided");

        auto adjusted = holidays_->next_business_day(d);

        // If adjustment moved to next month, use preceding instead to stay in same month
        if (adjusted.ymd().month() != d.ymd().month())
        {
            adjusted = holidays_->previous_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::PRECEDING:
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for PRECEDING convention but was not provided");
        return holidays_->previous_business_day(d);

    case business_day_convention_enum::MODIFIED_PRECEDING:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for MODIFIED_PRECEDING convention but was not provided");

        auto adjusted = holidays_->previous_business_day(d);

        // If adjustment moved to previous month, use following instead to stay in same month
        if (adjusted.ymd().month() != d.ymd().month())
        {
            adjusted = holidays_->next_business_day(d);
        }
        return adjusted;
    }

    case business_day_convention_enum::LAST_DAY:
    {
        return end_of_month(d.ymd());
    }

    case business_day_convention_enum::FIRST_DAY:
    {
        return first_day_of_month(d.ymd());
    }

    case business_day_convention_enum::LAST_BUSINESS_DAY:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for LAST_BUSINESS_DAY convention but was not provided");

        const date last_day = end_of_month(d.ymd());
        return holidays_->previous_business_day(last_day);
    }

    case business_day_convention_enum::FIRST_BUSINESS_DAY:
    {
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr,
            "Calendar required for FIRST_BUSINESS_DAY convention but was not provided");

        const date first_day = first_day_of_month(d.ymd());
        return holidays_->next_business_day(first_day);
    }

    case business_day_convention_enum::FX_FORWARD:
    {
        DATETIME_CHECK_DEBUG(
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
        DATETIME_CHECK_DEBUG(
            holidays_ != nullptr, "Calendar required for KOREAN convention but was not provided");

        auto adjusted = holidays_->next_business_day(d);

        // Korean convention: if adjustment results in Saturday, move to preceding business day
        if (adjusted.weekday() == std::chrono::Saturday)
        {
            adjusted = holidays_->previous_business_day(adjusted);
        }
        return adjusted;
    }

    case business_day_convention_enum::ISRAELI:
    {
        DATETIME_CHECK_DEBUG(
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
        DATETIME_CHECK(false, "Unsupported business day convention: ", static_cast<int>(convention_));
        return d;  // Should never reach here
    }
}

//-----------------------------------------------------------------------------
void business_day_convention_from_convention::validate() const
{
    DATETIME_CHECK_DEBUG(
        static_cast<int>(convention_) >= 0,
        "Invalid business day convention enum value: ",
        static_cast<int>(convention_));
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_from_convention);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_from_convention);

}  // namespace datetime
