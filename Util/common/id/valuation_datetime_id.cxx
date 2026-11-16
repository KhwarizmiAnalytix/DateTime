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

#include "common/id/valuation_datetime_id.h"

#include "common/archiver_wrapper.h"
#include "common/key.h"
#include "common/serialization_macros.h"
#include "serialization.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
valuation_datetime_id::valuation_datetime_id()
{
    initialize();
}

//-----------------------------------------------------------------------------
valuation_datetime_id::~valuation_datetime_id() = default;

//-----------------------------------------------------------------------------
std::string valuation_datetime_id::to_string() const
{
    return {};
}

//-----------------------------------------------------------------------------
void valuation_datetime_id::initialize()
{
    hash_ = key("valuation_datetime_id").hash();
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(valuation_datetime_id);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(valuation_datetime_id);
}  // namespace quarisma
