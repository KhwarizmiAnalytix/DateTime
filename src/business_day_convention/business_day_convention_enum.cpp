/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include "business_day_convention/business_day_convention_enum.h"

#include <magic_enum/magic_enum.hpp>
#include <stdexcept>
#include <string>

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_enum from_string(std::string_view str, business_day_convention_enum /*tag*/)
{
    const auto result = magic_enum::enum_cast<business_day_convention_enum>(
        str, magic_enum::case_insensitive);

    if (!result || *result == business_day_convention_enum::INVALID)
    {
        throw std::invalid_argument(
            "from_string: unknown business day convention '" + std::string(str) + "'");
    }

    return *result;
}

}  // namespace datetime
