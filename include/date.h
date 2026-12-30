// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_DATE_H
#define DATETIME_DATE_H

#include <algorithm>
#include <chrono>
#include <compare>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "common/date_constant.h"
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
 * @brief Calendar day plus a time of day, in whole seconds.
 *
 * Trivially copyable. The day is a std::chrono::sys_days serial; year, month
 * and day are derived from it. The clock is seconds since midnight, and hour,
 * minute and second are derived from that. A date built without a time is
 * midnight. It converts implicitly to and from sys_days (the conversion drops
 * the clock) and from std::chrono::year_month_day.
 *
 * Calendar arithmetic keeps the time of day. operator- counts calendar days
 * and ignores the clock. Ordering and equality include the clock. Day-count
 * fractions and holiday calendars use the calendar day, so a time of day does
 * not change a year fraction or hide a holiday.
 *
 * The class is the single source of calendar arithmetic for the library:
 *
 * | Consumer                 | Uses                                                  |
 * |--------------------------|-------------------------------------------------------|
 * | business_day_convention  | start/end_of_month, with_day, same_month,             |
 * |                          | nth_weekday, last_weekday, previous/next_or_same      |
 * | day_count_fraction       | year/month/day, is_end_of_month, days_in_year,        |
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

    /**
     * @brief Builds a date from an Excel serial in the 1900 date system.
     *
     * Serial 1 is 1900-01-01. The fractional day is rounded to the nearest
     * whole second within that day.
     * @throws std::invalid_argument for non-finite values, values outside
     * [1, 2958466) or the fictitious 1900-02-29 (serials in [60, 61)).
     */
    DATETIME_API explicit date(double serial);

    /// Wraps a chrono day point.
    DATETIME_API date(sys_days d) noexcept;  // NOLINT(google-explicit-constructor)

    /**
     * @brief Converts a chrono civil date.
     *
     * A day past the end of the month rolls into the next month (chrono
     * semantics); an invalid year or month yields an invalid date.
     */
    DATETIME_API date(
        const std::chrono::year_month_day& ymd) noexcept;  // NOLINT(google-explicit-constructor)

    /**
     * @brief Builds a date at midnight from integer components.
     *
     * Out-of-range months and days roll: (2020, 13, 1) is 2021-01-01 and
     * (2020, 3, 0) is 2020-02-29. The date is invalid if the year, after the
     * months roll, or the final day is outside the years -32767 to 32767.
     * Arithmetic on an existing date is not range checked.
     */
    DATETIME_API date(int y, int m, int d) noexcept;

    /**
     * @brief Builds a date from integer components and a time of day.
     *
     * Months, days and clock fields roll, as in the midnight constructor.
     * (2020, 1, 1, 24, 0, 0) is 2020-01-02.
     */
    DATETIME_API date(int y, int m, int d, int hour, int minute, int second) noexcept;

    /// Resolve BMMMYY or EMMMYY to the first or last calendar day in 2000–2099.
    DATETIME_NODISCARD DATETIME_API static date start_fwd(std::string_view label);

    /**
     * @brief Builds a date from "BMMMYY", "EMMMYY", "MonYY", "MonYYYY", "DDMonYYYY", "YYYY-MM-DD"
     * or an ISO date-time "YYYY-MM-DDTHH:MM[:SS][.fraction]".
     *
     * A trailing Z or ±HH:MM offset is accepted and not applied: the clock is
     * the time written in the string. A fractional second is dropped. A clock
     * field outside 00:00:00-23:59:59 is rejected.
     *
     * @param ref_date Supplies the century for the two-digit "MonYY" form.
     * @throws std::invalid_argument on malformed input.
     */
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

    /// Hour of the day, 0 to 23. Midnight when the date was built without a time.
    DATETIME_NODISCARD int hour() const noexcept
    {
        return seconds_ / (date_constant::SECONDS_PER_HOUR);
    }

    /// Minute of the hour, 0 to 59.
    DATETIME_NODISCARD int minute() const noexcept
    {
        return (seconds_ / date_constant::SECONDS_PER_MINUTE) % date_constant::MINUTES_PER_HOUR;
    }

    /// Second of the minute, 0 to 59.
    DATETIME_NODISCARD int second() const noexcept
    {
        return seconds_ % date_constant::SECONDS_PER_MINUTE;
    }

    DATETIME_NODISCARD DATETIME_API std::chrono::weekday weekday() const noexcept;

    /// "YYYY-MM-DD", or "YYYY-MM-DDTHH:MM:SS" when the time is not midnight.
    DATETIME_NODISCARD DATETIME_API std::string to_string() const;

    // ------------------------------------------------------------------------
    // Month and year queries
    // ------------------------------------------------------------------------

    /// Number of days in this date's month; February has 28 if @p ignore_leap_years.
    DATETIME_NODISCARD DATETIME_API int days_in_month(
        bool ignore_leap_years = false) const noexcept;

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
    DATETIME_NODISCARD DATETIME_API date end_of_month(
        bool ignore_leap_years = false) const noexcept;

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
    template <std::integral T> date& operator+=(T n) noexcept
    {
        return *this += days{static_cast<int>(n)};
    }
    template <std::integral T> date& operator-=(T n) noexcept
    {
        return *this -= days{static_cast<int>(n)};
    }

    DATETIME_API date& operator++() noexcept;
    DATETIME_API date& operator--() noexcept;
    DATETIME_API date  operator++(int) noexcept;
    DATETIME_API date  operator--(int) noexcept;

    DATETIME_NODISCARD DATETIME_API date               operator+(days n) const noexcept;
    DATETIME_NODISCARD DATETIME_API date               operator-(days n) const noexcept;
    template <std::integral T> DATETIME_NODISCARD date operator+(T n) const noexcept
    {
        return *this + days{static_cast<int>(n)};
    }
    template <std::integral T> DATETIME_NODISCARD date operator-(T n) const noexcept
    {
        return *this - days{static_cast<int>(n)};
    }

    /// Signed calendar days from @p rhs to this date. The time of day is ignored.
    DATETIME_NODISCARD DATETIME_API days operator-(const date& rhs) const noexcept;

    /**
     * @brief Calendar days, weeks, months or years.
     * Settlement codes and futures contract months are not date offsets.
     *
     * An invalid date is propagated.
     *
     * @throws std::invalid_argument if the tenor is empty or in business days, or the
     *         result is outside std::chrono's year range [-32767, 32767].
     */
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
    /// @p days at this date's time of day.
    date on_day(sys_days days) const noexcept;

    static constexpr sys_days invalid_days_{days{std::numeric_limits<days::rep>::min()}};

    sys_days days_{invalid_days_};
    /// Seconds since midnight, in [0, 86400).
    int seconds_ = 0;
};

