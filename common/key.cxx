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

#include "common/key.h"

#include <functional>
#include <utility>

namespace quarisma
{
//-----------------------------------------------------------------------------
key::key() = default;

//-----------------------------------------------------------------------------
key::key(std::string_view name) : name_(name)
{
    initialize();
}

//-----------------------------------------------------------------------------
key::~key() = default;

//-----------------------------------------------------------------------------
key& key::operator=(const std::string& t)
{
    name_ = t;
    initialize();
    return *this;
}

//-----------------------------------------------------------------------------
bool key::operator==(const key& rhs) const
{
    return rhs.hash_value_ == hash_value_;
}

//-----------------------------------------------------------------------------
bool key::operator!=(const key& rhs) const
{
    return rhs.hash_value_ != hash_value_;
}

//-----------------------------------------------------------------------------
const std::string& key::to_string() const
{
    return name_;
}

//-----------------------------------------------------------------------------
size_t key::hash() const noexcept
{
    return hash_value_;
}

//-----------------------------------------------------------------------------
size_t key::hash(const quarisma::key& a, size_t b)
{
    return hash_values(a.hash(), b);
}

//-----------------------------------------------------------------------------
void key::initialize()
{
    hash_value_ = std::hash<std::string>()(name_);
}
};  // namespace quarisma
