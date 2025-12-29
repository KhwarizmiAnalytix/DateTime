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

#include "UtilModule.h"
#include "util/hash_util.h"

namespace quarisma
{
class key
{
public:
    UTIL_API explicit key(std::string_view name);

    UTIL_API key();

    UTIL_API ~key();

    UTIL_API key& operator=(const std::string& t);

    UTIL_API bool operator==(const quarisma::key& rhs) const;

    UTIL_API bool operator!=(const quarisma::key& rhs) const;

    UTIL_API size_t hash() const noexcept;

    UTIL_API static size_t hash(const quarisma::key& a, size_t b);

    UTIL_API const std::string& to_string() const;

private:
    void initialize();

    std::string name_;
    size_t      hash_value_ = 0;
};
}  // namespace quarisma
