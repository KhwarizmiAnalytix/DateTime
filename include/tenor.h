// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_H
#define DATETIME_TENOR_H
#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

#include "common/datetime_export.h"
#include "common/datetime_macros.h"
#include "date.h"

namespace datetime
{
enum class DATETIME_EXPOSE frequency_enum : int
{
    INVALID     = -1,
    ANNUAL      = 1,
    SEMIANNUAL  = 2,
    FOURMONTHLY = 3,
    QUARTERLY   = 4,
    BIMONTHLY   = 6,
    MONTHLY     = 12,
    FOURWEEKLY  = 13,
    BIWEEKLY    = 14,
    WEEKLY      = 15,
    DAILY       = 16
};

enum class DATETIME_EXPOSE tenor_unit_enum : int
{
    INVALID      = -1,
    DAY          = 0,
    BUSINESS_DAY = 1,
    WEEK         = 2,
    MONTH        = 3,
    YEAR         = 4
};

/**
 * @brief Represents a time period or duration with a numeric value and unit.
 *
 * The tenor class encapsulates time periods commonly used in financial markets,
 * such as "3M" (3 months), "1Y" (1 year), "2W" (2 weeks), etc. It provides
 * parsing from string representations, conversion between different units,
 * and arithmetic operations on time periods.
 *
 * Tenors are fundamental in financial instruments for specifying maturity
 * periods, payment frequencies, and other time-based parameters.
 *
 * @note Supported units include days (D), weeks (W), months (M), and years (Y).
 *       The class handles both absolute tenors and frequency-based tenors.
 */
class DATETIME_VISIBILITY DATETIME_EXPOSE DATETIME_VALUE(string) tenor
{
public:
    /**
     * @brief Default constructor creating an empty/invalid tenor.
     *
     * Creates a tenor with n=0 and unit=INVALID. Use assignment or
     * other constructors to create a valid tenor.
     */
    tenor() = default;

    /**
     * @brief Constructs a tenor with explicit numeric value and unit.
     *
     * @param n The numeric value (e.g., 3 for "3 months")
     * @param type The unit type (DAY, WEEK, MONTH, YEAR)
     * @note This constructor is excluded from Python wrapping due to
     *       potential ambiguity with other constructors.
     */
    tenor(int n, tenor_unit_enum type) : n_(n), unit_(type) {}

    /**
     * @brief Builds a tenor from a string representation.
     *
     * @param t String representation like "3M", "1Y", "2W", "30D"
     * @return The parsed tenor; empty for "" or "INVALID".
     * @throws std::invalid_argument if the number or unit is invalid
     *
     * @note Supports various formats including "1d", "2w", "3m", "1y"
     *       (case insensitive). Numbers can be multi-digit.
     */
    DATETIME_NODISCARD DATETIME_API static tenor from_string(std::string_view t);

    /**
     * @brief Constructs a tenor from a string representation; same as from_string().
     *
     * @param t String representation like "3M", "1Y", "2W", "30D"
     * @throws std::invalid_argument if the number or unit is invalid
     */
    DATETIME_API tenor(std::string_view t);

    /**
     * @brief Constructs a tenor from a numeric value and frequency enum.
     *
     * @param n The multiplier for the frequency
     * @param freq The frequency type (DAILY, WEEKLY, MONTHLY, etc.)
     * @note Converts frequency enums to appropriate tenor units and values.
     */
    DATETIME_API tenor(int n, frequency_enum freq);

    /**
     * @brief Constructs a tenor from a frequency enum with multiplier 1.
     *
     * @param freq The frequency type (DAILY, WEEKLY, MONTHLY, etc.)
     * @note Equivalent to tenor(1, freq). Useful for standard frequencies.
     */
    explicit tenor(frequency_enum freq) : tenor(1, freq) {}

