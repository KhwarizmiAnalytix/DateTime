// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_CALENDAR_SINGLE_H
#define DATETIME_CALENDAR_CALENDAR_SINGLE_H

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "calendar/calendar.h"
#include "calendar/weekend_enum.h"
#include "common/datetime_export.h"
#include "date.h"

namespace datetime
{
namespace detail
{
struct closed_day_words;  // Lets combined calendars read the closed-day bits.
}
/**
 * @brief A single holiday calendar: a weekend rule plus a list of holidays.
 *
 * Strata's ImmutableHolidayCalendar. Business-day counts and shifts jump whole
 * weeks and binary-search the sorted holidays.
 */
class DATETIME_VISIBILITY calendar_single : public calendar
{
public:
    /**
     * @brief Constructs a calendar with specified weekend type and holiday dates.
     *
     * @param weekend_type Weekend days from `weekend_enum`
     * @param dates A vector of date objects representing holidays or non-business days
     */
    DATETIME_API explicit calendar_single(
        weekend_enum weekend_type = weekend_enum::NONE, const std::vector<date>& dates = {});

    DATETIME_API ~calendar_single() override;

    calendar_single(const calendar_single&)            = default;
    calendar_single& operator=(const calendar_single&) = default;
    calendar_single(calendar_single&&)                 = default;
    calendar_single& operator=(calendar_single&&)      = default;

    /**
     * @brief Adds a specified number of business days to a given date.
     *
     * Same semantics as Strata's HolidayCalendar::shift and QuantLib's
     * Calendar::advance for a nonzero business-day count:
     * - n > 0: step to the next business day strictly after the current date, n times;
     * - n < 0: step to the previous business day strictly before it, |n| times;
     * - n == 0: return @p from unchanged, even if it is not a business day.
     *
     * @p from need not be a business day and is never counted. For example,
     * with a Saturday/Sunday weekend, Saturday + (-1) is the Friday before and
     * Saturday + 1 is the Monday after.
     *
     * @param from The starting date
     * @param number_of_business_days Number of business days to add (can be negative)
     * @return date The resulting date after adding the specified business days
     */
    DATETIME_API date add_business_days(
        const date& from, int number_of_business_days) const override;

    /**
     * @brief Checks if a date is a business day.
     *
     * A date is considered a business day if it's not a holiday (not in the dates list)
     * and not a weekend according to the calendar's weekend_type configuration.
     *
     * @param date The date to check
     * @return true if the date is a business day, false otherwise
     */
    DATETIME_API bool is_business_day(const date& date) const override;

    /**
     * @brief Finds the next business day from a given date.
     *
     * @param date The starting date
     * @return date The next business day (could be the same date if it's already a business day)
     */
    DATETIME_API date next_business_day(const date& date) const override;

    /**
     * @brief Finds the previous business day from a given date.
     *
     * @param date The starting date
     * @return date The previous business day (could be the same date if it's already a business
     * day)
     */
    DATETIME_API date previous_business_day(const date& date) const override;

    /**
     * @brief Counts the number of business days between two dates.
     *
     * Counts business days in the half-open interval [from_date, to_date):
     * from_date is included, to_date is excluded. This matches Strata's
     * HolidayCalendar::daysBetween and QuantLib's businessDaysBetween defaults,
     * and is the count BUS/252 uses.
     *
     * If to_date < from_date the result is the negated count of
     * [to_date, from_date). Strata throws in that case instead.
     *
     * @param from_date The starting date (included)
     * @param to_date The ending date (excluded)
     * @return int The number of business days in [from_date, to_date)
     */
    DATETIME_API int number_of_business_days(
        const date& from_date, const date& to_date) const override;

    /// calendar::business_days, with one lookup per calendar day.
    DATETIME_API std::vector<date> business_days(
        const date& from_date, const date& to_date) const override;

    /**
     * @brief Checks if a date falls on a weekend.
     *
     * Determines if the given date is a weekend day based on the calendar's
     * weekend_type configuration (SATURDAY, SUNDAY, or SATURDAY_SUNDAY).
     *
     * @param date The date to check
     * @return true if the date is a weekend day, false otherwise
     */
    DATETIME_API bool is_weekend(const date& date) const override;

    /**
     * @brief Checks if a year is a leap year.
     *
     * @param year The year to check
     * @return true if the year is a leap year, false otherwise
     */
    DATETIME_API static bool is_leap_year(int year);

    /// True if some weekday is a weekend day.
    DATETIME_API bool has_weekends() const noexcept override;

    /// True if the calendar has at least one holiday.
    DATETIME_API bool has_holidays() const noexcept override;

    /// The weekend the calendar was built with.
    weekend_enum weekend_type() const noexcept { return weekend_type_; }

    /// The holidays, sorted and without duplicates.
    const std::vector<date>& dates() const noexcept { return dates_; }

