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

#include "common/any_container_precomputed.h"

#include <cstddef>

#include "common/any_object.h"
#include "common/id/object_data_id.h"
#include "common/serialization_macros.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
any_container_precomputed::any_container_precomputed(
    const std::vector<any_id>& ids, const std::vector<double_map_t>& objects)
{
    const auto count = ids.size();

    QUARISMA_CHECK(count == objects.size(), " ids list size is different from object list size ");

    data_map_.clear();
    data_map_.reserve(count);

    update(ids, objects);
}

//-----------------------------------------------------------------------------
void any_container_precomputed::update(
    const std::vector<any_id>& ids, const std::vector<double_map_t>& objects)
{
    const auto count = ids.size();

    for (size_t i = 0; i < count; ++i)
    {
        insert(ids[i], objects[i]);
    }
}

//-----------------------------------------------------------------------------
void any_container_precomputed::insert(const any_id& id, double_map_t object)
{
    if (!contains(id))
    {
        data_map_.emplace(id.hash(), std::move(object));
    }
}

//-----------------------------------------------------------------------------
bool any_container_precomputed::contains(const any_id& id) const
{
    return data_map_.find(id.hash()) != data_map_.end();
}

//-----------------------------------------------------------------------------
void any_container_precomputed::initialize() {}

//-----------------------------------------------------------------------------
any_container_precomputed& any_container_precomputed::operator=(double value)
{
    for (auto& [hash, value_map] : data_map_)
    {
        for (auto& [key, val] : value_map)
        {
            val = value;
        }
    }
    return *this;
}

//-----------------------------------------------------------------------------
any_container_precomputed& any_container_precomputed::operator+=(double scalar)
{
    for (auto& [hash, value_map] : data_map_)
    {
        for (auto& [key, value] : value_map)
        {
            value += scalar;
        }
    }
    return *this;
}

//-----------------------------------------------------------------------------
void any_container_precomputed::set_all_to_zero()
{
    // Using direct assignment with 0.0 rather than multiplication
    *this = 0.0;
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(any_container_precomputed);
}  // namespace quarisma
