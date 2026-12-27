// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_COMMON_SHORT_VECTOR_H
#define DATETIME_COMMON_SHORT_VECTOR_H

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace datetime::util
{
/// A sequence that usually holds one element, which it stores without allocating. Several elements
/// are held in a std::vector. Contiguous. Adding or removing an element, and moving the sequence,
/// invalidate iterators and references.
template <class T> class short_vector
{
public:
    using value_type      = T;
    using size_type       = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference       = T&;
    using const_reference = const T&;
    using iterator        = T*;
    using const_iterator  = const T*;

    short_vector() = default;
    short_vector(std::initializer_list<T> values)
    {
        reserve(values.size());
        for (const T& value : values)
        {
            push_back(value);
        }
    }

    size_type size() const noexcept
    {
        return many_.empty() ? static_cast<size_type>(one_.has_value()) : many_.size();
    }
    bool empty() const noexcept { return size() == 0; }

    T*       data() noexcept { return many_.empty() ? address(one_) : many_.data(); }
    const T* data() const noexcept { return many_.empty() ? address(one_) : many_.data(); }

    iterator       begin() noexcept { return data(); }
    const_iterator begin() const noexcept { return data(); }
    iterator       end() noexcept { return data() + size(); }
    const_iterator end() const noexcept { return data() + size(); }

    T&       operator[](size_type i) noexcept { return data()[i]; }
    const T& operator[](size_type i) const noexcept { return data()[i]; }
    /// @throws std::out_of_range if @p i is not below size().
    const T& at(size_type i) const
    {
        if (i >= size())
        {
            throw std::out_of_range("short_vector: no element at this position");
        }
        return data()[i];
    }
    T&       at(size_type i) { return const_cast<T&>(std::as_const(*this).at(i)); }
    T&       front() noexcept { return *data(); }
    const T& front() const noexcept { return *data(); }
    T&       back() noexcept { return data()[size() - 1]; }
    const T& back() const noexcept { return data()[size() - 1]; }

    void reserve(size_type count)
    {
        if (count > 1)
        {
            many_.reserve(count);
        }
    }

    void clear() noexcept
    {
        one_.reset();
        many_.clear();
    }

    /// Takes a copy, so that @p value may be an element of this sequence.
    T& push_back(T value)
    {
        if (many_.empty())
        {
            if (!one_)
            {
                return one_.emplace(std::move(value));
            }
            many_.reserve(2);  // No allocation can fail once the first element has moved.
            many_.push_back(std::move(*one_));
            one_.reset();
        }
        return many_.emplace_back(std::move(value));
    }

    bool operator==(const short_vector& other) const
    {
        return std::equal(begin(), end(), other.begin(), other.end());
    }

private:
    template <class Optional> static auto address(Optional& value) noexcept
    {
        return value ? &*value : nullptr;
    }

    // At most one of these holds elements.
    std::optional<T> one_;
    std::vector<T>   many_;
};
}  // namespace datetime::util

#endif  // DATETIME_COMMON_SHORT_VECTOR_H
