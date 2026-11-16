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
#include <vector>

#include "UtilModule.h"
#include "common/any_object.h"
#include "common/discovery_result.h"
#include "common/id/any_id.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "util/exception.h"
#include "util/flat_hash.h"
#include "util/logger.h"

namespace quarisma
{
class datetime;

/**
 * @class any_container
 * @brief A high-performance container for storing heterogeneous objects with type-safe access
 *
 * The any_container class provides a unified storage mechanism for different types of objects
 * (market_data, life_cycle_data, config_data) identified by their corresponding any_id keys.
 * It supports efficient lookup, insertion, and discovery operations with automatic dependency
 * resolution through the generic builder system.
 *
 * Key features:
 * - Type-safe storage and retrieval of heterogeneous objects
 * - Automatic object discovery and dependency resolution
 * - High-performance hash-based lookup with O(1) average complexity
 * - Thread-safe discovery operations using local state tracking
 * - Comprehensive serialization support
 * - Memory-efficient storage with move semantics support
 *
 * Usage example:
 * @code
 * any_container container;
 * auto id = any_id(make_ptr_const<some_id>());
 * auto obj = any_object(make_ptr_const<some_data>());
 * container.insert(id, obj);
 *
 * // Retrieve with automatic discovery
 * auto retrieved = container.get<some_data>(id);
 * @endcode
 *
 * @note This class is designed for high-frequency operations in financial calculations
 *       where performance and type safety are critical requirements.
 */
class UTIL_VISIBILITY any_container
{
public:
    /**
     * @brief Default constructor
     *
     * Creates an empty container with no initial capacity reservation.
     */
    any_container() = default;

    /**
     * @brief Destructor
     *
     * Automatically cleans up all stored objects and their associated memory.
     */
    ~any_container() = default;

    /**
     * @brief Construct container with valuation date
     *
     * Creates a container pre-populated with a valuation_datetime object
     * using the provided datetime value. This is commonly used in financial
     * calculations where a valuation date context is required.
     *
     * @param valuation_date The datetime to use for valuation context
     */
    UTIL_API any_container(const datetime& valuation_date);

    /**
     * @brief Construct container from vectors of IDs and objects
     *
     * Creates a container by copying data from parallel vectors of IDs and objects.
     * The vectors must have the same size, and each ID at index i corresponds
     * to the object at index i.
     *
     * @param ids Vector of any_id pointers to use as keys
     * @param objects Vector of any_object pointers to store as values
     * @throws std::invalid_argument if vectors have different sizes
     */
    UTIL_API any_container(
        const std::vector<ptr_const<any_id>>&     ids,
        const std::vector<ptr_const<any_object>>& objects);

#ifndef __QUARISMA_WRAP__

    UTIL_API any_container(const quarisma_map<any_id, any_object>& data_map);

    UTIL_API void update_map(const quarisma_map<any_id, any_object>& data_map);

    UTIL_API any_container(const std::vector<any_id>& ids, const std::vector<any_object>& objects);

    UTIL_API void update(const std::vector<any_id>& ids, const std::vector<any_object>& objects);

    UTIL_API void insert(const any_id& id, const any_object& object);

    UTIL_API void insert(const any_id& id, any_object&& object);
#endif

    QUARISMA_FORCE_INLINE void insert(
        const ptr_const<any_id>& id, const ptr_const<any_object>& object)
    {
        insert(*id, *object);
    };
    QUARISMA_FORCE_INLINE void insert(const any_container& rhs) { update_map(rhs.data_map_); };

    UTIL_API void update(
        const std::vector<ptr_const<any_id>>&     ids,
        const std::vector<ptr_const<any_object>>& objects);

    /**
     * @brief Reserves capacity for the container
     *
     * This function reserves capacity for the internal map to avoid reallocations
     * when inserting elements. This can improve performance when the number of
     * elements is known in advance.
     *
     * @param size The number of elements to reserve capacity for
     */
    QUARISMA_FORCE_INLINE void reserve(size_t size) { data_map_.reserve(size); }

    /**
     * @brief Returns the number of elements in the container
     *
     * @return The number of elements in the container
     */
    QUARISMA_FORCE_INLINE size_t size() const noexcept { return data_map_.size(); }

    QUARISMA_FORCE_INLINE bool contains(const quarisma::any_id& id) const
    {
#if __cplusplus >= 202002L
        return data_map_.contains(id);
#else
        return data_map_.find(id) != data_map_.end();
#endif
    };

    template <typename T>
    QUARISMA_FORCE_INLINE bool contains(const ptr_const<T>& id) const
    {
        return contains(any_id(id));
    }

