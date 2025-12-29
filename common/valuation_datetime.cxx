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

#include "common/valuation_datetime.h"

#include "common/any_container.h"
#include "common/any_container_precomputed.h"
#include "common/any_dates.h"
#include "common/id/valuation_datetime_id.h"
#include "common/serialization_macros.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
void valuation_datetime::update_precomputed_container(
    any_container_precomputed& /*output*/,
    const any_id& /*id*/,
    const any_dates& /*trades_dates*/) const
{
    QUARISMA_NOT_IMPLEMENTED("");
}

//-----------------------------------------------------------------------------
void valuation_datetime::initialize()
{
    validate();
};

//-----------------------------------------------------------------------------
void valuation_datetime::validate()
{
    QUARISMA_CHECK(!valuation_date_.invalid(), "valuation_date_ is not initialized");
};

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(valuation_datetime);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(valuation_datetime);
}  // namespace quarisma