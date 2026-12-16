// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor.h"
#include "common/datetime_macros.h"

#include <algorithm>  // For std::transform
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "common/date_constant.h"
#include "date.h"

using namespace datetime::date_constant;

namespace std
{
template <> struct hash<std::pair<int, datetime::tenor_unit_enum>>
{
    std::size_t operator()(const std::pair<int, datetime::tenor_unit_enum>& p) const
    {
        // Combine the hash of both members (int and tenor_unit_enum)
        // XOR is a simple way to combine hashes, though not perfect
        return std::hash<int>()(p.first) ^ std::hash<int>()(static_cast<int>(p.second));
    }
};
}  // namespace std

namespace datetime
{
static constexpr std::array<char, 5> UNIT_CHARS = {'d', 'b', 'w', 'm', 'y'};

using frequency_to_tenor_map_t =
    std::unordered_map<frequency_enum, std::pair<tenor_unit_enum, int>>;
static const frequency_to_tenor_map_t& FREQUENCY_TO_TENOR()
{
    static const frequency_to_tenor_map_t map = {
        {frequency_enum::ANNUAL, {tenor_unit_enum::YEAR, 1}},
        {frequency_enum::SEMIANNUAL, {tenor_unit_enum::MONTH, 6}},
        {frequency_enum::FOURMONTHLY, {tenor_unit_enum::MONTH, 4}},
        {frequency_enum::QUARTERLY, {tenor_unit_enum::MONTH, 3}},
        {frequency_enum::BIMONTHLY, {tenor_unit_enum::MONTH, 2}},
        {frequency_enum::MONTHLY, {tenor_unit_enum::MONTH, 1}},
        {frequency_enum::FOURWEEKLY, {tenor_unit_enum::WEEK, 4}},
        {frequency_enum::BIWEEKLY, {tenor_unit_enum::WEEK, 2}},
        {frequency_enum::WEEKLY, {tenor_unit_enum::WEEK, 1}},
        {frequency_enum::DAILY, {tenor_unit_enum::DAY, 1}},
    };
    return map;
}

using special_cases_map_t = std::unordered_map<std::pair<int, tenor_unit_enum>, std::string>;
static const special_cases_map_t& SPECIAL_CASES()
{
    static const special_cases_map_t map = {
        {{2, tenor_unit_enum::MONTH}, "2m"},
        {{2, tenor_unit_enum::WEEK}, "2w"},
        {{3, tenor_unit_enum::MONTH}, "3m"},
        {{4, tenor_unit_enum::MONTH}, "4m"},
        {{4, tenor_unit_enum::WEEK}, "4w"},
        {{6, tenor_unit_enum::MONTH}, "6m"},
        /*{{2, tenor_unit_enum::MONTH}, "BIMONTHLY"},
        {{2, tenor_unit_enum::WEEK}, "BIWEEKLY"},
        {{3, tenor_unit_enum::MONTH}, "QUARTERLY"},
        {{4, tenor_unit_enum::MONTH}, "FOURMONTHLY"},
        {{4, tenor_unit_enum::WEEK}, "FOURWEEKLY"},
        {{6, tenor_unit_enum::MONTH}, "SEMIANNUAL"},*/
    };
    return map;
}

using known_tenors_map_t = std::unordered_map<std::string_view, std::pair<tenor_unit_enum, int>>;
static const known_tenors_map_t& KNOWN_TENORS()
{
    static const known_tenors_map_t map = {
        {"annual", {tenor_unit_enum::YEAR, 1}},
        {"semi_annual", {tenor_unit_enum::MONTH, 6}},
        {"every_fourth_month", {tenor_unit_enum::MONTH, 4}},
        {"quarterly", {tenor_unit_enum::MONTH, 3}},
        {"bimonthly", {tenor_unit_enum::MONTH, 2}},
        {"monthly", {tenor_unit_enum::MONTH, 1}},
        {"fourweekly", {tenor_unit_enum::WEEK, 4}},
        {"biweekly", {tenor_unit_enum::WEEK, 2}},
        {"weekly", {tenor_unit_enum::WEEK, 1}},
        {"daily", {tenor_unit_enum::DAY, 1}},
        {"1B", {tenor_unit_enum::BUSINESS_DAY, 1}},
        {"1b", {tenor_unit_enum::BUSINESS_DAY, 1}},
        {"2B", {tenor_unit_enum::BUSINESS_DAY, 2}},
        {"2b", {tenor_unit_enum::BUSINESS_DAY, 2}},
        {"ANNUAL", {tenor_unit_enum::YEAR, 1}},
        {"SEMIANNUAL", {tenor_unit_enum::MONTH, 6}},
        {"EVERY_FOURTH_MONTH", {tenor_unit_enum::MONTH, 4}},
        {"QUARTERLY", {tenor_unit_enum::MONTH, 3}},
        {"BIMONTHLY", {tenor_unit_enum::MONTH, 2}},
        {"MONTHLY", {tenor_unit_enum::MONTH, 1}},
        {"FOURWEEKLY", {tenor_unit_enum::WEEK, 4}},
        {"BIWEEKLY", {tenor_unit_enum::WEEK, 2}},
        {"WEEKLY", {tenor_unit_enum::WEEK, 1}},
        {"DAILY", {tenor_unit_enum::DAY, 1}},
    };
    return map;
}

namespace
{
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

// Implementation of member functions

//-----------------------------------------------------------------------------
tenor::tenor(int n, frequency_enum freq) : n_(n)
{
    auto it = FREQUENCY_TO_TENOR().find(freq);
    if (it != FREQUENCY_TO_TENOR().end())
    {
        unit_ = (tenor_unit_enum)it->second.first;
        n_    = checked_mul(n_, it->second.second, "frequency multiplier");
    }
    else
    {
        unit_ = tenor_unit_enum::INVALID;
        n_    = 0;
    }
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
    case tenor_unit_enum::BUSINESS_DAY:
    case tenor_unit_enum::MONTH:
    case tenor_unit_enum::YEAR:
        // For MONTH and YEAR, we return an approximation
        // MONTH: 30 days per month
        // YEAR: 365 days per year
        // If strict is true, we return std::nullopt for MONTH and YEAR
        if (strict)
        {
            return std::nullopt;
        }
        break;
    default:
        DATETIME_THROW("tenor::days: unsupported tenor unit {}", static_cast<int>(unit_));
    }

