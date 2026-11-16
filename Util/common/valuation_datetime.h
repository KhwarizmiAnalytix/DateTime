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

#pragma once

#include "UtilModule.h"
#include "common/market_data.h"
#include "common/serialization_macros.h"
#include "date/datetime.h"

namespace quarisma
{
class UTIL_VISIBILITY valuation_datetime final : public market_data
{
public:
    ~valuation_datetime() override = default;

    valuation_datetime(const datetime& date) noexcept : market_data(date) { initialize(); };

    UTIL_API void update_precomputed_container(
        any_container_precomputed& output,
        const any_id&              id,
        const any_dates&           trades_dates) const override;

private:
    valuation_datetime() = default;

    void validate();

    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, valuation_datetime, valuation_date_);
};
}  // namespace quarisma
