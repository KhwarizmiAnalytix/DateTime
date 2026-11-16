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

#include "common/any_container.h"

#include <cstddef>
#include <iomanip>
#include <sstream>
#include <typeinfo>

#include "common/any_object.h"
#include "common/id/any_id.h"
#include "common/id/object_data_id.h"
#include "common/id/valuation_datetime_id.h"
#include "common/serialization_macros.h"
#include "common/valuation_datetime.h"
#include "util/exception.h"
#include "util/logger.h"
#include "util/string_util.h"

namespace quarisma
{

//-----------------------------------------------------------------------------
any_container::any_container(const datetime& valuation_date)
{
    insert(
        any_id(util::make_ptr_const<valuation_datetime_id>()),
        any_object(util::make_ptr_const<valuation_datetime>(valuation_date)));
}

//-----------------------------------------------------------------------------
any_container::any_container(
    const std::vector<ptr_const<any_id>>& ids, const std::vector<ptr_const<any_object>>& objects)
{
    const auto count = ids.size();

    QUARISMA_CHECK(count == objects.size(), " ids list size is different from object list size ");

    data_map_.clear();
    data_map_.reserve(count);

    update(ids, objects);
}

//-----------------------------------------------------------------------------
any_container::any_container(const std::vector<any_id>& ids, const std::vector<any_object>& objects)
{
    const auto count = ids.size();

    QUARISMA_CHECK(count == objects.size(), " ids list size is different from object list size ");

    data_map_.clear();
    data_map_.reserve(count);

    update(ids, objects);
}

//-----------------------------------------------------------------------------
any_container::any_container(const quarisma_map<any_id, any_object>& data_map)
{
    data_map_.clear();
    data_map_.reserve(data_map.size());

    update_map(data_map);
}

//-----------------------------------------------------------------------------
void any_container::update_map(const quarisma_map<any_id, any_object>& data_map)
{
    for (const auto& itr : data_map)
    {
        data_map_.emplace(itr.first, itr.second);
    }
}

//-----------------------------------------------------------------------------
void any_container::update(const std::vector<any_id>& ids, const std::vector<any_object>& objects)
{
    const auto count = ids.size();

    for (size_t i = 0; i < count; ++i)
    {
        insert(ids[i], objects[i]);
    }
}

//-----------------------------------------------------------------------------
void any_container::update(
    const std::vector<ptr_const<any_id>>& ids, const std::vector<ptr_const<any_object>>& objects)
{
    const auto count = ids.size();

    for (size_t i = 0; i < count; ++i)
    {
        insert(*ids[i], *objects[i]);
    }
}

//-----------------------------------------------------------------------------
void any_container::insert(const any_id& id, const any_object& object)
{
    if (!contains(id))
    {
        data_map_.emplace(id, object);
    }
}

//-----------------------------------------------------------------------------
void any_container::insert(const any_id& id, any_object&& object)
{
    if (!contains(id))
    {
        data_map_[id] = std::move(object);
    }
}

//-----------------------------------------------------------------------------
discovery_result any_container::discover_recursive(const any_id& id)
{
    QUARISMA_LOG_INFO_DEBUG(
        "any_container::discover_recursive: discovering object with id: "
        << id.to_string() << " and type: " << demangle(typeid(*id.get()).name()));

    QUARISMA_CHECK(id.get() != nullptr, "any_container::discover_recursive: id.get() is null");

    if (const auto& itr = data_map_.find(id); itr != data_map_.end())
    {
        return {id, itr->second};
    }

    const auto& obj  = *id.get();
    const auto& name = demangle(typeid(obj).name());

    if (!GenericBuilder()->Has(name))
    {
        return discovery_result(id);
    }
    else
    {
        auto result = GenericBuilder()->run(name, id, *this);
        if (result.has_object())
        {
            insert(result.id(), result.object());
            return result;
        }
        else if (result.has_missing_dependencies())
        {
            for (const auto& dependency : result.get_missing_dependencies())
            {
#if __cplusplus >= 202002L
                if (!data_map_.contains(dependency))
#else
                if (data_map_.find(dependency) == data_map_.end())
#endif
                {
                    auto ret = discover_recursive(dependency);

                    if (ret.has_object())
                    {
                        insert(ret.id(), ret.object());
                    }
                    else
                    {
                        return ret;
                    }
                }
            }

            //all dependency was added to the map
            const auto ret = GenericBuilder()->run(name, id, *this);
            if (ret.has_object())
            {
                insert(ret.id(), ret.object());
                return ret;
            }
            else
            {
                return discover_recursive(id);
            }
        }
    }

    QUARISMA_THROW("Unable to discover object with id: ", id.get()->to_string(), " and type: ", name);
}

//-----------------------------------------------------------------------------
ptr_const<object_data> any_container::get(const any_id& id)
{
    discovery_result result = discover_recursive(id);

    if (result.has_object())
    {
        auto obj = result.object();

        if (!contains(id))
        {
            insert(id, obj);
        }

        return obj.get();
    }

    QUARISMA_THROW(
        "Unable to find ",
        demangle(typeid(id.get()).name()),
        " associated with id: ",
        id.get()->to_string());
}

//-----------------------------------------------------------------------------
std::vector<ptr_const<any_id>> any_container::keys() const
{
    std::vector<ptr_const<any_id>> result;
    result.reserve(data_map_.size());

    for (const auto& pair : data_map_)
    {
        result.push_back(util::make_ptr_const<any_id>(pair.first));
    }

    return result;
}

//-----------------------------------------------------------------------------
std::vector<ptr_const<any_object>> any_container::objects() const
{
    std::vector<ptr_const<any_object>> result;
    result.reserve(data_map_.size());

    for (const auto& pair : data_map_)
    {
        result.push_back(util::make_ptr_const<any_object>(pair.second));
    }

    return result;
}

//-----------------------------------------------------------------------------
void any_container::initialize() {}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(any_container);
}  // namespace quarisma