    template <typename Obj>
    QUARISMA_FORCE_INLINE auto at(const any_id& id) const
    {
        return at(id).get<Obj>();
    };

    template <typename Obj, typename Id>
    QUARISMA_FORCE_INLINE auto at(const ptr_const<Id>& id) const
    {
        return at(any_id(id)).get<Obj>();
    };

    QUARISMA_FORCE_INLINE quarisma::any_object at(const quarisma::any_id& id) const
    {
        QUARISMA_CHECK(data_map_.find(id) != data_map_.end(), "missing id ", id.to_string());
        return data_map_.at(id);
    };

    /**
     * @brief Discovers and builds an object for the given ID
     *
     * This method attempts to find or build an object for the given ID.
     * If the object already exists in the container, it is returned.
     * Otherwise, it tries to build the object using registered generic builders.
     * If dependencies are missing, they are recursively discovered and built.
     *
     * This method uses local variables to track discovery progress instead of class members,
     * making it thread-safe and avoiding mutable state.
     *
     * @param id The ID of the object to discover
     * @return A discovery_result containing either the built object or missing dependencies
     */

    template <typename Obj, typename Id>
    QUARISMA_FORCE_INLINE auto get(const ptr_const<Id>& id)
    {
        return get<Obj>(any_id(id));
    }

    UTIL_API ptr_const<object_data> get(const quarisma::any_id& id);

    /**
     * @brief Recursively discovers and builds objects for all dependencies
     *
     * This method implements an efficient recursive discovery algorithm that:
     * 1. Collects all dependencies first
     * 2. Builds objects in dependency order
     * 3. Handles circular dependencies gracefully
     *
     * This method uses local variables to track discovery progress instead of class members,
     * making it thread-safe and avoiding mutable state.
     *
     * @param id The ID of the object to discover
     * @return A discovery_result containing either the built object or missing dependencies
     */
    quarisma::discovery_result discover_recursive(const ptr_const<any_id>& id)
    {
        return discover_recursive(*id);
    };

    UTIL_API quarisma::discovery_result discover_recursive(const any_id& id);

    template <typename T>
    auto get(const any_id& id)
    {
        discovery_result result = discover_recursive(id);

        if (result.has_object())
        {
            auto obj = result.object();

            QUARISMA_CHECK_DEBUG(result.id() == id, "");

            // Store in market for future use
            if (!contains(id))
            {
                insert(id, obj);
            }

            return obj.get<T>();
        }
        QUARISMA_THROW("Unable to find object associated with id: ", id.get()->to_string());
    };

    // New operator[] to allow syntax like: auto& tmp = market[id]
    QUARISMA_FORCE_INLINE any_object& operator[](const any_id& id) { return data_map_[id]; }

    // Overload for ptr_const<T> to be consistent with the rest of the interface
    template <typename T>
    QUARISMA_FORCE_INLINE any_object& operator[](const ptr_const<T>& id)
    {
        return data_map_[any_id(id)];
    }

    // Const versions of operator[]
    QUARISMA_FORCE_INLINE const any_object& operator[](const any_id& id) const
    {
        QUARISMA_CHECK_DEBUG(data_map_.find(id) != data_map_.end(), "missing id ", id.to_string());
        return data_map_.at(id);
    }

    template <typename T>
    QUARISMA_FORCE_INLINE const any_object& operator[](const ptr_const<T>& id) const
    {
        const auto hash = any_id(id);
        QUARISMA_CHECK_DEBUG(data_map_.find(id) != data_map_.end(), "missing id ", id.to_string());
        return data_map_.at(hash);
    }

    /**
     * @brief Get all keys stored in the container (Python-compatible version)
     *
     * Returns a vector containing pointers to all any_id keys currently stored in the container.
     * This method is designed to be compatible with the Python wrapping system.
     *
     * @return std::vector<ptr_const<any_id>> Vector of pointers to all keys in the container
     * @note This operation has O(n) complexity where n is the number of stored objects
     */
    UTIL_API std::vector<ptr_const<any_id>> keys() const;

    /**
     * @brief Get all objects stored in the container (Python-compatible version)
     *
     * Returns a vector containing pointers to all any_object values currently stored in the container.
     * This method is designed to be compatible with the Python wrapping system.
     *
     * @return std::vector<ptr_const<any_object>> Vector of pointers to all objects in the container
     * @note This operation has O(n) complexity where n is the number of stored objects
     */
    UTIL_API std::vector<ptr_const<any_object>> objects() const;

private:
    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, any_container, data_map_);

    quarisma_map<any_id, any_object> data_map_;
};
}  // namespace quarisma