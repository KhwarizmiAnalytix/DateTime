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
#include <functional>
#include <string>
#include <type_traits>
#include <variant>

#include "UtilModule.h"
#include "common/id/config_data_id.h"
#include "common/id/life_cycle_id.h"
#include "common/id/market_data_id.h"
#include "common/macros.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "common/wrapping_hints.h"

#if QUARISMA_HAS_THREE_WAY_COMPARISON
#include <compare>
#endif

#ifndef __QUARISMA_WRAP__
namespace quarisma
{
namespace details
{
template <typename T, typename = void>
struct id_base_type;

template <typename T>
struct id_base_type<T, std::enable_if_t<std::is_base_of_v<market_data_id, T>>>
{
    using value                   = ptr_const<market_data_id>;
    static constexpr size_t index = 0;
};

template <typename T>
struct id_base_type<T, std::enable_if_t<std::is_base_of_v<life_cycle_id, T>>>
{
    using value                   = ptr_const<life_cycle_id>;
    static constexpr size_t index = 1;
};

template <typename T>
struct id_base_type<T, std::enable_if_t<std::is_base_of_v<config_data_id, T>>>
{
    using value                   = ptr_const<config_data_id>;
    static constexpr size_t index = 2;
};

// C++17 trait to validate ID types at compile time
template <typename Id>
constexpr bool is_valid_id_type_v =
    std::is_base_of_v<market_data_id, Id> || std::is_base_of_v<life_cycle_id, Id> ||
    std::is_base_of_v<config_data_id, Id>;

// Helper for compile-time index detection
template <typename Id>
constexpr size_t get_id_index_v = std::is_base_of_v<market_data_id, Id>  ? 0
                                  : std::is_base_of_v<life_cycle_id, Id> ? 1
                                                                         : 2;

}  // namespace details
}  // namespace quarisma
#endif

namespace quarisma
{
/**
 * @class any_id
 * @brief A type-safe, high-performance identifier for heterogeneous objects
 *
 * The any_id class provides a unified identification mechanism for different types of objects
 * in the Quarisma system. It can hold identifiers for market_data, life_cycle_data, or config_data
 * objects while maintaining type safety and optimal performance through compile-time optimizations.
 *
 * Key features:
 * - Type-safe storage of heterogeneous ID types using std::variant
 * - Optimized hash-based equality and comparison operations
 * - Compile-time dispatch for maximum performance
 * - SFINAE-based constructor overload resolution
 * - Full support for C++17/C++20 features including three-way comparison
 * - Comprehensive serialization support
 * - Zero-overhead abstractions with inline optimizations
 *
 * Performance characteristics:
 * - O(1) hash computation and caching
 * - O(1) equality comparison (hash-first strategy)
 * - Minimal memory footprint with optimized layout
 * - Move semantics support for efficient transfers
 *
 * Usage example:
 * @code
 * auto market_id = any_id(make_ptr_const<some_market_data_id>());
 * auto config_id = any_id(make_ptr_const<some_config_data_id>());
 *
 * // Type-safe retrieval
 * auto retrieved_id = market_id.get<some_market_data_id>();
 * @endcode
 *
 * @note This class is designed for high-frequency operations in financial calculations
 *       where performance and type safety are critical requirements.
 */
class UTIL_VISIBILITY any_id
{
public:
    /**
     * @brief Variant type holding different ID pointer types
     *
     * The variant can store pointers to market_data_id, life_cycle_id, or config_data_id.
     * The index in the variant corresponds to the type hierarchy for efficient dispatch.
     */
    using variant_t = std::
        variant<ptr_const<market_data_id>, ptr_const<life_cycle_id>, ptr_const<config_data_id>>;

private:
    // Helper to compute hash and validate in one step
    template <size_t Index>
    QUARISMA_FORCE_INLINE size_t compute_hash_and_validate() noexcept
    {
        const auto hash = std::get<Index>(val_)->hash();
        QUARISMA_CHECK(hash != 0, "hash_ is 0");
        return hash;
    }

    // SFINAE helper for constructor overload resolution
    template <typename Id>
    using enable_if_valid_id_t = std::enable_if_t<details::is_valid_id_type_v<Id>, int>;

public:
    // Optimized constructors with SFINAE
    template <typename Id, enable_if_valid_id_t<Id> = 0>
    explicit any_id(ptr_const<Id>&& rhs) : val_(std::move(rhs))
    {
        constexpr auto idx = details::get_id_index_v<Id>;
        hash_              = compute_hash_and_validate<idx>();
    }

    template <typename Id, enable_if_valid_id_t<Id> = 0>
    explicit any_id(const ptr_const<Id>& rhs) : val_(rhs)
    {
        constexpr auto idx = details::get_id_index_v<Id>;
        hash_              = compute_hash_and_validate<idx>();
    }

#ifdef __QUARISMA_WRAP__
    explicit any_id(ptr_const<market_data_id>&& rhs);
    explicit any_id(ptr_const<life_cycle_id>&& rhs);
    explicit any_id(ptr_const<config_data_id>&& rhs);
#endif
    any_id()  = default;
    ~any_id() = default;

    // Rule of 5 - optimized copy/move operations
    any_id(const any_id&)                = default;
    any_id(any_id&&) noexcept            = default;
    any_id& operator=(const any_id&)     = default;
    any_id& operator=(any_id&&) noexcept = default;

