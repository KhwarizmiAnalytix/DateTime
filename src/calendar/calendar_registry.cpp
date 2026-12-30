// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_registry.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "calendar/calendar_sequence.h"
#include "calendar/calendar_union.h"
#include "calendar_expression.h"
#include "process_shared.h"

namespace datetime
{
namespace
{
// One registry per process. A static DateTime is linked into each module that uses it (each
// Python extension, Excel add-in or Java native library), each with its own static variables.
// The first copy to start publishes this table of its functions in a slot shared by all the
// copies of the process, and the others call those: a calendar registered through one module
// is found through every other. The functions do not throw, so that no exception crosses from
// one module to another, and take a name as characters: only ptr_const<calendar> crosses,
// as it already does between the modules of the bindings.
constexpr std::uint32_t TABLE_VERSION = 3;  // change it when the table changes

struct registry_table
{
    std::uint32_t version_;
    bool (*find_)(const char* name, std::size_t size, ptr_const<calendar>* out) noexcept;
    bool (*put_)(const char* name, std::size_t size, ptr_const<calendar>* value) noexcept;
    void (*erase_)(const char* name, std::size_t size) noexcept;
    bool (*contains_)(const char* name, std::size_t size) noexcept;
    // Length of the first name (in name order) under which @p value is registered, 0 if none;
    // the name is copied to @p out up to @p capacity characters.
    std::size_t (*name_of_)(const calendar* value, char* out, std::size_t capacity) noexcept;
    // @p count names looked up, or registered, under one lock. find_many_ gives the place of
    // the first name that is not registered, @p count if all are.
    std::size_t (*find_many_)(const char* const* names,
        const std::size_t*                       sizes,
        std::size_t                              count,
        ptr_const<calendar>*                     out) noexcept;
    bool (*put_many_)(const char* const* names,
        const std::size_t*               sizes,
        std::size_t                      count,
        const ptr_const<calendar>*       values) noexcept;
};

std::map<std::string, ptr_const<calendar>, std::less<>>& named_calendars()
{
    static std::map<std::string, ptr_const<calendar>, std::less<>> values;
    return values;
}

std::mutex& calendar_mutex()
{
    static std::mutex value;
    return value;
}

bool local_find(const char* name, std::size_t size, ptr_const<calendar>* out) noexcept
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    const auto                  found = named_calendars().find(std::string_view(name, size));
    if (found == named_calendars().end())
    {
        return false;
    }
    *out = found->second;
    return true;
}

bool local_put(const char* name, std::size_t size, ptr_const<calendar>* value) noexcept
{
    try
    {
        // Declared before the lock, so a replaced calendar is destroyed after it is released:
        // its destructor may call back into the registry (a calendar written in a script).
        ptr_const<calendar>         replaced;
        std::lock_guard<std::mutex> lock(calendar_mutex());
        auto& slot = named_calendars().try_emplace(std::string(name, size)).first->second;
        replaced   = std::move(slot);
        slot       = std::move(*value);
        return true;
    }
    catch (...)  // std::bad_alloc
    {
        return false;
    }
}

std::size_t local_find_many(const char* const* names,
    const std::size_t*                         sizes,
    std::size_t                                count,
    ptr_const<calendar>*                       out) noexcept
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto found = named_calendars().find(std::string_view(names[i], sizes[i]));
        if (found == named_calendars().end())
        {
            return i;
        }
        out[i] = found->second;
    }
    return count;
}

bool local_put_many(const char* const* names,
    const std::size_t*                 sizes,
    std::size_t                        count,
    const ptr_const<calendar>*         values) noexcept
{
    try
    {
        // Change a copy and swap it in: all or nothing, also when memory runs out. Declared
        // before the lock, so replaced calendars are destroyed after it is released.
        std::map<std::string, ptr_const<calendar>, std::less<>> next;
        std::lock_guard<std::mutex>                             lock(calendar_mutex());
        next = named_calendars();
        for (std::size_t i = 0; i < count; ++i)
        {
            next.insert_or_assign(std::string(names[i], sizes[i]), values[i]);
        }
        named_calendars().swap(next);
        return true;
    }
    catch (...)  // std::bad_alloc
    {
        return false;
    }
}

