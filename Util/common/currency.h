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

#include <string>
#include <string_view>

#include "UtilModule.h"
#include "common/key.h"
#include "common/serialization_macros.h"

namespace quarisma
{
class UTIL_VISIBILITY currency
{
public:
    UTIL_API explicit currency(std::string_view ccy);

    UTIL_API explicit currency(key ccy);

    currency() = default;

    ~currency() = default;

    UTIL_API currency& operator=(const std::string& t);

    UTIL_API std::string to_string() const;

    UTIL_API const key& ccy() const;

private:
    void validate();

    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, currency, ccy_);

    key ccy_;
};
}  // namespace quarisma

namespace std
{
template <>
struct equal_to<quarisma::currency>
{
    bool operator()(const quarisma::currency& lhs, const quarisma::currency& rhs) const
    {
        return lhs.ccy() == rhs.ccy();
    }
};

template <>
struct hash<quarisma::currency>
{
    size_t operator()(const quarisma::currency& ccy) { return ccy.ccy().hash(); }
};
}  // namespace std
