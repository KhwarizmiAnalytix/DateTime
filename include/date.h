#pragma once

#include <chrono>
#include <compare>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "common/constants.h"
#include "common/datetime_export.h"
#include "common/datetime_macros.h"
#include "common/hash.h"

namespace datetime
{
// Forward declaration — tenor.h includes date.h, so we cannot include it here.
class tenor;
/// "No weekday" marker for rules whose weekday is not set (std::chrono::weekday{8}.ok() is false).
inline constexpr std::chrono::weekday invalid_weekday{8};

/**
 * @brief Calendar date backed by std::chrono::sys_days.
 *
 * A 4-byte, trivially copyable value type holding only a day serial. Civil
 * fields (year/month/day) are derived on demand, never cached, so copies and
 * comparisons stay as cheap as an int. It converts implicitly to and from
 * sys_days and from std::chrono::year_month_day, so chrono algorithms apply
 * directly.
 *
 * The class is the single source of calendar arithmetic for the library:
 *
 * | Consumer                 | Uses                                                  |
 * |--------------------------|-------------------------------------------------------|
 * | business_day_convention  | start/end_of_month, with_day, same_month,             |
 * |                          | nth_weekday, last_weekday, previous/next_or_same      |
 * | day_count_convention     | year/month/day, is_end_of_month, days_in_year,        |
 * |                          | leap_days_between                                     |
 * | calendar                 | weekday, day arithmetic, ordering                     |
 * | tenor                    | add_months, add_years                                 |
 *
 * The default-constructed value is an invalid sentinel. Every member returning
 * a date propagates it; field accessors (year(), month(), …) require a valid
 * date.
 */
class DATETIME_VISIBILITY date
{
public:
    using sys_days = std::chrono::sys_days;
    using days     = std::chrono::days;

    // ------------------------------------------------------------------------
    // Construction
    // ------------------------------------------------------------------------

    /// Invalid (empty) date.
    date() noexcept = default;

    /// Wraps a chrono day point.
    DATETIME_API date(sys_days d) noexcept;  // NOLINT(google-explicit-constructor)

    /**
     * @brief Converts a chrono civil date.
     *
     * A day past the end of the month rolls into the next month (chrono
     * semantics); an invalid year or month yields an invalid date.
     */
    DATETIME_API date(const std::chrono::year_month_day& ymd) noexcept;  // NOLINT(google-explicit-constructor)

    /**
     * @brief Builds a date from integer components, rolling over out-of-range
     * months and days: (2020, 13, 1) is 2021-01-01, (2020, 3, 0) is 2020-02-29.
     */
    DATETIME_API date(int y, int m, int d) noexcept;

    /// Parses a date string; same formats as parse_date().
    DATETIME_NODISCARD DATETIME_API static date from_string(std::string_view str);
    DATETIME_NODISCARD DATETIME_API static date from_string(
        std::string_view str, const date& ref_date);

    // ------------------------------------------------------------------------
    // Observers
    // ------------------------------------------------------------------------

    DATETIME_NODISCARD DATETIME_API bool invalid() const noexcept;

    DATETIME_NODISCARD DATETIME_API sys_days to_sys_days() const noexcept;
    DATETIME_API operator sys_days() const noexcept;  // NOLINT(google-explicit-constructor)

    DATETIME_NODISCARD DATETIME_API std::chrono::year_month_day ymd() const noexcept;

    DATETIME_NODISCARD DATETIME_API int year() const noexcept;

    /// Month of the year, 1 (January) to 12 (December).
    DATETIME_NODISCARD DATETIME_API int month() const noexcept;

    /// Day of the month, 1 to 31.
    DATETIME_NODISCARD DATETIME_API int day() const noexcept;

    DATETIME_NODISCARD DATETIME_API std::chrono::weekday weekday() const noexcept;

    DATETIME_NODISCARD DATETIME_API std::string to_string() const;

    // ------------------------------------------------------------------------
    // Month and year queries
    // ------------------------------------------------------------------------

    /// Number of days in this date's month; February has 28 if @p ignore_leap_years.
    DATETIME_NODISCARD DATETIME_API int days_in_month(bool ignore_leap_years = false) const noexcept;

