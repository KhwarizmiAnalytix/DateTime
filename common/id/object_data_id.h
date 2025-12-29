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
#include <typeinfo>

#include "UtilModule.h"
#include "common/macros.h"
#include "common/pointer.h"

#if QUARISMA_HAS_THREE_WAY_COMPARISON
#include <compare>
#endif

namespace quarisma
{
class UTIL_VISIBILITY object_data_id
{
public:
    virtual ~object_data_id() = default;

    QUARISMA_NODISCARD bool operator==(const object_data_id& rhs) const noexcept
    {
        return typeid(*this) == typeid(rhs) && hash_ == rhs.hash_;
    }

#if QUARISMA_HAS_THREE_WAY_COMPARISON
    QUARISMA_NODISCARD constexpr std::partial_ordering operator<=>(
        const object_data_id& rhs) const noexcept
    {
        return hash_ <=> rhs.hash_;
    }
#else
    //-----------------------------------------------------------------------------
    QUARISMA_NODISCARD bool operator!=(const object_data_id& rhs) const noexcept
    {
        return typeid(*this) != typeid(rhs) || hash_ != rhs.hash_;
    };

    //-----------------------------------------------------------------------------
    QUARISMA_NODISCARD bool operator<=(const object_data_id& rhs) const noexcept
    {
        return hash_ <= rhs.hash_;
    };

    //-----------------------------------------------------------------------------
    QUARISMA_NODISCARD bool operator<(const object_data_id& rhs) const noexcept
    {
        return hash_ < rhs.hash_;
    };

    //-----------------------------------------------------------------------------
    QUARISMA_NODISCARD bool operator>=(const object_data_id& rhs) const noexcept
    {
        return hash_ >= rhs.hash_;
    };

    //-----------------------------------------------------------------------------
    QUARISMA_NODISCARD bool operator>(const object_data_id& rhs) const noexcept
    {
        return hash_ > rhs.hash_;
    };

#endif

    QUARISMA_NODISCARD virtual std::string to_string() const = 0;

    QUARISMA_FORCE_INLINE size_t hash() const noexcept { return hash_; };

protected:
    object_data_id() = default;
    size_t hash_;
};
}  // namespace quarisma