    /**
     * @brief Checks if this tenor is empty or invalid.
     *
     * @return true if the tenor has an INVALID unit type
     * @note Empty tenors are created by the default constructor or when
     *       string parsing fails. This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR bool empty() const
    {
        return unit_ == tenor_unit_enum::INVALID;
    }

    /**
     * @brief Checks if this tenor represents a month-based time interval.
     *
     * @return true if the unit is MONTH or YEAR
     * @note Month-based intervals require special handling in date arithmetic
     *       due to varying month lengths. This is a constexpr function.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR bool is_month_based_interval() const
    {
        return (unit_ == tenor_unit_enum::MONTH || unit_ == tenor_unit_enum::YEAR);
    }

    /**
     * @brief Converts the tenor to months if possible.
     *
     * @return Optional containing the number of months, or nullopt if not convertible
     * @note Only month-based tenors (MONTH, YEAR) can be converted to months.
     *       Years are converted using 12 months per year.
     */
    DATETIME_API std::optional<int> months() const;

    /**
     * @brief Converts the tenor to days if possible.
     *
     * @param strict If true, only day-based tenors are converted; if false, approximate conversions
     * are allowed
     * @return Optional containing the number of days, or nullopt if not convertible
     * @note Approximate conversions use standard assumptions (7 days/week, 30 days/month, 365
     * days/year).
     */
    DATETIME_API std::optional<int> days(bool strict) const;

    /**
     * @brief Gets the numeric component of the tenor.
     *
     * @return The numeric value (e.g., 3 for "3M")
     * @note This is a constexpr function for compile-time evaluation.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR int n() const { return n_; }

    /**
     * @brief Compares the numeric values of two tenors.
     *
     * @param rhs The tenor to compare with
     * @return Difference between numeric values (this.n - rhs.n)
     * @note This only compares numeric values, not the actual time periods.
     *       Use with caution when tenors have different units.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR int compare(const tenor& rhs) const
    {
        // Widened so extreme values saturate instead of overflowing int.
        const auto difference = static_cast<long long>(n_) - rhs.n_;
        return static_cast<int>(std::clamp<long long>(
            difference, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
    }

    /**
     * @brief Checks if two tenors have the same unit type.
     *
     * @param rhs The tenor to compare with
     * @return true if both tenors have the same unit (DAY, WEEK, MONTH, YEAR)
     * @note This is a constexpr function useful for validating tenor arithmetic.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR bool has_same_units(const tenor& rhs) const
    {
        return unit_ == rhs.unit_;
    }

    /**
     * @brief Gets the unit type of the tenor.
     *
     * @return The tenor_unit_enum value (DAY, WEEK, MONTH, YEAR, or INVALID)
     * @note This is a constexpr function for compile-time evaluation.
     */
    DATETIME_NODISCARD DATETIME_FUNCTION_CONSTEXPR tenor_unit_enum unit() const { return unit_; }

    /**
     * @brief Creates a tenor with negated numeric value.
     *
     * @return A new tenor with the same unit but opposite numeric value
     * @note Useful for representing backward time periods or for arithmetic operations.
     *       For example, -tenor::from_string("3M") represents "3 months ago".
     */
    DATETIME_NODISCARD tenor operator-() const noexcept { return tenor(-n_, unit_); }

    /**
     * @brief Converts the tenor to its string representation.
     *
     * @return String representation like "3M", "1Y", "2W", "30D"
     * @note The output format matches the input format accepted by from_string().
     */
    DATETIME_NODISCARD DATETIME_API std::string to_string() const;

    /**
     * @brief Default equality comparison operator.
     *
     * @param rhs The tenor to compare with
     * @return true if both numeric value and unit are equal
     * @note Compares both n_ and unit_ members for equality.
     */
    DATETIME_NODISCARD constexpr bool operator==(const tenor& rhs) const noexcept
    {
        return n_ == rhs.n_ && unit_ == rhs.unit_;
    }

private:
    int             n_    = 0;                         ///< Numeric component of the tenor
    tenor_unit_enum unit_ = tenor_unit_enum::INVALID;  ///< Unit type of the tenor
};
}  // namespace datetime

namespace std
{
template <> struct hash<datetime::tenor>
{
    std::size_t operator()(const datetime::tenor& t) const noexcept
    {
        std::size_t seed = std::hash<int>()(t.n());
        datetime::hash_combine(seed, static_cast<int>(t.unit()));
        return seed;
    }
};
}  // namespace std

namespace std
{
template <> struct hash<pair<datetime::date, datetime::tenor>>
{
    size_t operator()(const pair<datetime::date, datetime::tenor>& value) const noexcept
    {
        return datetime::hash_pair(value);
    }
};
}  // namespace std
#endif  // DATETIME_TENOR_H
