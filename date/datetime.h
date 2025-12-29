#pragma once

#include <cstddef>
#include <iostream>
#include <limits>
#include <string>

#include "UtilModule.h"
#include "common/constants.h"
#include "common/macros.h"
#include "common/wrapping_hints.h"
#include "date/datetime_enums.h"

#if QUARISMA_HAS_THREE_WAY_COMPARISON
#include <compare>
#endif

namespace quarisma
{
class UTIL_VISIBILITY datetime
{
public:
    constexpr explicit datetime(double data = std::numeric_limits<double>::quiet_NaN()) noexcept
        : data_(data)
    {
    }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR bool empty() const noexcept
    {
        return is_almost_zero(data_) || std::isnan(data_);
    };

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR size_t serial() const noexcept
    {
        return static_cast<size_t>(data_);
    }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR double as_float() const noexcept { return data_; }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR double day_fraction() const noexcept
    {
        return data_ - static_cast<double>(serial());
    }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR week_day_type week_day() const noexcept
    {
        const size_t n = (serial() - 1) % 7;
        return static_cast<quarisma::week_day_type>((n == 0) ? 7 : n);
    }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR inline bool is_weekend() const noexcept
    {
        auto wd = week_day();
        return (wd == week_day_type::SATURDAY || wd == week_day_type::SUNDAY);
    }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR datetime previous_or_same(week_day_type wd) const noexcept
    {
        int diff = ((int)week_day() - (int)wd + 7) % 7;
        return (diff == 0) ? *this : datetime(data_ - diff);
    }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR datetime next_or_same(week_day_type wd) const noexcept
    {
        int diff = ((int)wd - (int)week_day() + 7) % 7;
        return (diff == 0) ? *this : datetime(data_ - diff);
    }

    QUARISMA_NODISCARD UTIL_API std::string to_string() const;

    QUARISMA_CONSTEXPR datetime& operator=(double shift) noexcept
    {
        data_ = shift;
        return *this;
    }
    QUARISMA_CONSTEXPR datetime& operator+=(double shift) noexcept
    {
        data_ += shift;
        return *this;
    }
    QUARISMA_CONSTEXPR datetime& operator++() noexcept
    {
        ++data_;
        return *this;
    }
    QUARISMA_CONSTEXPR datetime& operator--() noexcept
    {
        --data_;
        return *this;
    }
    QUARISMA_NODISCARD QUARISMA_CONSTEXPR datetime operator+(double days) const noexcept
    {
        return datetime(data_ + days);
    }
    QUARISMA_NODISCARD QUARISMA_CONSTEXPR datetime operator-(double days) const noexcept
    {
        return datetime(data_ - days);
    }
    QUARISMA_NODISCARD QUARISMA_CONSTEXPR double operator-(const datetime& rhs) const noexcept
    {
        return data_ - rhs.data_;
    };

#if QUARISMA_HAS_THREE_WAY_COMPARISON
    QUARISMA_NODISCARD constexpr std::partial_ordering operator<=>(const datetime& rhs) const noexcept
    {
        return data_ <=> rhs.data_;
    }
    QUARISMA_NODISCARD constexpr bool operator==(const datetime& rhs) const noexcept = default;
#else
    bool operator<(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
    bool operator>(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
    bool operator<=(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
    bool operator>=(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
    bool operator==(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
    bool operator!=(const datetime& rhs) const noexcept { return data_ < rhs.data_; }
#endif

    QUARISMA_CONSTEXPR explicit operator double() const noexcept { return data_; };

    datetime(const datetime&)                                   = default;
    datetime&                    operator=(const datetime&)     = default;
    QUARISMA_WRAPEXCLUDE           datetime(datetime&&) noexcept  = default;
    QUARISMA_WRAPEXCLUDE datetime& operator=(datetime&&) noexcept = default;
    ~datetime()                                                 = default;

    friend std::ostream& operator<<(std::ostream& os, const datetime& dt);

private:
    double data_;
};

inline std::ostream& operator<<(std::ostream& os, const datetime& dt)
{
    os << dt.to_string();
    return os;
}

}  // namespace quarisma
