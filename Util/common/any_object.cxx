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

#include "common/any_object.h"

#include <utility>

#include "common/serialization_macros.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
any_object::any_object(ptr_const<market_data>&& rhs) : var_(std::move(rhs))
{
    initialize();
}

//-----------------------------------------------------------------------------
any_object::any_object(ptr_const<life_cycle_data>&& rhs) : var_(std::move(rhs))
{
    initialize();
}

//-----------------------------------------------------------------------------
any_object::any_object(ptr_const<config_data>&& rhs) : var_(std::move(rhs))
{
    initialize();
}

//-----------------------------------------------------------------------------
any_object::any_object(const ptr_const<market_data>& rhs) : var_(rhs)
{
    initialize();
}

//-----------------------------------------------------------------------------
any_object::any_object(const ptr_const<life_cycle_data>& rhs) : var_(rhs)
{
    initialize();
}

//-----------------------------------------------------------------------------
any_object::any_object(const ptr_const<config_data>& rhs) : var_(rhs)
{
    initialize();
}

//-----------------------------------------------------------------------------
size_t any_object::index() const
{
    return var_.index();
}

//-----------------------------------------------------------------------------
ptr_const<object_data> any_object::get() const
{
    if (const auto* pval = std::get_if<ptr_const<market_data>>(&var_))
    {
        return *pval;
    }

    if (const auto* pval = std::get_if<ptr_const<life_cycle_data>>(&var_))
    {
        return *pval;
    }
    return *std::get_if<ptr_const<config_data>>(&var_);
}

//-----------------------------------------------------------------------------
void any_object::initialize()
{
    validate();
};

//-----------------------------------------------------------------------------
void any_object::validate() const
{
    QUARISMA_CHECK(var_.index() < 3, "Invalid variant index in any_object::validate()");
};

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(any_object);
}  // namespace quarisma
