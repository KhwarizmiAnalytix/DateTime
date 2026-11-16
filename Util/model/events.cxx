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

#include "model/events.h"

#include <numeric>

#include "common/serialization_macros.h"
#include "util/exception.h"

namespace quarisma
{
void events::sort_by_date()
{
    std::vector<size_t> indices(event_dates_.size());
    std::iota(indices.begin(), indices.end(), 0);

    std::sort(
        indices.begin(),
        indices.end(),
        [this](size_t i1, size_t i2) { return event_dates_[i1] < event_dates_[i2]; });

    std::vector<datetime> sorted_dates;
    std::vector<double>   sorted_weights;
    sorted_dates.reserve(event_dates_.size());
    sorted_weights.reserve(event_dates_.size());

    for (size_t idx : indices)
    {
        sorted_dates.push_back(event_dates_[idx]);
        sorted_weights.push_back(event_weights_[idx]);
    }

    event_dates_   = std::move(sorted_dates);
    event_weights_ = std::move(sorted_weights);
}

//-----------------------------------------------------------------------------
void events::initialize()
{
    validate();
};

//-----------------------------------------------------------------------------
void events::validate() const
{
    QUARISMA_CHECK(
        event_dates_.size() == event_weights_.size(),
        "Dates and weights vectors must have the same size");
};

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(events);
}  // namespace quarisma