void local_erase(const char* name, std::size_t size) noexcept
{
    // Declared before the lock, so the calendar is destroyed after it is released:
    // the destructor may run code outside this library (a calendar written in a script).
    std::map<std::string, ptr_const<calendar>, std::less<>>::node_type removed;
    std::lock_guard<std::mutex>                                        lock(calendar_mutex());
    const auto found = named_calendars().find(std::string_view(name, size));
    if (found != named_calendars().end())
    {
        removed = named_calendars().extract(found);
    }
}

bool local_contains(const char* name, std::size_t size) noexcept
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    return named_calendars().find(std::string_view(name, size)) != named_calendars().end();
}

std::size_t local_name_of(const calendar* value, char* out, std::size_t capacity) noexcept
{
    std::lock_guard<std::mutex> lock(calendar_mutex());
    for (const auto& entry : named_calendars())
    {
        if (entry.second.get() == value)
        {
            const std::size_t size = entry.first.size();
            std::memcpy(out, entry.first.data(), size < capacity ? size : capacity);
            return size;
        }
    }
    return 0;
}

const registry_table& registry()
{
    static const registry_table* const table = []() noexcept
    {
        static const registry_table own{TABLE_VERSION,
            &local_find,
            &local_put,
            &local_erase,
            &local_contains,
            &local_name_of,
            &local_find_many,
            &local_put_many};
        void** const                slot = detail::process_shared_slot("dtcal");
        if (slot == nullptr)
        {
            return &own;
        }
        // Every copy that shares a registry stays loaded: the others call into the publisher
        // until the process ends, and it holds calendars whose code is in the registering copy.
        detail::pin_this_module();
        void* first = nullptr;
        if (std::atomic_ref<void*>(*slot).compare_exchange_strong(
                first, const_cast<registry_table*>(&own)))
        {
            return &own;
        }
        // Another version of DateTime: its table may differ, so keep a registry of our own.
        const auto* shared = static_cast<const registry_table*>(first);
        return shared->version_ == TABLE_VERSION ? shared : &own;
    }();
    return *table;
}

ptr_const<calendar> find_registered(std::string_view name)
{
    DATETIME_CHECK_VALUE(!name.empty(), "Calendar name is empty");
    ptr_const<calendar> found;
    DATETIME_CHECK_VALUE(
        registry().find_(name.data(), name.size(), &found), "Unregistered calendar: {}", name);
    return found;
}

// The calendars under the @p count names at @p names, read together into @p out. @p data and
// @p sizes are room for as many, so that the pair from_string usually reads allocates nothing.
void find_registered(const std::string_view* names,
    std::size_t                              count,
    const char**                             data,
    std::size_t*                             sizes,
    ptr_const<calendar>*                     out)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        DATETIME_CHECK_VALUE(!names[i].empty(), "Calendar name is empty");
        data[i]  = names[i].data();
        sizes[i] = names[i].size();
    }
    const auto found = registry().find_many_(data, sizes, count, out);
    DATETIME_CHECK_VALUE(found == count, "Unregistered calendar: {}", names[found]);
}

void check_registration(const std::string& name, const ptr_const<calendar>& value)
{
    // ',' separates a convention from its calendars; '+' and '~' combine calendars.
    DATETIME_CHECK_VALUE(!name.empty() && name.find_first_of(",+~") == std::string::npos,
        "Invalid calendar name '{}'",
        name);
    DATETIME_CHECK_VALUE(value != nullptr, "Calendar '{}' is null", name);
    DATETIME_CHECK_VALUE(detail::trim_calendar_name(name) == name,
        "Calendar name '{}' has leading or trailing spaces",
        name);
}
}  // namespace

//-----------------------------------------------------------------------------
void calendar_registry::keep_text(const std::string& name, const calendar& value)
{
    // A calendar keeps its text while that text still reads back to it, so a
    // second name never renames an earlier registration. The calendar found
    // is declared first, to be released after the lock.
    static std::mutex           naming_mutex;
    ptr_const<calendar>         current;
    std::lock_guard<std::mutex> lock(naming_mutex);
    const std::string&          text = value.source_text_;
    if (text.empty() || !registry().find_(text.data(), text.size(), &current) ||
        current.get() != &value)
    {
        value.source_text_ = name;
    }
}

//-----------------------------------------------------------------------------
void calendar_registry::register_calendar(const std::string& name, ptr_const<calendar> value)
{
    check_registration(name, value);
    keep_text(name, *value);
    if (!registry().put_(name.data(), name.size(), &value))
    {
        throw std::bad_alloc();
    }
}

