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

#include <cstddef>
#include <string>

#include "UtilModule.h"
#include "common/id/market_data_id.h"
#include "common/serialization_macros.h"

namespace quarisma
{
class UTIL_VISIBILITY valuation_datetime_id : public market_data_id
{
public:
    UTIL_API valuation_datetime_id();

    UTIL_API ~valuation_datetime_id() override;

    UTIL_API std::string to_string() const override;

private:
    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT_EMPTY(UTIL_API, valuation_datetime_id);
};
}  // namespace quarisma