    /// 366 in a leap year, otherwise 365.
    DATETIME_NODISCARD DATETIME_API int days_in_year() const noexcept;

    DATETIME_NODISCARD DATETIME_API bool is_end_of_month(
        bool ignore_leap_years = false) const noexcept;

    /// True if both dates fall in the same calendar month of the same year.
    DATETIME_NODISCARD DATETIME_API bool same_month(const date& other) const noexcept;

    // ------------------------------------------------------------------------
    // Navigation within the month (invalid dates propagate)
    // ------------------------------------------------------------------------

    DATETIME_NODISCARD DATETIME_API date start_of_month() const noexcept;

    /// Last day of the month; February 28 in leap years too if @p ignore_leap_years.
    DATETIME_NODISCARD DATETIME_API date end_of_month(bool ignore_leap_years = false) const noexcept;

    /**
     * @brief Same year and month with the day replaced by @p day, clamped to
     * [1, days_in_month(ignore_leap_years)].
     *
     * with_day(31) on 2023-02-10 gives 2023-02-28.
     */
    DATETIME_NODISCARD DATETIME_API date with_day(
        int day_of_month, bool ignore_leap_years = false) const noexcept;

    /**
     * @brief The @p n-th @p wd (1-based) of this date's month.
     * @return An invalid date if the month has no such occurrence or n is not in [1, 5].
     */
    DATETIME_NODISCARD DATETIME_API date nth_weekday(int n, std::chrono::weekday wd) const noexcept;

    /// Last @p wd of this date's month.
    DATETIME_NODISCARD DATETIME_API date last_weekday(std::chrono::weekday wd) const noexcept;

    /// Most recent date (including this one) falling on @p wd.
    DATETIME_NODISCARD DATETIME_API date previous_or_same(std::chrono::weekday wd) const noexcept;

    /// Next date (including this one) falling on @p wd.
    DATETIME_NODISCARD DATETIME_API date next_or_same(std::chrono::weekday wd) const noexcept;

    // ------------------------------------------------------------------------
    // Arithmetic
    // ------------------------------------------------------------------------

    /**
     * @brief Adds calendar months, clamping the day to the target month's
     * length: 2024-01-31 + 1 month = 2024-02-29.
     */
    DATETIME_NODISCARD DATETIME_API date add_months(int n) const noexcept;

    /// Adds calendar years with the same clamping as add_months (Feb 29 → Feb 28).
    DATETIME_NODISCARD DATETIME_API date add_years(int n) const noexcept;

    DATETIME_API date& operator+=(days n) noexcept;
    DATETIME_API date& operator-=(days n) noexcept;

    // Templates stay in the header; they forward to the days overloads.
    template <std::integral T>
    date& operator+=(T n) noexcept
    {
        return *this += days{static_cast<int>(n)};
    }
    template <std::integral T>
    date& operator-=(T n) noexcept
    {
        return *this -= days{static_cast<int>(n)};
    }

    DATETIME_API date& operator++() noexcept;
    DATETIME_API date& operator--() noexcept;
    DATETIME_API date  operator++(int) noexcept;
    DATETIME_API date  operator--(int) noexcept;

    DATETIME_NODISCARD DATETIME_API date operator+(days n) const noexcept;
    DATETIME_NODISCARD DATETIME_API date operator-(days n) const noexcept;
    template <std::integral T>
    DATETIME_NODISCARD date operator+(T n) const noexcept
    {
        return *this + days{static_cast<int>(n)};
    }
    template <std::integral T>
    DATETIME_NODISCARD date operator-(T n) const noexcept
    {
        return *this - days{static_cast<int>(n)};
    }

    /// Signed number of days from @p rhs to this date.
    DATETIME_NODISCARD DATETIME_API days operator-(const date& rhs) const noexcept;

    /// Calendar-day, week, month or year tenor (business-day tenors need a calendar).
    DATETIME_NODISCARD DATETIME_API date operator+(const tenor& t) const;
    DATETIME_NODISCARD DATETIME_API date operator-(const tenor& t) const;

    DATETIME_NODISCARD auto operator<=>(const date&) const noexcept = default;
    DATETIME_NODISCARD bool operator==(const date&) const noexcept  = default;

    // ------------------------------------------------------------------------
    // Static calendar facts
    // ------------------------------------------------------------------------

