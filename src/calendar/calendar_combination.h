// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H
#define DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H

#include "calendar/calendar_bounded.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "src/date_range.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <typeinfo>
#include <vector>

namespace datetime::detail
{
/// Access to the closed-day bits of exact calendar_single objects.
struct closed_day_words
{
    // Only exact built-in types close the days their bits say.
    static bool indexed(const calendar& cal) noexcept
    {
        return typeid(cal) == typeid(calendar_single) &&
               !static_cast<const calendar_single&>(cal).search_dates_;
    }

    /// Closed days among the 64 that start on epoch day 64 * @p index.
    static std::uint64_t word(const calendar_single& cal, std::int64_t index) noexcept
    {
        const std::int64_t offset = index - cal.first_closed_day_ / 64;
        if (offset >= 0 && offset < static_cast<std::int64_t>(cal.closed_days_.size()))
        {
            return cal.closed_days_[static_cast<std::size_t>(offset)];
        }
        return cal.weekend_word(64 * index);
    }

    static std::uint64_t weekend_days(const calendar_single& cal) noexcept
    {
        return cal.weekend_days_;
    }
};

// Floor division: epoch days before 1970 are negative.
inline std::int64_t word_of(std::int64_t day) noexcept
{
    return day / 64 - (day % 64 < 0 ? 1 : 0);
}

inline std::int64_t epoch_day(const date& value) noexcept
{
    return value.to_sys_days().time_since_epoch().count();
}

// The calendar a combination reads for a member. A combination takes its members'
// holidays to cover every date it is asked about, so it reads through calendar_bounded.
inline const calendar& data_of(const calendar& cal) noexcept
{
    const calendar* current = &cal;
    while (typeid(*current) == typeid(calendar_bounded))
    {
        current = static_cast<const calendar_bounded&>(*current).holidays().get();
    }
    return *current;
}

// Whether the word loops can read the members as they are. Inspect live members on
// each call: a caller may retain a mutable alias.
template <class Combined> bool indexed_members(const Combined& combined)
{
    const auto& members = combined.calendars();
    return typeid(combined) == typeid(Combined) && !members.empty() &&
           std::all_of(members.begin(),
               members.end(),
               [](const auto& member) { return closed_day_words::indexed(*member); });
}

// The members of a combination with calendar_bounded wrappers removed, for the word
// loops. Resolved on each call.
class unwrapped_members
{
public:
    // False if a member is another kind of calendar, such as a combination, or none is
    // bounded: indexed_members() has then already answered.
    template <class Combined> bool resolve(const Combined& combined)
    {
        const auto& calendars = combined.calendars();
        if (typeid(combined) != typeid(Combined) ||
            std::none_of(calendars.begin(),
                calendars.end(),
                [](const auto& item) { return typeid(*item) == typeid(calendar_bounded); }))
        {
            return false;
        }
        size_                       = calendars.size();
        const calendar_single** out = few_.data();
        if (size_ > few_.size())
        {
            many_.resize(size_);
            out = many_.data();
        }
        data_ = out;
        for (const auto& item : calendars)
        {
            const calendar& cal = data_of(*item);
            if (!closed_day_words::indexed(cal))
            {
                return false;
            }
            *out++ = static_cast<const calendar_single*>(&cal);
        }
        return true;
    }

    const calendar_single* const* begin() const noexcept { return data_; }
    const calendar_single* const* end() const noexcept { return data_ + size_; }

private:
    std::array<const calendar_single*, 4> few_;  // Usual combinations do not allocate.
    std::vector<const calendar_single*>   many_;
    const calendar_single* const*         data_{nullptr};
    std::size_t                           size_{0};
};

// A combination of any depth with calendar_bounded wrappers removed, for the word
// loops: its nodes in prefix order, each combination before its members. Resolved on
// each call.
class combination_tree
{
public:
    // False if a calendar of the tree is neither a combination nor an indexed
    // calendar_single.
    template <class Combined> bool resolve(const Combined& combined)
    {
        return typeid(combined) == typeid(Combined) &&
               add_combination(combined.calendars(), std::is_same_v<Combined, calendar_union>);
    }

    // The root's value, where @p leaf gives the open days of a calendar_single as bits:
    // a sequence opens what all its members open, a union what any of them does.
    template <class Leaf> std::uint64_t open_bits(Leaf leaf) const noexcept
    {
        return open_bits(size_ > few_.size() ? many_.data() : few_.data(), leaf);
    }

private:
    struct node
    {
        const calendar_single* calendar_;  // Null for a combination.
        std::size_t            size_;      // Nodes of the subtree, this one included.
        bool                   any_open_;  // A union.
    };

