// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_COMMON_HASH_H
#define DATETIME_COMMON_HASH_H

#include <cstddef>
#include <functional>
#include <utility>

namespace datetime
{
/// Mixes the hash of @p value into @p seed (boost::hash_combine recipe).
template <class T> constexpr void hash_combine(std::size_t& seed, const T& value) noexcept
{
    seed ^= std::hash<T>{}(value) + 0x9e3779b9u + (seed << 6U) + (seed >> 2U);
}

/// Hash of a pair, combining both members.
template <class T1, class T2> std::size_t hash_pair(const std::pair<T1, T2>& p) noexcept
{
    std::size_t seed = std::hash<T1>{}(p.first);
    hash_combine(seed, p.second);
    return seed;
}

/// Hasher usable as the Hash parameter of unordered containers keyed by pairs.
struct pair_hash
{
    template <class T1, class T2> std::size_t operator()(const std::pair<T1, T2>& p) const noexcept
    {
        return hash_pair(p);
    }
};
}  // namespace datetime
#endif  // DATETIME_COMMON_HASH_H