    DATETIME_NODISCARD DATETIME_API static bool is_leap_year(int y) noexcept;

    /// Days in month @p m (1–12) of year @p y; 0 for an out-of-range month.
    DATETIME_NODISCARD DATETIME_API static int days_in_month(int y, int m) noexcept;

    /**
     * @brief Signed count of February 29ths in the half-open interval (from, to].
     *
     * Negative when @p to precedes @p from: leap_days_between(b, a) ==
     * -leap_days_between(a, b). O(1); used by the NL/365 and ACT/365A day
     * counts.
     */
    DATETIME_NODISCARD DATETIME_API static int leap_days_between(
        const date& from, const date& to) noexcept;

    /// True for a strict ISO-8601 date / date-time string with in-range fields.
    DATETIME_NODISCARD DATETIME_API static bool is_date(const std::string& str);

private:
    static constexpr sys_days invalid_days_{days{std::numeric_limits<days::rep>::min()}};

    sys_days days_{invalid_days_};
};

static_assert(sizeof(date) == sizeof(std::chrono::sys_days), "date must stay a bare day serial");
static_assert(std::is_trivially_copyable_v<date>, "date must be trivially copyable");

// ----------------------------------------------------------------------------
// Integer accessors for raw std::chrono::year_month_day values (chrono interop).
// Prefer the date members when holding a date.
// ----------------------------------------------------------------------------

DATETIME_NODISCARD DATETIME_API int year_of(const std::chrono::year_month_day& d) noexcept;
DATETIME_NODISCARD DATETIME_API int month_of(const std::chrono::year_month_day& d) noexcept;
DATETIME_NODISCARD DATETIME_API int day_of(const std::chrono::year_month_day& d) noexcept;

/**
 * @brief Builds a civil date from integer components, rolling over
 * out-of-range months and days (same rules as date(int, int, int)).
 */
DATETIME_NODISCARD DATETIME_API std::chrono::year_month_day make_ymd(int y, int m, int d) noexcept;

/**
 * @brief Parses "MonYY", "MonYYYY", "DDMonYYYY", "YYYY-MM-DD",
 * "YYYY-MM-DDTHH:MM:SS" or "YYYY-MM-DDTHH:MM:SS.mmm" (time is ignored).
 *
 * @param ref_date Supplies the century for the two-digit "MonYY" form.
 * @throws std::runtime_error on malformed input.
 */
DATETIME_NODISCARD DATETIME_API std::chrono::year_month_day parse_date(
    std::string_view str, const date& ref_date = date());

/// Formats with %Y, %m, %d, %b (Jan) and %B (January); other specifiers pass through.
DATETIME_NODISCARD DATETIME_API std::string format_date(const date& d, std::string_view format);

DATETIME_API std::ostream& operator<<(std::ostream& os, const date& dt);

DATETIME_API std::pair<date, date> date_bracket(
    const date& d, const tenor& frequency, int day_of_month);

#ifndef __DATETIME_WRAP__

DATETIME_API void merge_dates(
    const std::vector<date>& array1,
    const std::vector<date>& array2,
    std::vector<date>&       ret);

DATETIME_API void index_subset_dates(
    const std::vector<date>& subset_dates,
    const std::vector<date>& dates,
    std::vector<std::size_t>&    indices);

DATETIME_API void interpolate_from_subset_dates(
    const std::vector<date>& dates,
    const std::vector<date>& subset_dates,
    std::vector<std::size_t>&    indices);

DATETIME_NODISCARD DATETIME_API std::size_t find_index(
    const date& t, std::span<const date> model_dates, bool right) noexcept;

DATETIME_NODISCARD DATETIME_API std::size_t date_offset(
    const date& t, const std::vector<date>& model_dates, bool left = true);

#endif  // __DATETIME_WRAP__

}  // namespace datetime

namespace std
{
template <>
struct DATETIME_VISIBILITY hash<datetime::date>
{
    DATETIME_API std::size_t operator()(const datetime::date& dt) const noexcept;
};

template <>
struct DATETIME_VISIBILITY hash<std::pair<datetime::date, datetime::date>>
{
    DATETIME_API std::size_t operator()(
        const std::pair<datetime::date, datetime::date>& value) const noexcept;
};
}  // namespace std
