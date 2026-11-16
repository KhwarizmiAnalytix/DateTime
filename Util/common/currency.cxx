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

#include "common/currency.h"

#include <utility>

#include "common/key.h"
#include "common/serialization_macros.h"
#include "util/exception.h"
#include "util/flat_hash.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
currency::currency(std::string_view ccy) : ccy_(std::move(ccy))
{
    initialize();
};

//-----------------------------------------------------------------------------
currency::currency(key ccy) : ccy_(std::move(ccy))
{
    initialize();
};

//-----------------------------------------------------------------------------
currency& currency::operator=(const std::string& t)
{
    ccy_ = t;
    initialize();
    return *this;
}

//-----------------------------------------------------------------------------
const key& currency::ccy() const
{
    return ccy_;
};

//-----------------------------------------------------------------------------
std::string currency::to_string() const
{
    return ccy_.to_string();
}

//-----------------------------------------------------------------------------
void currency::initialize()
{
    validate();
};

//-----------------------------------------------------------------------------
void currency::validate() {};

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(currency);
}  // namespace quarisma