    switch (unit_)
    {
    case tenor_unit_enum::BUSINESS_DAY:
        return checked_mul(n_, 7, "business days") / 5;
    case tenor_unit_enum::MONTH:
    {
        auto m = months();
        return m.has_value() ? std::optional<int>(checked_mul(*m, 30, "days in months"))
                             : std::nullopt;
    }
    case tenor_unit_enum::YEAR:
        return checked_mul(n_, 365, "days in years");
    default:
        DATETIME_THROW("tenor::days: unsupported tenor unit {}", static_cast<int>(unit_));
    }
}

//-----------------------------------------------------------------------------
std::string tenor::to_string() const
{
    if (unit_ == tenor_unit_enum::INVALID)
    {
        return "INVALID";
    }
    if (!SPECIAL_CASES().empty())
    {
        auto it = SPECIAL_CASES().find({n_, unit_});
        if (it != SPECIAL_CASES().end())
        {
            return it->second;
        }
    }

    return std::to_string(n_) + UNIT_CHARS[static_cast<int>(unit_)];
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

    if (!KNOWN_TENORS().empty())
    {
        auto it = KNOWN_TENORS().find(t);
        if (it != KNOWN_TENORS().end())
        {
            out.unit_ = it->second.first;
            out.n_    = it->second.second;
            return out;
        }
    }

    char unit = t.back();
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
        DATETIME_THROW_VALUE("Invalid tenor unit '{}'. Valid units are: D, W, M, Y, B", unit);
    }
    return out;
}
}  // namespace datetime
