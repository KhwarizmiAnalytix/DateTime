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

#pragma once

#include "common/datetime_export.h"
#include "tenor.h"

namespace datetime
{
enum class stub_placement_enum : int
{
    FRONT,
    BACK
};

enum class stub_period_enum : int
{
    LONG,
    SHORT
};

struct DATETIME_VISIBILITY stub
{
private:
    stub_placement_enum placement_;
    bool                is_period_;
    union stub_type
    {
        stub_period_enum period_;
        tenor            minimum_period_;
        stub_type(stub_period_enum period) : period_(period) {}
        stub_type(tenor min_period) : minimum_period_(min_period) {}
    } type_;

public:
    stub(stub_placement_enum placement, stub_period_enum period)
        : placement_(placement), is_period_(true), type_(period)
    {
    }

    stub(stub_placement_enum placement, tenor minimum_period)
        : placement_(placement), is_period_(false), type_(minimum_period)
    {
    }

    stub_placement_enum placement() const noexcept { return placement_; }

    tenor minimum_tenor(tenor frequency) const
    {
        if (is_period_)
        {
            if (period() == stub_period_enum::SHORT)
            {
                return tenor(0, tenor_unit_enum::DAY);
            }
            return frequency;
        }
        else
        {
            return minimum_period();
        }
    }

    // Add accessors to safely get the current value
    DATETIME_API stub_period_enum period() const;

    DATETIME_API tenor minimum_period() const;
};

}  // namespace datetime
