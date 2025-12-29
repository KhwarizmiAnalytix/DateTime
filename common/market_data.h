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

#include <limits>

#include "UtilModule.h"
#include "common/aad_state_parameters_manager.h"
#include "common/object_data.h"
#include "common/wrapping_hints.h"
#include "date/datetime.h"

namespace quarisma
{
class any_container;
class any_dates;
class any_container_precomputed;
class any_id;

class UTIL_VISIBILITY market_data : public object_data, public aad_state_parameters_manager
{
public:
    ~market_data() override = default;

    const quarisma::datetime& valuation_date() const { return valuation_date_; };

    QUARISMA_WRAPEXCLUDE virtual void finalize(const datetime&) {};

    virtual void update_precomputed_container(
        any_container_precomputed& /*output*/,
        const any_id& /*id*/,
        const any_dates& /*trades_dates*/) const {};

    void finalize_aad(QUARISMA_UNUSED double* state_parameters_aad) const override {};

protected:
    market_data() = default;

    explicit market_data(const quarisma::datetime& valuation_date)
        : valuation_date_(valuation_date) {};

    datetime valuation_date_;
};
}  // namespace quarisma