    DATETIME_NODISCARD static inline constexpr int next_weekend_days(
        std::chrono::weekday day, bool forward_search) noexcept
    {
        const auto index = day.iso_encoding() - 1;
        return forward_search ? forward_weekend_days_[index] : backward_weekend_days_[index];
    }

    DATETIME_NODISCARD static constexpr std::array<int, 5> next_business_days(
        std::chrono::weekday day) noexcept
    {
        constexpr std::array<std::array<int, 5>, 7> by_weekday = {monday_days_,
            tuesday_days_,
            wednesday_days_,
            thursday_days_,
            friday_days_,
            saturday_days_,
            sunday_days_};
        return by_weekday[day.iso_encoding() - 1];
    }

private:
    static inline constexpr std::array<int, 7> forward_weekend_days_  = {5, 4, 3, 2, 1, 0, -1};
    static inline constexpr std::array<int, 7> backward_weekend_days_ = {
        -1, -2, -3, -4, -5, -6, -7};

    static inline constexpr std::array<int, 5> monday_days_    = {0, 1, 2, 3, 4};
    static inline constexpr std::array<int, 5> tuesday_days_   = {0, 1, 2, 3, 6};
    static inline constexpr std::array<int, 5> wednesday_days_ = {0, 1, 2, 5, 6};
    static inline constexpr std::array<int, 5> thursday_days_  = {0, 1, 4, 5, 6};
    static inline constexpr std::array<int, 5> friday_days_    = {0, 3, 4, 5, 6};
    static inline constexpr std::array<int, 5> saturday_days_  = {-1, 2, 3, 4, 5};
    static inline constexpr std::array<int, 5> sunday_days_    = {-2, 1, 2, 3, 4};

    /**
     * @brief Initializes the calendar's internal settings.
     *
     * This function is called by constructors to set up the calendar:
     * - Sorts and deduplicates the holiday dates list
     * - Sets up the use_weekends_ flag
     * - Configures the number of business days per week based on weekend type
     */
    DATETIME_API void initialize();

    /// Whether @p day is a weekend day or a holiday. One bit per day over the span of the
    /// holidays; outside it only the weekend closes a day.
    bool closed(date::sys_days day) const noexcept
    {
        const auto offset = static_cast<std::uint64_t>(
            std::int64_t{day.time_since_epoch().count()} - first_closed_day_);
        if (offset < 64 * closed_days_.size())
        {
            return ((closed_days_[offset / 64] >> (offset % 64)) & 1U) != 0;
        }
        return ((weekend_days_ >> std::chrono::weekday{day}.c_encoding()) & 1U) != 0 ||
               (search_dates_ && is_listed(day));
    }

    /// Whether @p day is in dates_, by binary search.
    DATETIME_API bool is_listed(date::sys_days day) const noexcept;

    /// Builds the bits that closed() reads from dates_ and weekend_type_.
    void index_closed_days();

    /// Weekend days in [@p anchor, @p day), both epoch days; negative if @p day is earlier.
    std::int64_t weekend_days_between(std::int64_t anchor, std::int64_t day) const noexcept;

    /// Days closed by the bits or the weekend in [first_closed_day_, @p day), an epoch day;
    /// negative if @p day is earlier. Holidays of a search_dates_ calendar are not included.
    std::int64_t closed_before(std::int64_t day) const noexcept;

    /// The weekend repeated over 64 days that start on epoch day @p day.
    std::uint64_t weekend_word(std::int64_t day) const noexcept;

    std::vector<date> dates_{};                           ///< List of holiday/non-business dates
    weekend_enum      weekend_type_{weekend_enum::NONE};  ///< Weekend type configuration

    bool          use_weekends_{false};  ///< Flag indicating if weekends should be considered
    unsigned char number_of_business_days_per_week_{
        7};  ///< Number of business days per week (depends on weekend_type)

    std::vector<std::uint64_t> closed_days_;          ///< Empty without holidays
    std::vector<std::uint32_t> closed_before_;        ///< Closed days before each word, then all
    std::int64_t               first_closed_day_{0};  ///< Epoch day of the first bit, 64 aligned
    std::uint64_t              weekend_days_{0};      ///< Bit c_encoding() of each weekend day
    bool search_dates_{false};  ///< The holidays span too many years for one bit per day

    // A copy has its own cache. Invalidate it on assignment, even if the
    // holiday vector reuses storage. Concurrent readers may compute the
    // same value independently and only publish a complete hash.
    struct hash_cache
    {
        hash_cache() = default;
        hash_cache(const hash_cache&) noexcept {}
        hash_cache& operator=(const hash_cache&) noexcept
        {
            value_.store(0, std::memory_order_relaxed);
            return *this;
        }
        std::atomic<std::size_t> value_{0};
    };
    friend class day_count_fraction;
    friend struct detail::closed_day_words;
    mutable hash_cache content_hash_;
};
}  // namespace datetime

#endif  // DATETIME_CALENDAR_CALENDAR_SINGLE_H