inline date::date(sys_days d) noexcept : days_(d) {}

inline date::date(const std::chrono::year_month_day& ymd) noexcept
    : days_(ymd.year().ok() && ymd.month().ok() ? sys_days{ymd} : invalid_days_)
{
}

inline date date::on_day(sys_days days) const noexcept
{
    date result{days};
    result.seconds_ = seconds_;
    return result;
}

inline bool date::invalid() const noexcept
{
    return days_ == invalid_days_;
}

inline date::sys_days date::to_sys_days() const noexcept
{
    return days_;
}

inline date::operator sys_days() const noexcept
{
    return days_;
}

inline std::chrono::year_month_day date::ymd() const noexcept
{
    return std::chrono::year_month_day{days_};
}

inline int date::year() const noexcept
{
    return static_cast<int>(ymd().year());
}

inline int date::month() const noexcept
{
    return static_cast<int>(static_cast<unsigned>(ymd().month()));
}

inline int date::day() const noexcept
{
    return static_cast<int>(static_cast<unsigned>(ymd().day()));
}

inline std::chrono::weekday date::weekday() const noexcept
{
    return std::chrono::weekday{days_};
}

inline bool date::same_month(const date& other) const noexcept
{
    const auto a = ymd();
    const auto b = other.ymd();
    return a.year() == b.year() && a.month() == b.month();
}

inline date date::add_months(int n) const noexcept
{
    if (invalid())
    {
        return *this;
    }
    const auto ymd = this->ymd();
    const auto ym  = ymd.year() / ymd.month() + std::chrono::months{n};
    return on_day(sys_days{ym / std::min(ymd.day(), (ym / std::chrono::last).day())});
}

inline date& date::operator+=(days n) noexcept
{
    if (!invalid())
    {
        days_ += n;
    }
    return *this;
}

inline date& date::operator-=(days n) noexcept
{
    return *this += -n;
}

inline date& date::operator++() noexcept
{
    return *this += days{1};
}

inline date& date::operator--() noexcept
{
    return *this -= days{1};
}

inline date date::operator+(days n) const noexcept
{
    auto tmp = *this;
    return tmp += n;
}

inline date date::operator-(days n) const noexcept
{
    auto tmp = *this;
    return tmp -= n;
}

inline date::days date::operator-(const date& rhs) const noexcept
{
    return days_ - rhs.days_;
}

static_assert(std::is_trivially_copyable_v<date>, "date must be trivially copyable");
static_assert(sizeof(date) >= sizeof(std::chrono::sys_days) + sizeof(int),
    "date stores a day serial and seconds since midnight");

/// Formats with %Y, %m, %d, %b (Jan), %B (January), %H/%h (hour), %S/%s (second)
/// and %mi (minute). %H:%M:%S is rewritten so %M is the minute there.
DATETIME_NODISCARD DATETIME_API std::string format_date(const date& d, std::string_view format);

DATETIME_API std::ostream& operator<<(std::ostream& os, const date& dt);

}  // namespace datetime

namespace std
{
template <> struct DATETIME_VISIBILITY hash<datetime::date>
{
    DATETIME_API std::size_t operator()(const datetime::date& dt) const noexcept;
};

template <> struct DATETIME_VISIBILITY hash<std::pair<datetime::date, datetime::date>>
{
    DATETIME_API std::size_t operator()(
        const std::pair<datetime::date, datetime::date>& value) const noexcept;
};
}  // namespace std
#endif  // DATETIME_DATE_H
