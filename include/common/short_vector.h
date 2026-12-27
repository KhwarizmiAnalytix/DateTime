// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_COMMON_SHORT_VECTOR_H
#define DATETIME_COMMON_SHORT_VECTOR_H

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <type_traits>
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
    short_vector(const short_vector&) = default;
    /// Leaves @p other empty.
    short_vector(short_vector&& other) noexcept { take(other); }
    ~short_vector() = default;

    /// Changes nothing if copying throws.
    short_vector& operator=(const short_vector& other)
    {
        if (this != &other)
        {
            short_vector copy(other);
            take(copy);
        }
        return *this;
    }
    /// Leaves @p other empty.
    short_vector& operator=(short_vector&& other) noexcept
    {
        if (this != &other)
        {
            take(other);
        }
        return *this;
    }

    size_type size() const noexcept { return size_; }
    bool      empty() const noexcept { return size_ == 0; }

    T*       data() noexcept { return size_ == 1 ? &only(one_) : many_.data(); }
    const T* data() const noexcept { return size_ == 1 ? &only(one_) : many_.data(); }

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
        size_ = 0;
        one_.reset();
        many_.clear();
    }

    /// Takes a copy, so that @p value may be an element of this sequence.
    T& push_back(T value)
    {
        if (size_ == 0)
        {
            one_.emplace(std::move(value));
            size_ = 1;
            return *one_;
        }
        if (size_ == 1)
        {
            many_.reserve(2);  // No allocation can fail once the first element has moved.
            many_.push_back(std::move(only(one_)));
            many_.push_back(std::move(value));
            one_.reset();
        }
        else
        {
            many_.push_back(std::move(value));
        }
        ++size_;
        return many_.back();
    }

    bool operator==(const short_vector& other) const
    {
        return std::equal(begin(), end(), other.begin(), other.end());
    }

private:
    static_assert(std::is_nothrow_move_constructible_v<T>, "size_ must always match the elements");

    /// The inline element, which exists whenever size_ is 1.
    template <class Optional> static auto& only(Optional& one) noexcept
    {
        return *one;  // NOLINT(bugprone-unchecked-optional-access)
    }

    void take(short_vector& other) noexcept
    {
        one_.reset();
        if (other.one_)
        {
            one_.emplace(std::move(*other.one_));
        }
        many_ = std::move(other.many_);
        size_ = other.size_;
        other.clear();
    }

    // First, so that reading a sequence does not touch the far end of one_. one_ holds the element
    // when this is 1; many_ holds them when it is more.
    size_type        size_ = 0;
    std::optional<T> one_;
    std::vector<T>   many_;
};
}  // namespace datetime::util

#endif  // DATETIME_COMMON_SHORT_VECTOR_H
