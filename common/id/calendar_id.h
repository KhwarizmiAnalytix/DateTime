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
#include <string_view>

#include "UtilModule.h"
#include "common/id/config_data_id.h"
#include "common/key.h"
#include "common/macros.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"

namespace quarisma
{
class UTIL_VISIBILITY calendar_id : public config_data_id
{
    QUARISMA_DELETE_COPY(calendar_id);

public:
    UTIL_API explicit calendar_id(key id);

    ~calendar_id() override = default;

    UTIL_API const key& id() const;

    UTIL_API std::string to_string() const override;

private:
    void validate();

    UTIL_API void initialize();

    calendar_id() = default;

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, calendar_id, id_);

    key id_;
};
}  // namespace quarisma