    // Unified assignment operators with SFINAE
    template <typename Id, enable_if_valid_id_t<Id> = 0>
    any_id& operator=(ptr_const<Id>&& rhs)
    {
        val_               = std::move(rhs);
        constexpr auto idx = details::get_id_index_v<Id>;
        hash_              = compute_hash_and_validate<idx>();
        return *this;
    }

    template <typename Id, enable_if_valid_id_t<Id> = 0>
    any_id& operator=(const ptr_const<Id>& rhs)
    {
        val_               = rhs;
        constexpr auto idx = details::get_id_index_v<Id>;
        hash_              = compute_hash_and_validate<idx>();
        return *this;
    }

    // Accessors with C++17 QUARISMA_NODISCARD
    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE size_t index() const noexcept { return val_.index(); }

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE static const variant_t& as(const any_id& u) noexcept
    {
        return u.val_;
    }

    QUARISMA_NODISCARD QUARISMA_WRAPEXCLUDE QUARISMA_FORCE_INLINE const variant_t& value() const noexcept
    {
        return val_;
    }

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE size_t hash() const noexcept { return hash_; }

    // Optimized equality - hash comparison first (most likely to differ)
    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE bool operator==(const any_id& rhs) const noexcept
    {
        // Hash comparison first - most discriminating and fastest
        return hash_ == rhs.hash_ && val_.index() == rhs.val_.index();
    }

#if QUARISMA_HAS_THREE_WAY_COMPARISON
    QUARISMA_NODISCARD constexpr std::partial_ordering operator<=>(const any_id& rhs) const noexcept
    {
        return hash_ <=> rhs.hash_;
    }
#else
    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE bool operator!=(const any_id& rhs) const noexcept
    {
        return !(*this == rhs);
    }

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE bool operator<(const any_id& rhs) const noexcept
    {
        return hash_ < rhs.hash_;
    }

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE bool operator<=(const any_id& rhs) const noexcept
    {
        return hash_ <= rhs.hash_;
    }

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE bool operator>(const any_id& rhs) const noexcept
    {
        return hash_ > rhs.hash_;
    }

    QUARISMA_NODISCARD QUARISMA_FORCE_INLINE bool operator>=(const any_id& rhs) const noexcept
    {
        return hash_ >= rhs.hash_;
    }
#endif

    // Public API methods
    QUARISMA_NODISCARD UTIL_API std::string to_string() const;
    QUARISMA_NODISCARD UTIL_API bool        has_generic_builder() const;

    // Optimized get() with compile-time dispatch
    // template <typename T = object_data_id>
    // QUARISMA_NODISCARD auto get() const
    // {
    //     if constexpr (std::is_same_v<T, object_data_id>)
    //     {
    //         // Use std::visit for better optimization in C++17
    //         return std::visit([](const auto& ptr) -> ptr_const<object_data_id> {
    //             return std::static_pointer_cast<const object_data_id>(ptr);
    //         }, val_);
    //     }
    //     else
    //     {
    //         constexpr auto expected_idx = details::get_id_index_v<T>;

    //         // Early exit if index doesn't match
    //         if (val_.index() != expected_idx)
    //         {
    //             return ptr_const<T>{};
    //         }

    //         // Direct access using compile-time index
    //         return std::static_pointer_cast<const T>(std::get<expected_idx>(val_));
    //     }
    // }

    template <typename T = object_data_id>
    auto get() const
    {
        if constexpr (std::is_same_v<T, object_data_id>)
        {
            switch (val_.index())
            {
            case 0:
                return std::static_pointer_cast<const object_data_id>(std::get<0>(val_));
            case 1:
                return std::static_pointer_cast<const object_data_id>(std::get<1>(val_));
            case 2:
                return std::static_pointer_cast<const object_data_id>(std::get<2>(val_));
            default:
                return ptr_const<object_data_id>();
            }
        }
        else
        {
            using type = typename details::id_base_type<T>::value;
            return std::dynamic_pointer_cast<const T>(std::get<type>(val_));
        }
    }

private:
    // Optimized hash computation using std::visit
    size_t        compute_hash() const noexcept;
    void          validate() const;
    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, any_id, val_, hash_);

    variant_t val_;
    size_t    hash_ = 0;

    friend void swap(any_id& lhs, any_id& rhs) noexcept;
};

// Optimized swap function (C++17 style)
inline void swap(any_id& lhs, any_id& rhs) noexcept
{
    using std::swap;
    swap(lhs.val_, rhs.val_);
    swap(lhs.hash_, rhs.hash_);
}

}  // namespace quarisma

// Optimized standard library specializations
namespace std
{
template <>
struct equal_to<quarisma::any_id>
{
    QUARISMA_NODISCARD bool operator()(
        const quarisma::any_id& lhs, const quarisma::any_id& rhs) const noexcept
    {
        return lhs == rhs;
    }
};

template <>
struct hash<quarisma::any_id>
{
    QUARISMA_NODISCARD size_t operator()(const quarisma::any_id& rhs) const noexcept
    {
        return rhs.hash();
    }
};

template <>
struct less<quarisma::any_id>
{
    QUARISMA_NODISCARD bool operator()(
        const quarisma::any_id& lhs, const quarisma::any_id& rhs) const noexcept
    {
        return lhs < rhs;
    }
};

}  // namespace std