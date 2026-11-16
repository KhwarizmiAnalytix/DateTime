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

#include "UtilModule.h"
#include "common/any_object.h"
#include "common/id/any_id.h"
#include "util/flat_hash.h"
#include "util/registry.h"

namespace quarisma
{
class any_container;

class discovery_result
{
public:
    // Default constructor creates an empty result
    discovery_result() : type_(TypeEnum::Empty) {}

    // Constructor for missing dependencies case with a single dependency
    explicit discovery_result(const any_id& missing_dep) : type_(TypeEnum::MissingDependencies)
    {
        missing_dependencies_.insert(missing_dep);
    }

    // Constructor for missing dependencies case with multiple dependencies
    explicit discovery_result(const quarisma_set<any_id>& missing_deps)
        : type_(TypeEnum::MissingDependencies), missing_dependencies_(missing_deps)
    {
    }

    // Constructor for successfully built object
    discovery_result(const any_id& id, const any_object& obj)
        : type_(TypeEnum::Object), id_(id), object_(obj)
    {
    }

    // Check if result indicates missing dependencies
    bool has_missing_dependencies() const { return type_ == TypeEnum::MissingDependencies; }

    // Check if result contains a built object
    bool has_object() const { return type_ == TypeEnum::Object; }

    // Get all missing dependencies (throws if not in MissingDependencies state)
    const quarisma_set<any_id>& get_missing_dependencies() const
    {
        QUARISMA_CHECK_DEBUG(
            has_missing_dependencies(),
            "Cannot get missing dependencies from non-missing-dependencies result");
        return missing_dependencies_;
    }

    // For backward compatibility - returns the first dependency
    const quarisma::any_id& get_missing_dependency() const
    {
        QUARISMA_CHECK_DEBUG(
            has_missing_dependencies() && !missing_dependencies_.empty(),
            "Cannot get missing dependency from empty dependencies result");
        return *missing_dependencies_.begin();
    }

    // Add a dependency to the missing dependencies set
    void add_missing_dependency(const any_id& dep)
    {
        if (type_ != TypeEnum::MissingDependencies)
        {
            type_ = TypeEnum::MissingDependencies;
            missing_dependencies_.clear();  // Ensure clean state when changing type
        }
        missing_dependencies_.insert(dep);
    }

    // Add multiple dependencies at once (more efficient than adding one by one)
    void add_missing_dependencies(const quarisma_set<any_id>& deps)
    {
        if (deps.empty())
        {
            return;
        }

        if (type_ != TypeEnum::MissingDependencies)
        {
            type_                 = TypeEnum::MissingDependencies;
            missing_dependencies_ = deps;  // Direct assignment is more efficient
        }
        else
        {
            // Reserve space to avoid rehashing
            missing_dependencies_.reserve(missing_dependencies_.size() + deps.size());

            // Insert all dependencies
            for (const auto& dep : deps)
            {
                missing_dependencies_.insert(dep);
            }
        }
    }

    // Get the built object (throws if not in Object state)
    const quarisma::any_object& object() const
    {
        QUARISMA_CHECK_DEBUG(has_object(), "Cannot get object from non-object result");
        return object_;
    }

    const quarisma::any_id& id() const
    {
        QUARISMA_CHECK_DEBUG(has_object(), "Cannot get object from non-object result");
        return id_;
    }

    // Check if the result is empty
    bool is_empty() const { return type_ == TypeEnum::Empty; }

    ~discovery_result() = default;

private:
    enum class TypeEnum : int
    {
        Empty,                // No result
        MissingDependencies,  // Missing required dependencies
        Object                // Successfully built object
    };

    TypeEnum           type_;
    quarisma_set<any_id> missing_dependencies_;
    any_object         object_;
    any_id             id_;
};

#ifndef __QUARISMA_WRAP__
using generic_builder_function_t = std::function<discovery_result(const any_id&, any_container&)>;
UTIL_API QUARISMA_DECLARE_FUNCTION_REGISTRY(GenericBuilder, generic_builder_function_t);

#define QUARISMA_GENERIC_BUILDER(type) type##_generic_builder

#define QUARISMA_REGISTER_GENERIC_BUILDER(type)                                            \
    extern discovery_result QUARISMA_GENERIC_BUILDER(type)(const any_id&, any_container&); \
    QUARISMA_REGISTER_FUNCTION(GenericBuilder, type, &type##_generic_builder)
#endif

}  // namespace quarisma
