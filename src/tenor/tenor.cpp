// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/tenor.h"
#include "common/datetime_macros.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include "common/date_constant.h"

using namespace datetime::date_constant;

namespace datetime
{
namespace
{
constexpr std::array<char, 5> UNIT_CHARS = {'d', 'b', 'w', 'm', 'y'};

constexpr bool is_letter(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/// int multiplication that reports overflow as a caller error instead of wrapping.
int checked_mul(int lhs, int rhs, std::string_view what)
{
    const auto product = static_cast<std::int64_t>(lhs) * rhs;
    DATETIME_CHECK_VALUE(
        product >= std::numeric_limits<int>::min() && product <= std::numeric_limits<int>::max(),
        "tenor: {} overflows int for {}",
        what,
        lhs);
    return static_cast<int>(product);
}
}  // namespace

tenor::tenor(int n, tenor_unit_enum type) : n_(n), unit_(type)
{
    DATETIME_CHECK_VALUE(is_duration() || empty(), "Invalid duration unit");
}

tenor tenor::operator-() const
{
    DATETIME_CHECK_VALUE(n_ != std::numeric_limits<int>::min(), "Cannot negate tenor");
    return tenor(-n_, unit_);
}

//-----------------------------------------------------------------------------
std::optional<int> tenor::months() const
{
    switch (unit_)
    {
    case tenor_unit_enum::MONTH:
        return n_;
    case tenor_unit_enum::YEAR:
        return checked_mul(n_, MONTHS_PER_YEAR, "months in years");
    case tenor_unit_enum::DAY:
    case tenor_unit_enum::WEEK:
    case tenor_unit_enum::BUSINESS_DAY:
    default:
        return std::nullopt;
    }
}

//-----------------------------------------------------------------------------
std::optional<int> tenor::days(bool strict) const
{
    switch (unit_)
    {
    case tenor_unit_enum::DAY:
        return n_;
    case tenor_unit_enum::WEEK:
        return checked_mul(n_, DAYS_PER_WEEK, "days in weeks");
    // Approximations, only when not strict: 7/5 calendar days per business day,
    // 30 days per month and 365 days per year.
    case tenor_unit_enum::BUSINESS_DAY:
        return strict ? std::nullopt : std::optional<int>(checked_mul(n_, 7, "business days") / 5);
    case tenor_unit_enum::MONTH:
        return strict ? std::nullopt : std::optional<int>(checked_mul(n_, 30, "days in months"));
    case tenor_unit_enum::YEAR:
        return strict ? std::nullopt : std::optional<int>(checked_mul(n_, 365, "days in years"));
    default:
        DATETIME_THROW("tenor::days: unsupported tenor unit {}", static_cast<int>(unit_));
    }
}

//-----------------------------------------------------------------------------
std::string tenor::to_string() const
{
    if (empty())
    {
        return "INVALID";
    }
    // An int has at most 11 characters, plus one for the unit.
    std::array<char, 12> text{};
    char*                end = std::to_chars(text.data(), text.data() + text.size() - 1, n_).ptr;
    *end++                   = UNIT_CHARS[static_cast<std::size_t>(unit_)];
    return std::string(text.data(), end);
}

//-----------------------------------------------------------------------------
tenor::tenor(std::string_view t) : tenor(from_string(t)) {}

//-----------------------------------------------------------------------------
tenor tenor::from_string(std::string_view t)
{
    tenor out;
    if (t.empty() || t == "INVALID")
    {
        out.unit_ = tenor_unit_enum::INVALID;
        out.n_    = 0;
        return out;
    }

    // A tenor is a count and a unit. Names such as "QUARTERLY" are not accepted.
    DATETIME_CHECK_VALUE(!is_letter(t.front()),
        "Invalid tenor '{}': expected a signed count and unit such as 3M",
        t);

    const char unit = t.back();
    t.remove_suffix(1);

    // The whole prefix must be an integer (optionally signed), in every build
    // type: "3oopsM" is rejected instead of being read as 3M.
    {
        std::string_view digits = t;
        if (!digits.empty() && digits.front() == '+')
        {
            digits.remove_prefix(1);
            // from_chars accepts a '-' of its own: "+-3M" would be read as -3M.
            DATETIME_CHECK_VALUE(
                digits.empty() || digits.front() != '-', "Invalid tenor number '{}'", t);
        }
        const char* const last = digits.data() + digits.size();
        const auto [ptr, ec]   = std::from_chars(
            digits.data(), last, out.n_);  // NOLINT(bugprone-suspicious-stringview-data-usage)
        DATETIME_CHECK_VALUE(
            ec == std::errc{} && ptr == last && !digits.empty(), "Invalid tenor number '{}'", t);
    }
    switch (unit)
    {
    case 'd':
    case 'D':
        out.unit_ = tenor_unit_enum::DAY;
        break;
    case 'b':
    case 'B':
        out.unit_ = tenor_unit_enum::BUSINESS_DAY;
        break;
    case 'w':
    case 'W':
        out.unit_ = tenor_unit_enum::WEEK;
        break;
    case 'm':
    case 'M':
        out.unit_ = tenor_unit_enum::MONTH;
        break;
    case 'y':
    case 'Y':
        out.unit_ = tenor_unit_enum::YEAR;
        break;
    default:
        DATETIME_THROW_VALUE("Invalid tenor unit '{}'. Expected D, W, M, Y or B", unit);
    }
    return out;
}
}  // namespace datetime