    template <class Leaf> static std::uint64_t open_bits(const node* root, Leaf leaf) noexcept
    {
        if (root->calendar_ != nullptr)
        {
            return leaf(*root->calendar_);
        }
        const node*   end  = root + root->size_;
        const node*   item = root + 1;
        std::uint64_t open = open_bits(item, leaf);
        for (item += item->size_; item < end; item += item->size_)
        {
            const auto bits = open_bits(item, leaf);
            open            = root->any_open_ ? open | bits : open & bits;
        }
        return open;
    }

    void push(const node& value)
    {
        if (size_ < few_.size())
        {
            few_[size_] = value;
        }
        else
        {
            if (size_ == few_.size())
            {
                many_.assign(few_.begin(), few_.end());
            }
            many_.push_back(value);
        }
        ++size_;
    }

    bool add_combination(const std::vector<ptr_const<calendar>>& members, bool any_open)
    {
        if (members.empty())
        {
            return false;
        }
        const std::size_t root = size_;
        push({nullptr, 0, any_open});
        for (const auto& member : members)
        {
            if (!add(data_of(*member)))
            {
                return false;
            }
        }
        (size_ > few_.size() ? many_[root] : few_[root]).size_ = size_ - root;
        return true;
    }

    bool add(const calendar& cal)
    {
        if (closed_day_words::indexed(cal))
        {
            push({static_cast<const calendar_single*>(&cal), 1, false});
            return true;
        }
        if (typeid(cal) == typeid(calendar_sequence))
        {
            return add_combination(static_cast<const calendar_sequence&>(cal).calendars(), false);
        }
        if (typeid(cal) == typeid(calendar_union))
        {
            return add_combination(static_cast<const calendar_union&>(cal).calendars(), true);
        }
        return false;
    }

    std::array<node, 8> few_;  // Usual combinations do not allocate.
    std::vector<node>   many_;
    std::size_t         size_{0};
};

// The calendar_single behind a member, from calendars() or from unwrapped_members.
inline const calendar_single& single_of(const ptr_const<calendar>& member) noexcept
{
    return static_cast<const calendar_single&>(*member);
}

inline const calendar_single& single_of(const calendar_single* member) noexcept
{
    return *member;
}

// Runs @p query on what the word loops can read, the members themselves or the tree
// behind them, and returns true; false for a calendar only the day-by-day methods can
// ask.
template <class Combined, class Query> bool with_words(const Combined& combined, Query query)
{
    if (indexed_members(combined))
    {
        query(combined.calendars());
        return true;
    }
    unwrapped_members members;
    if (members.resolve(combined))
    {
        query(members);
        return true;
    }
    // A nested combination. Walking its tree costs about twice the flat loops above.
    combination_tree tree;
    if (!tree.resolve(combined))
    {
        return false;
    }
    query(tree);
    return true;
}

// The bits of a word from epoch day @p day on, and up to it.
inline std::uint64_t from_day(std::int64_t day) noexcept
{
    return ~std::uint64_t{0} << static_cast<unsigned>(day - 64 * word_of(day));
}

inline std::uint64_t up_to_day(std::int64_t day) noexcept
{
    return ~std::uint64_t{0} >> static_cast<unsigned>(63 - (day - 64 * word_of(day)));
}

// Open days of the combination among the 64 that start on epoch day 64 * @p index:
// a sequence is closed when any member is, a union when all are.
template <class Combined, class Members>
std::uint64_t open_word(const Members& members, std::int64_t index) noexcept
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    std::uint64_t  closed   = any_open ? ~std::uint64_t{0} : 0;
    for (const auto& member : members)
    {
        const auto bits = closed_day_words::word(single_of(member), index);
        closed          = any_open ? closed & bits : closed | bits;
    }
    return ~closed;
}

// The same for a tree, which has its own unions and sequences.
template <class Combined>
std::uint64_t open_word(const combination_tree& tree, std::int64_t index) noexcept
{
    return tree.open_bits(
        [index](const calendar_single& cal) { return ~closed_day_words::word(cal, index); });
}

