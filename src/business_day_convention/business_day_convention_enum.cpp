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

#include <cctype>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace datetime
{

namespace
{
// Stringizes the enumerator so each name is written once per row.
#define DATETIME_BDC_ENTRY(name) {#name, business_day_convention_enum::name}

constexpr std::pair<std::string_view, business_day_convention_enum> convention_names[] = {
    DATETIME_BDC_ENTRY(UNADJUSTED),
    DATETIME_BDC_ENTRY(FOLLOWING),
    DATETIME_BDC_ENTRY(PRECEDING),
    DATETIME_BDC_ENTRY(MODIFIED_FOLLOWING),
    DATETIME_BDC_ENTRY(MODIFIED_PRECEDING),
    DATETIME_BDC_ENTRY(LAST_DAY),
    DATETIME_BDC_ENTRY(FIRST_DAY),
    DATETIME_BDC_ENTRY(LAST_BUSINESS_DAY),
    DATETIME_BDC_ENTRY(FIRST_BUSINESS_DAY),
    DATETIME_BDC_ENTRY(KOREAN),
    DATETIME_BDC_ENTRY(ISRAELI),
    DATETIME_BDC_ENTRY(FX_FORWARD),
};

#undef DATETIME_BDC_ENTRY

// Catches a new enumerator added to the header but not to the table.
static_assert(std::size(convention_names) ==
                  static_cast<std::size_t>(business_day_convention_enum::FX_FORWARD) + 1,
              "convention_names must list every business_day_convention_enum value");

// Case-insensitive comparison against an upper-case table name, without copying.
bool equals_upper(std::string_view str, std::string_view upper_name)
{
    if (str.size() != upper_name.size()) {
        return false;
    }
    for (std::size_t i = 0; i < str.size(); ++i) {
        if (std::toupper(static_cast<unsigned char>(str[i])) != upper_name[i]) {
            return false;
        }
    }
    return true;
}
}  // namespace

//-----------------------------------------------------------------------------
business_day_convention_enum from_string(std::string_view str, business_day_convention_enum /*tag*/)
{
    for (const auto& [name, value] : convention_names) {
        if (equals_upper(str, name)) {
            return value;
        }
    }

    throw std::invalid_argument(
        "from_string: unknown business day convention '" + std::string(str) + "'");
}

//-----------------------------------------------------------------------------
std::string_view to_string(business_day_convention_enum value)
{
    for (const auto& [name, v] : convention_names) {
        if (v == value) {
            return name;
        }
    }

    throw std::invalid_argument(
        "to_string: invalid business day convention value " +
        std::to_string(static_cast<int>(value)));
}

}  // namespace datetime
