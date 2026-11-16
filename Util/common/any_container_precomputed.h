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

#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "UtilModule.h"
#include "common/id/any_id.h"
#include "common/macros.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "util/exception.h"
#include "util/flat_hash.h"

namespace quarisma
{
class UTIL_VISIBILITY any_container_precomputed
{
public:
    any_container_precomputed() = default;

    ~any_container_precomputed() = default;

    UTIL_API any_container_precomputed(
        const std::vector<any_id>& ids, const std::vector<double_map_t>& objects);

    any_container_precomputed(size_t size) { data_map_.reserve(size); };

    UTIL_API void insert(const any_id& id, double_map_t object);

    UTIL_API void update(const std::vector<any_id>& ids, const std::vector<double_map_t>& objects);

    UTIL_API bool contains(const any_id& id) const;

    QUARISMA_FORCE_INLINE double_map_t at(const any_id& id) const { return data_map_.at(id.hash()); };

    QUARISMA_FORCE_INLINE double_map_t& operator[](const any_id& key)
    {
        return data_map_[key.hash()];
    }

    QUARISMA_FORCE_INLINE void clear() { data_map_.clear(); }

    QUARISMA_FORCE_INLINE double_map_t& operator[](size_t hash) { return data_map_[hash]; }

    UTIL_API any_container_precomputed& operator=(double value);

    UTIL_API any_container_precomputed& operator+=(double scalar);

    UTIL_API void set_all_to_zero();

private:
    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, any_container_precomputed, data_map_);

    container_map_t data_map_;
};
}  // namespace quarisma
