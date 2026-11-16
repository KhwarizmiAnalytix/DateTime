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
#include <type_traits>
#include <variant>

#include "UtilModule.h"
#include "common/config_data.h"      // IWYU pragma: keep
#include "common/life_cycle_data.h"  // IWYU pragma: keep
#include "common/market_data.h"      // IWYU pragma: keep
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "util/exception.h"
#include "util/string_util.h"

#ifndef __QUARISMA_WRAP__
namespace quarisma
{
namespace details
{
template <typename T, typename = void>
struct object_base_type;

template <typename T>
struct object_base_type<T, std::enable_if_t<std::is_base_of<market_data, T>::value>>
{
    using value = ptr_const<quarisma::market_data>;
};

template <typename T>
struct object_base_type<T, std::enable_if_t<std::is_base_of<life_cycle_data, T>::value>>
{
    using value = ptr_const<quarisma::life_cycle_data>;
};

template <typename T>
struct object_base_type<T, std::enable_if_t<std::is_base_of<config_data, T>::value>>
{
    using value = ptr_const<quarisma::config_data>;
};
}  // namespace details
}  // namespace quarisma
#endif

namespace quarisma
{
/**
 * @class any_object
 * @brief A type-safe container for heterogeneous data objects
 *
 * The any_object class provides unified storage for different types of data objects
 * (market_data, life_cycle_data, config_data) while maintaining type safety and
 * optimal performance. It uses std::variant internally for efficient storage and
 * provides compile-time type checking with runtime safety guarantees.
 *
 * Key features:
 * - Type-safe storage of heterogeneous object types using std::variant
 * - Compile-time type validation with SFINAE
 * - Runtime type checking with dynamic_cast for safety
 * - Platform-specific optimizations (Apple Silicon M4 support)
 * - Comprehensive error handling and debugging support
 * - Full serialization support
 * - Move semantics for efficient object transfers
 *
 * Performance characteristics:
 * - O(1) type index access
 * - Minimal overhead for type casting operations
 * - Optimized memory layout for cache efficiency
 * - Zero-cost abstractions where possible
 *
 * Usage example:
 * @code
 * auto market_obj = any_object(make_ptr_const<some_market_data>());
 * auto config_obj = any_object(make_ptr_const<some_config_data>());
 *
 * // Type-safe retrieval with automatic validation
 * auto retrieved = market_obj.get<some_market_data>();
 * @endcode
 *
 * @note This class includes platform-specific optimizations for Apple Silicon
 *       to work around RTTI issues while maintaining type safety.
 */
class UTIL_VISIBILITY any_object
{
public:
    /**
     * @brief Variant type holding different object pointer types
     *
     * The variant can store pointers to market_data, life_cycle_data, or config_data.
     * The order matches the corresponding ID types for consistent indexing.
     */
    using variant_t =
        std::variant<ptr_const<market_data>, ptr_const<life_cycle_data>, ptr_const<config_data>>;

    any_object() = default;

    ~any_object() = default;

    UTIL_API explicit any_object(ptr_const<market_data>&& rhs);

    UTIL_API explicit any_object(ptr_const<life_cycle_data>&& rhs);

    UTIL_API explicit any_object(ptr_const<config_data>&& rhs);

#ifndef __QUARISMA_WRAP__
    UTIL_API explicit any_object(const ptr_const<market_data>& rhs);

    UTIL_API explicit any_object(const ptr_const<life_cycle_data>& rhs);

    UTIL_API explicit any_object(const ptr_const<config_data>& rhs);
#endif

    UTIL_API size_t index() const;

    template <typename T>
    QUARISMA_FORCE_INLINE auto get() const
    {
        using type = typename details::object_base_type<T>::value;

        // Compile-time safety check: ensure T is derived from the base type
        static_assert(
            std::is_base_of_v<typename type::element_type, T> ||
                std::is_same_v<typename type::element_type, T>,
            "Requested type T must be derived from or same as the stored base type");

        const auto obj = std::get<type>(var_);

        // Runtime safety check: verify object exists before casting
        QUARISMA_CHECK_DEBUG(
            obj != nullptr,
            "any_object::get<",
            demangle_type<T>(),
            ">() failed: stored object is null");

#if defined(__APPLE__) && defined(__aarch64__)
        // M4-specific: Try static_cast first if we can verify type compatibility
        // This works around RTTI issues on Apple Silicon
        // issue detected with fx_forward_market
        if (demangle(typeid(*obj).name()) == demangle_type<T>())
        {
            const auto& ptr = std::static_pointer_cast<const T>(obj);
            return ptr;
        }
#endif
        // Use dynamic_cast for safe runtime type checking instead of static_cast
        return std::dynamic_pointer_cast<const T>(obj);
    }

    UTIL_API ptr_const<object_data> get() const;

private:
    UTIL_API void validate() const;
    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, any_object, var_);

    variant_t var_;
};
}  // namespace quarisma