// Business days of the combination in [from, to), epoch days with from <= to.
template <class Combined, class Members>
int count_words(const Members& members, std::int64_t from, std::int64_t to) noexcept
{
    if (from >= to)
    {
        return 0;
    }
    const std::int64_t first = word_of(from);
    const std::int64_t last  = word_of(to - 1);
    int                count = 0;
    for (std::int64_t index = first; index <= last; ++index)
    {
        std::uint64_t open = open_word<Combined>(members, index);
        if (index == first)
        {
            open &= from_day(from);
        }
        if (index == last)
        {
            open &= up_to_day(to - 1);
        }
        count += std::popcount(open);
    }
    return count;
}

// The @p n-th business day after @p start, or before it if Forward is false; n > 0 and
// some weekday must be open.
template <class Combined, bool Forward, class Members>
std::int64_t nth_business_day(const Members& members, std::int64_t start, std::int64_t n) noexcept
{
    const std::int64_t day   = start + (Forward ? 1 : -1);
    std::int64_t       index = word_of(day);
    std::uint64_t      open =
        open_word<Combined>(members, index) & (Forward ? from_day(day) : up_to_day(day));
    for (int count = std::popcount(open); n > count; count = std::popcount(open))
    {
        n -= count;
        index += Forward ? 1 : -1;
        open = open_word<Combined>(members, index);
    }
    // Drop the open days that come before the one wanted.
    for (; n > 1; --n)
    {
        open &= Forward ? open - 1 : ~std::bit_floor(open);
    }
    return 64 * index + (Forward ? std::countr_zero(open) : 63 - std::countl_zero(open));
}

// Most days in any 7 that the combination can open, from its members' weekends
// alone; 7 where another kind of calendar leaves that unknown.
template <class Combined> int weekly_business_days(const Combined& combined)
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    if (typeid(combined) != typeid(Combined) || combined.calendars().empty())
    {
        return 7;
    }
    std::uint64_t closed = any_open ? 0x7F : 0;
    for (const auto& member : combined.calendars())
    {
        const calendar& cal = data_of(*member);
        if (typeid(cal) == typeid(calendar_single))
        {
            const auto weekend =
                closed_day_words::weekend_days(static_cast<const calendar_single&>(cal));
            closed = any_open ? closed & weekend : closed | weekend;
        }
        else if (any_open)
        {
            return 7;  // It may open any weekday.
        }
    }
    return 7 - std::popcount(closed);
}

// Whether the weekends of the members leave some weekday open.
template <class Combined, class Members> bool opens_some_weekday(const Members& members) noexcept
{
    constexpr bool any_open = std::is_same_v<Combined, calendar_union>;
    std::uint64_t  closed   = any_open ? 0x7F : 0;
    for (const auto& member : members)
    {
        const auto weekend = closed_day_words::weekend_days(single_of(member));
        closed             = any_open ? closed & weekend : closed | weekend;
    }
    return closed != 0x7F;
}

template <class Combined> bool opens_some_weekday(const combination_tree& tree) noexcept
{
    return tree.open_bits([](const calendar_single& cal)
               { return ~closed_day_words::weekend_days(cal) & 0x7FU; }) != 0;
}

template <class Combined> date shift_combined(const Combined& combined, date current, int n)
{
    if (current.invalid() || n == 0)
    {
        return current;
    }
    const int direction = n > 0 ? 1 : -1;
    auto      remaining = std::int64_t{n} * direction;
    if (remaining > 7)
    {
        // Reject an out-of-range target before a long iteration.
        checked_shift(current, direction * minimum_span(remaining, weekly_business_days(combined)));
    }
    const std::int64_t start  = epoch_day(current);
    std::int64_t       result = 0;
    bool               found  = false;
    // One step of a union is usually each member looking at one day: cheaper than words.
    if (remaining > 1 || !std::is_same_v<Combined, calendar_union>)
    {
        with_words(combined,
            [&](const auto& members)
            {
                // With no weekday ever open nothing bounds the search, which the plain
                // steps reject.
                if (opens_some_weekday<Combined>(members))
                {
                    result = n > 0 ? nth_business_day<Combined, true>(members, start, remaining)
                                   : nth_business_day<Combined, false>(members, start, remaining);
                    found  = true;
                }
            });
    }
    if (found)
    {
        return debug_checked_date(checked_shift(current, result - start));
    }
    // Plain steps: each moves to the adjacent business day, so one check of the
    // result covers the range.
    while (remaining-- > 0)
    {
        current = direction > 0 ? combined.next_business_day(current + 1)
                                : combined.previous_business_day(current - 1);
    }
    return debug_checked_date(current);
}
}  // namespace datetime::detail

#endif  // DATETIME_SRC_CALENDAR_CALENDAR_COMBINATION_H
