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

// IWYU pragma: no_forward_declare Public
#include "common/id/any_id.h"

#include <algorithm>
#include <string_view>
#include <typeinfo>
#include <utility>

#include "common/discovery_result.h"
#include "common/serialization_macros.h"
#include "util/string_util.h"

// IWYU pragma: no_forward_declare Public
namespace quarisma
{
class data_id;
}

namespace quarisma
{
//-----------------------------------------------------------------------------
void any_id::initialize()
{
    // Fixed: Missing break statements in original switch
    switch (val_.index())
    {
    case 0:
        hash_ = std::get<0>(val_)->hash();
        break;
    case 1:
        hash_ = std::get<1>(val_)->hash();
        break;
    case 2:
        hash_ = std::get<2>(val_)->hash();
        break;
    default:
        QUARISMA_THROW_ERROR(Error, "Invalid variant index in any_id::initialize()");
    }
    validate();
}

//-----------------------------------------------------------------------------
void any_id::validate() const
{
    QUARISMA_CHECK_DEBUG(hash_ != 0, "hash_ is 0 in any_id::validate()");
    QUARISMA_CHECK_DEBUG(val_.index() < 3, "Invalid variant index in any_id::validate()");
#ifndef NDEBUG
    // Check if the stored pointer is valid
    switch (val_.index())
    {
    case 0:
        QUARISMA_CHECK_DEBUG(std::get<0>(val_) != nullptr, "market_data_id is null");
        break;
    case 1:
        QUARISMA_CHECK_DEBUG(std::get<1>(val_) != nullptr, "life_cycle_id is null");
        break;
    case 2:
        QUARISMA_CHECK_DEBUG(std::get<2>(val_) != nullptr, "config_data_id is null");
        break;
    default:
        break;
    }
#endif
}

//-----------------------------------------------------------------------------
std::string any_id::to_string() const
{
    // Optimized string formatter with better performance
    static const auto format_class_name = [](std::string_view class_name) -> std::string
    {
        // Find last occurrence of "::" for namespace removal
        size_t pos = class_name.find_last_of("::");
        if (pos != std::string_view::npos && pos + 1 < class_name.size())
        {
            class_name = class_name.substr(pos + 1);
        }

        // Remove "Id" suffix more efficiently
        if (class_name.size() > 2 && ends_with(class_name, "Id"))
        {
            class_name = class_name.substr(0, class_name.size() - 2);
        }

        // Convert snake_case to camelCase with pre-allocated result
        std::string result;
        result.reserve(class_name.size());  // Pre-allocate to avoid reallocations

        bool capitalize_next = false;
        for (char c : class_name)
        {
            if (c == '_')
            {
                capitalize_next = true;
            }
            else
            {
                result.push_back(capitalize_next ? std::toupper(c) : std::tolower(c));
                capitalize_next = false;
            }
        }

        return result;
    };

    // Early validation check
    if (hash_ == 0 || val_.index() >= 3)
    {
        return "INVALID-ID-" + std::to_string(hash_);
    }

    // Use std::visit for better performance and type safety
    return std::visit(
        [&](const auto& ptr) -> std::string
        {
            if (!ptr)
            {
                return "NULL-ID-" + std::to_string(hash_);
            }

            const auto&       obj            = *ptr;
            const std::string demangled_name = demangle(typeid(obj).name());
            const std::string class_name     = format_class_name(demangled_name);
            const std::string value          = ptr->to_string();

            // Optimize string concatenation
            if (value.empty())
            {
                return class_name;
            }

            std::string result;
            result.reserve(class_name.size() + 1 + value.size());
            result = class_name;
            result += '_';
            result += value;

            return result;
        },
        val_);
}

//-----------------------------------------------------------------------------
bool any_id::has_generic_builder() const
{
    // Early validation
    QUARISMA_CHECK_DEBUG(
        hash_ != 0 && val_.index() < 3, "Invalid any_id in any_id::has_generic_builder()");

    const auto& ptr = get();
    if (ptr == nullptr)
    {
        return false;
    }
    const auto& obj  = *ptr;
    const auto& name = demangle(typeid(obj).name());
    return GenericBuilder()->Has(name);
}

//-----------------------------------------------------------------------------
// Optimized hash computation using std::visit
size_t any_id::compute_hash() const noexcept
{
    return std::visit([](const auto& ptr) -> size_t { return ptr ? ptr->hash() : 0; }, val_);
}

//-----------------------------------------------------------------------------
// Additional helper method for debugging
#ifdef DEBUG
std::string any_id::debug_info() const
{
    std::string info =
        "any_id[index=" + std::to_string(val_.index()) + ", hash=" + std::to_string(hash_) + "]";

    if (validate())
    {
        info += " -> " + to_string();
    }
    else
    {
        info += " (INVALID)";
    }

    return info;
}
#endif

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(any_id);

}  // namespace quarisma