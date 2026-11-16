#pragma once
#include <array>
#include <optional>
#include <string>
#include <string_view>

#include "common/datetime_export.h"
#include "common/datetime_macros.h"
#include "datetime_enums.h"
#include "datetime.h"

namespace datetime
{
class datetime;
enum class frequency_type : int
{
    INVALID = -1, ANNUAL = 0, SEMI_ANNUAL = 1, FOURMONTHLY = 2, QUARTERLY = 3,
    BIMONTHLY = 4, MONTHLY = 5, FOURWEEKLY = 6, BIWEEKLY = 7, WEEKLY = 8, DAILY = 9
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
class DATETIME_VISIBILITY tenor
{
public:
    /**
     * @brief Default constructor creating an empty/invalid tenor.
     *
     * Creates a tenor with n=0 and unit=INVALID. Use assignment or
     * other constructors to create a valid tenor.
     */
    tenor() = default;
    tenor(int n, frequency_type frequency) : tenor(n, convert_frequency(frequency)) {}
    explicit tenor(frequency_type frequency) : tenor(1, frequency) {}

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
     * @brief Constructs a tenor from a string representation.
     *
     * @param t String representation like "3M", "1Y", "2W", "30D"
     * @throws datetime::exception if the string format is invalid
     *
     * @note Supports various formats including "1d", "2w", "3m", "1y"
     *       (case insensitive). Numbers can be multi-digit.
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
     * @brief Assigns a tenor from a string representation.
     *
     * @param t String representation like "3M", "1Y", "2W", "30D"
     * @return Reference to this tenor object
     * @throws datetime::exception if the string format is invalid
     */
    DATETIME_API tenor& operator=(std::string_view t);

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
     * @param strict If true, only day-based tenors are converted; if false, approximate conversions are allowed
     * @return Optional containing the number of days, or nullopt if not convertible
     * @note Approximate conversions use standard assumptions (7 days/week, 30 days/month, 365 days/year).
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
        return n_ - rhs.n_;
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
     *       For example, -tenor("3M") represents "3 months ago".
     */
    DATETIME_NODISCARD tenor operator-() const noexcept { return tenor(-n_, unit_); }

    /**
     * @brief Converts the tenor to its string representation.
     *
     * @return String representation like "3M", "1Y", "2W", "30D"
     * @note The output format matches the input format accepted by the string constructor.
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
    static frequency_enum convert_frequency(frequency_type value)
    {
        constexpr std::array<frequency_enum, 10> values = {
            frequency_enum::ANNUAL, frequency_enum::SEMI_ANNUAL, frequency_enum::FOURMONTHLY,
            frequency_enum::QUARTERLY, frequency_enum::BIMONTHLY, frequency_enum::MONTHLY,
            frequency_enum::FOURWEEKLY, frequency_enum::BIWEEKLY, frequency_enum::WEEKLY,
            frequency_enum::DAILY};
        const int index = static_cast<int>(value);
        return index >= 0 && index < 10 ? values[index] : frequency_enum::INVALID;
    }
    /**
     * @brief Internal helper function to parse string representations.
     *
     * @param t The string to parse
     * @note Sets n_ and unit_ based on the parsed string. Called by constructors
     *       and assignment operators that accept string input.
     */
    void initialize(std::string_view t);

    int             n_    = 0;                         ///< Numeric component of the tenor
    tenor_unit_enum unit_ = tenor_unit_enum::INVALID;  ///< Unit type of the tenor
};
}  // namespace datetime

namespace std
{
template <>
struct hash<datetime::tenor>
{
    std::size_t operator()(const datetime::tenor& t) const noexcept
    {
        std::size_t seed = std::hash<int>()(t.n());
        datetime::datetime::hash_combine(seed, static_cast<int>(t.unit()));
        return seed;
    }
};
}  // namespace std

namespace std
{
template <>
struct hash<pair<datetime::datetime, datetime::tenor>>
{
    size_t operator()(const pair<datetime::datetime, datetime::tenor>& value) const noexcept
    {
        return datetime::datetime::hash_pair(value);
    }
};
}
