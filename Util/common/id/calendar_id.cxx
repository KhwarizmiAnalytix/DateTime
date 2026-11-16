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

#include "common/id/calendar_id.h"

#include <utility>

#include "common/archiver_wrapper.h"
#include "common/currency.h"
#include "common/key.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "serialization.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
calendar_id::calendar_id(key id) : id_(std::move(id))
{
    initialize();
}

//-----------------------------------------------------------------------------
const key& calendar_id::id() const
{
    return id_;
}

//-----------------------------------------------------------------------------
std::string calendar_id::to_string() const
{
    return id_.to_string();
}

//-----------------------------------------------------------------------------
void calendar_id::initialize()
{
    validate();
    hash_ = key::hash(key("calendar_id"), id_.hash());
};

//-----------------------------------------------------------------------------
void calendar_id::validate() {};

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(calendar_id);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(calendar_id);
}  // namespace quarisma