//-----------------------------------------------------------------------------
void calendar_registry::register_calendars(
    const std::vector<std::string>& names, const std::vector<ptr_const<calendar>>& values)
{
    DATETIME_CHECK_VALUE(names.size() == values.size(),
        "{} calendar names for {} calendars",
        names.size(),
        values.size());
    std::vector<const char*>   data;
    std::vector<std::size_t>   sizes;
    std::set<std::string_view> seen;
    std::set<const calendar*>  named;
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        check_registration(names[i], values[i]);
        DATETIME_CHECK_VALUE(
            seen.insert(names[i]).second, "Calendar name '{}' is repeated", names[i]);
        data.push_back(names[i].data());
        sizes.push_back(names[i].size());
    }
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        if (named.insert(values[i].get()).second)  // The first name, as one at a time.
        {
            keep_text(names[i], *values[i]);
        }
    }
    if (!registry().put_many_(data.data(), sizes.data(), names.size(), values.data()))
    {
        throw std::bad_alloc();
    }
}

//-----------------------------------------------------------------------------
void calendar_registry::unregister_calendar(const std::string& name)
{
    registry().erase_(name.data(), name.size());
}

//-----------------------------------------------------------------------------
bool calendar_registry::is_registered(const std::string& name)
{
    return registry().contains_(name.data(), name.size());
}

//-----------------------------------------------------------------------------
std::string calendar_registry::name_of(const calendar& value)
{
    std::string name(64, '\0');
    const auto  size = registry().name_of_(&value, name.data(), name.size());
    if (size > name.size())
    {
        name.resize(size);
        registry().name_of_(&value, name.data(), name.size());
    }
    name.resize(size);
    return name;
}

//-----------------------------------------------------------------------------
ptr_const<calendar> calendar_registry::from_string(const std::string& registered_names)
{
    // A combination keeps the expression it was built from (calendar::to_string); one name
    // returns the registered calendar, which keeps its registered name.
    const auto keep = [&registered_names](ptr_const<calendar> result)
    {
        result->source_text_ = registered_names;
        return result;
    };
    // find_registered rejects an empty name ("", "+GBLO", "GBLO++USNY", "GBLO~").
    // Resolve common single names and flat combinations without temporary
    // expression trees. Look up each name anew so replacements remain visible.
    const std::string_view text      = registered_names;
    const auto             separator = text.find_first_of("+~");
    if (separator == std::string_view::npos)
    {
        return find_registered(detail::trim_calendar_name(text));
    }
    if (text.find_first_of("+~", separator + 1) == std::string_view::npos)
    {
        const std::array           names{detail::trim_calendar_name(text.substr(0, separator)),
            detail::trim_calendar_name(text.substr(separator + 1))};
        std::array<const char*, 2> data{};
        std::array<std::size_t, 2> sizes{};
        std::vector<ptr_const<calendar>> pair(2);
        find_registered(names.data(), names.size(), data.data(), sizes.data(), pair.data());
        if (text[separator] == '+')
        {
            return keep(util::make_ptr_const<calendar_sequence>(std::move(pair)));
        }
        return keep(util::make_ptr_const<calendar_union>(std::move(pair)));
    }
    const auto terms = detail::parse_calendar_expression(registered_names);

    std::vector<std::string_view> all;
    for (const auto& names : terms)
    {
        all.insert(all.end(), names.begin(), names.end());
    }
    std::vector<const char*>         data(all.size());
    std::vector<std::size_t>         sizes(all.size());
    std::vector<ptr_const<calendar>> found(all.size());
    find_registered(all.data(), all.size(), data.data(), sizes.data(), found.data());

    std::vector<ptr_const<calendar>> united;
    united.reserve(terms.size());
    auto next = found.begin();
    for (const auto& names : terms)
    {
        std::vector<ptr_const<calendar>> sequence(
            next, next + static_cast<std::ptrdiff_t>(names.size()));
        next += static_cast<std::ptrdiff_t>(names.size());
        united.push_back(sequence.size() == 1
                             ? std::move(sequence.front())
                             : util::make_ptr_const<calendar_sequence>(std::move(sequence)));
    }
    return keep(united.size() == 1 ? std::move(united.front())
                                   : util::make_ptr_const<calendar_union>(std::move(united)));
}

}  // namespace datetime
