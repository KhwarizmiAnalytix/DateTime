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

#include "UtilModule.h"
#include "common/id/object_data_id.h"
#include "common/pointer.h"

namespace quarisma
{
class UTIL_VISIBILITY market_data_id : public object_data_id
{
public:
    ~market_data_id() override = default;

    std::string to_string() const override = 0;

protected:
    market_data_id() = default;
};
}  // namespace quarisma

namespace std
{
template <>
struct equal_to<quarisma::market_data_id>
{
    bool operator()(
        const quarisma::market_data_id& lhs, const quarisma::market_data_id& rhs) const noexcept
    {
        return lhs == rhs;
    }
};

template <>
struct hash<quarisma::market_data_id>
{
    size_t operator()(const quarisma::market_data_id& rhs) const noexcept { return rhs.hash(); }
};

template <>
struct equal_to<quarisma::ptr_const<quarisma::market_data_id>>
{
    bool operator()(
        const quarisma::ptr_const<quarisma::market_data_id>& lhs,
        const quarisma::ptr_const<quarisma::market_data_id>& rhs) const noexcept
    {
        return *lhs == *rhs;
    }
};

template <>
struct hash<quarisma::ptr_const<quarisma::market_data_id>>
{
    size_t operator()(const quarisma::ptr_const<quarisma::market_data_id>& rhs) const noexcept
    {
        return rhs->hash();
    }
};
}  // namespace std
