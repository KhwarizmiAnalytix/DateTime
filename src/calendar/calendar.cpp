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

#include "calendar/calendar.h"

namespace datetime
{
//-----------------------------------------------------------------------------
calendar::~calendar() = default;

//-----------------------------------------------------------------------------
int calendar::number_of_business_days_in_year(int year) const
{
    return number_of_business_days(date(year, 1, 1), date(year + 1, 1, 1));
}

}  // namespace datetime
