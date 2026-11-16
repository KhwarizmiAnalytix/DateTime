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

#include "stub.h"


namespace datetime
{
stub_period_enum stub::period() const
{
    DATETIME_CHECK_DEBUG(is_period_, "Stub is not a period type");
    return type_.period_;
}

tenor stub::minimum_period() const
{
    DATETIME_CHECK_DEBUG(!is_period_, "Stub is not a period type");
    return type_.minimum_period_;
}
}  // namespace datetime
