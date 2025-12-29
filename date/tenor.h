#pragma once
#include <array>
#include <optional>
#include <string>
#include <string_view>

#include "UtilModule.h"
#include "common/macros.h"

namespace quarisma
{
class datetime;

enum class frequency_type : int
{
    INVALID     = -1,
    ANNUAL      = 0,
    SEMI_ANNUAL = 1,
    FOURMONTHLY = 2,
    QUARTERLY   = 3,
    BIMONTHLY   = 4,
    MONTHLY     = 5,
    FOURWEEKLY  = 6,
    BIWEEKLY    = 7,
    WEEKLY      = 8,
    DAILY       = 9
};

enum class tenor_unit : int
{
    INVALID      = -1,
    DAY          = 0,
    BUSINESS_DAY = 1,
    WEEK         = 2,
    MONTH        = 3,
    YEAR         = 4
};

class UTIL_VISIBILITY tenor
{
public:
    tenor() : n_(0), unit_(tenor_unit::INVALID) {}

    explicit tenor(int n, tenor_unit type) : n_(n), unit_(type) {}

    UTIL_API explicit tenor(std::string_view t);

    UTIL_API explicit tenor(int n, frequency_type freq);

    explicit tenor(frequency_type freq) : tenor(1, freq) {}

    UTIL_API tenor& operator=(std::string_view t);

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR bool empty() const { return unit_ == tenor_unit::INVALID; }

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR bool is_month_based_interval() const
    {
        return (unit_ == tenor_unit::MONTH || unit_ == tenor_unit::YEAR);
    }

    QUARISMA_NODISCARD std::optional<int> months() const;

    QUARISMA_NODISCARD std::optional<int> days(bool strict) const;

    QUARISMA_NODISCARD QUARISMA_CONSTEXPR int  n() const { return n_; }
    QUARISMA_NODISCARD QUARISMA_CONSTEXPR int  compare(const tenor& rhs) const { return n_ - rhs.n_; }
    QUARISMA_NODISCARD QUARISMA_CONSTEXPR bool has_same_units(const tenor& rhs) const
    {
        return unit_ == rhs.unit_;
    }
    QUARISMA_NODISCARD QUARISMA_CONSTEXPR tenor_unit unit() const { return unit_; }

    QUARISMA_NODISCARD tenor operator-() const noexcept { return tenor(-n_, unit_); }

    QUARISMA_NODISCARD UTIL_API std::string to_string() const;

private:
    void initialize(std::string_view t);

    int        n_;
    tenor_unit unit_;
};
}  // namespace quarisma