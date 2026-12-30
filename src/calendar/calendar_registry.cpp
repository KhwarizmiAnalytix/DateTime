// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_registry.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <new>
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
constexpr std::uint32_t TABLE_VERSION = 2;  // change it when the table changes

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
        static const registry_table own{
            TABLE_VERSION, &local_find, &local_put, &local_erase, &local_contains, &local_name_of};
        void** const slot = detail::process_shared_slot("dtcal");
        if (slot == nullptr)
        {
            return &own;
        }
        void* first = nullptr;
        if (std::atomic_ref<void*>(*slot).compare_exchange_strong(
                first, const_cast<registry_table*>(&own)))
        {
            detail::pin_this_module();  // the others call into it until the process ends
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
}  // namespace

//-----------------------------------------------------------------------------
void calendar_registry::register_calendar(const std::string& name, ptr_const<calendar> value)
{
    // ',' separates a convention from its calendars; '+' and '~' combine calendars.
    DATETIME_CHECK_VALUE(!name.empty() && name.find_first_of(",+~") == std::string::npos,
        "Invalid calendar name '{}'",
        name);
    DATETIME_CHECK_VALUE(value != nullptr, "Calendar '{}' is null", name);
    DATETIME_CHECK_VALUE(detail::trim_calendar_name(name) == name,
        "Calendar name '{}' has leading or trailing spaces",
        name);
    {
        // A calendar keeps its text while that text still reads back to it, so a
        // second name never renames an earlier registration. The calendar found
        // is declared first, to be released after the lock.
        static std::mutex           naming_mutex;
        ptr_const<calendar>         current;
        std::lock_guard<std::mutex> lock(naming_mutex);
        const std::string&          text = value->source_text_;
        if (text.empty() || !registry().find_(text.data(), text.size(), &current) ||
            current != value)
        {
            value->source_text_ = name;
        }
    }
    if (!registry().put_(name.data(), name.size(), &value))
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
        std::vector<ptr_const<calendar>> pair;
        pair.reserve(2);
        pair.push_back(find_registered(detail::trim_calendar_name(text.substr(0, separator))));
        pair.push_back(find_registered(detail::trim_calendar_name(text.substr(separator + 1))));
        if (text[separator] == '+')
        {
            return keep(util::make_ptr_const<calendar_sequence>(std::move(pair)));
        }
        return keep(util::make_ptr_const<calendar_union>(std::move(pair)));
    }
    const auto terms = detail::parse_calendar_expression(registered_names);

    std::vector<ptr_const<calendar>> united;
    united.reserve(terms.size());
    for (const auto& names : terms)
    {
        std::vector<ptr_const<calendar>> sequence;
        sequence.reserve(names.size());
        for (const auto name : names)
        {
            sequence.push_back(find_registered(name));
        }
        united.push_back(sequence.size() == 1
                             ? std::move(sequence.front())
                             : util::make_ptr_const<calendar_sequence>(std::move(sequence)));
    }
    return keep(united.size() == 1 ? std::move(united.front())
                                   : util::make_ptr_const<calendar_union>(std::move(united)));
}

}  // namespace datetime
