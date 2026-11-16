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

#include "date/business_day_convention.h"

#include "date/calendar.h"
#include "date/datetime_helper.h"
#include "date/tenor.h"
#include "date/year_month_day.h"
#include "util/exception.h"

namespace quarisma
{

//-----------------------------------------------------------------------------
business_day_convention::~business_day_convention() = default;

//-----------------------------------------------------------------------------
datetime business_day_convention::advance(
    const datetime& d, const tenor& t, bool end_of_month) const
{
    QUARISMA_CHECK_DEBUG(
        t.n() >= 0 || t.unit() != tenor_unit_enum::BUSINESS_DAY,
        "Negative business day tenors are not supported");

    // Handle zero tenor - just apply adjustment to the base date
    if (t.n() == 0)
    {
        return adjust(d);
    }

    // Handle calendar day tenors - simple date arithmetic without business day adjustment
    if (t.unit() == tenor_unit_enum::DAY)
    {
        datetime d1 = d;
        d1 += t.n();
        return d1;
    }

    // Handle business day tenors - requires calendar for business day calculations
    if (t.unit() == tenor_unit_enum::BUSINESS_DAY)
    {
        QUARISMA_CHECK(
            holidays_ != nullptr,
            "Calendar is required for business day tenor calculations but was not provided");

        return holidays_->add_business_days(d, t.n());
    }

    // Handle period tenors (weeks, months, years) - add the period then apply adjustment
    datetime d1 = datetime_helper::add_tenor(d, t);

    // For weekly tenors, apply business day adjustment to the result
    if (t.unit() == tenor_unit_enum::WEEK)
    {
        return adjust(d1);
    }

    // For monthly and yearly tenors, handle end-of-month preservation
    if (end_of_month && (t.unit() == tenor_unit_enum::MONTH || t.unit() == tenor_unit_enum::YEAR))
    {
        // If the original date was end-of-month, try to preserve that characteristic
        year_month_day ymd_orig(d);
        if (ymd_orig.is_end_of_month())
        {
            year_month_day ymd_new(d1);
            d1 = ymd_new.end_of_month().to_datetime();
        }
    }

    return adjust(d1);
}

}  // namespace quarisma
