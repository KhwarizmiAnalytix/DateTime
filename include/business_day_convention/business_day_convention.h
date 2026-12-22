// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_H

#include "common/datetime_export.h"
#include "common/datetime_macros.h"
#include "date.h"
#include "tenor/market_tenor.h"
#include "tenor/tenor.h"

#include <string>
#include <string_view>

namespace datetime
{
class calendar;

/**
 * @brief Top-level interface for date adjustments (i.e. transformations on a date).
 *
 * This abstract base class defines the interface for all business day convention
 * implementations. Business day conventions are used to adjust dates according
 * to various financial market rules and practices.
 *
 * The primary purpose is to transform a given date into another date based on
 * specific business rules, such as moving to the next business day, rolling to
 * a specific day of the month, or adjusting based on holiday calendars.
 */
class DATETIME_VISIBILITY business_day_convention
{
public:
    /**
     * @brief Adjusts the given date according to the specific business day convention.
     *
     * This is the core method that must be implemented by all derived classes.
     * Each implementation defines its own logic for how to transform the input date.
     *
     * @param base_date The base date to adjust
     * @return The adjusted date according to the convention's rules
     */
    virtual date adjust(const date& base_date) const = 0;

    /**
     * @brief Advances a date by a given tenor, applying the business day convention.
     *
     * The default implementation:
     * - zero tenor: adjust(d);
     * - calendar-day tenor (D): d + t, with no adjustment;
     * - business-day tenor (BD): t business days on the convention's calendar;
     * - W, M, Y: adjust(d + t).
     *
     * An invalid tenor throws first. A missing @p d is then returned unchanged.
     *
     * It is virtual because some conventions depend on the starting date, not
     * only on the target. business_day_convention_from_convention overrides it
     * for FRN, so that a month or year tenor keeps a last-business-day start
     * on the last business day of the target month (ISDA 2000 §4.11).
     *
     * @param d The starting date
     * @param t The tenor to add (e.g., "1M" for one month, "3D" for three days)
     * @return The advanced and adjusted date
     * @throws std::invalid_argument for an invalid tenor, a missing calendar for a
     *         business-day tenor, or a D, W or long business-day step past years
     *         -32767 to 32767. Debug builds also reject any other start or result
     *         outside that range; release builds do not check them.
     */
    DATETIME_API virtual date roll(const date& d, const tenor& t) const;

    /**
     * @brief Advances a date by a market tenor, applying the business day convention.
     *
     * Market tenors are values only: the convention computes the date.
     * - DURATION: roll(d, t.as_duration()).
     * - IMM (`nIM`) requires IMM, IMMCDS, IMMAUD, IMMCAD or IMMNZD.
     *   The convention applies its own rule to d + n months.
     *
     * Settlement, futures, named-month and policy-meeting tenors need inputs
     * that a convention does not hold (spot lag, product, year or meeting
     * schedule), so they are rejected.
     *
     * @param d The starting date
     * @param t The market tenor, such as `market_tenor("3M")` or `market_tenor("2IM")`
     * @return The advanced and adjusted date
     * @throws std::invalid_argument for an IMM offset with an invalid @p d or a
     *         non-IMM convention, or for a tenor kind other than DURATION or IMM.
     */
    // Excel has no overloading: this overload is DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR.
    DATETIME_API date roll(const date& d, const market_tenor& t) const;

    /**
     * @brief Parses a string description into a business_day_convention.
     *
     * Parses @p str and returns a heap-allocated convention ready to use.
     * Convention names are case-insensitive. Calendar names are case-sensitive.
     *
     * **Named rules** map to business_day_convention_from_convention.
     * A comma introduces a calendar registered with calendar_registry::register_calendar.
     *
     * | String                   | Meaning                                      |
     * |--------------------------|----------------------------------------------|
     * | `FOLLOWING,GBLO`         | FOLLOWING on the GBLO calendar               |
     * | `MODFOLLOWING,GBLO+USNY` | MODIFIED_FOLLOWING, business day in both     |
     * | `FOLLOWING,GBLO~USNY`    | FOLLOWING, business day in either            |
     * | `EOM`                    | Last calendar day of the month               |
     * | `EOM,GBLO`               | Last business day of the month on GBLO       |
     *
     * Only EOM takes an optional calendar. NONE, FIRST_DAY, the IMM
     * rules and parenthesised forms reject a calendar suffix.
     *
     * | FpML string      | Convention              |
     * |------------------|-------------------------|
     * | `NONE`           | UNADJUSTED              |
     * | `NOTAPPLICABLE`  | UNADJUSTED              |
     * | `FOLLOWING`      | FOLLOWING               |
     * | `PRECEDING`      | PRECEDING               |
     * | `MODFOLLOWING`   | MODIFIED_FOLLOWING      |
     * | `MODPRECEDING`   | MODIFIED_PRECEDING      |
     * | `FRN`            | FRN (needs a calendar)  |
     * | `NEAREST_FOLLOWING` | NEAREST_FOLLOWING    |
     * | `NEAREST_PRECEDING` | NEAREST_PRECEDING    |
     *
     * **FpML IMM roll names** (RollConventionEnum) — no calendar name;
     * see business_day_convention_from_convention::adjust for the rules and
     * the registered business-centre calendars they read.
     *
     * | FpML string      | Convention              |
     * |------------------|-------------------------|
     * | `IMM`            | IMM                     |
     * | `IMMAUD`         | IMMAUD                  |
     * | `IMMCAD`         | IMMCAD                  |
     * | `IMMNZD`         | IMMNZD                  |
     *
     * **FpML day and weekday rolls** (RollConventionEnum) — no calendar name:
     *
     * | FpML string      | Convention                                   |
     * |------------------|----------------------------------------------|
     * | `1` … `30`       | roll_day, as `(1)` … `(30)`; use `EOM` for 31 |
     * | `MON` … `SUN`    | the same or next weekday, as `(NEXT_MON)`    |
     *
     * Project-specific extensions (also accepted):
     * `UNADJUSTED`, `MODIFIED_FOLLOWING`, `MODIFIED_FOLLOWING_BI_MONTHLY`,
     * `ModifiedFollowingBiMonthly` (Strata alias; no FpML equivalent), `MODIFIED_PRECEDING`,
     * `NEAREST_FOLLOWING`, `NEAREST_PRECEDING`,
     * `FIRST_DAY`, `FIRST_BUSINESS_DAY`.
     *
     * **Bare forms** — shape of the argument selects the convention:
     *
     * | String         | Convention                              | Example            |
     * |----------------|-----------------------------------------|--------------------|
     * | `(d)`          | roll_day(d, false)                      | `(15)`             |
     * | `(d,true)`     | roll_day(d, ignore_leap_year)           | `(28,true)`        |
     * | `(n,WD)`       | roll_nth_weekday(n, WD)                 | `(3,FRIDAY)`       |
     * | `(WD)`         | roll_weekday same ISO week              | `(FRIDAY)`         |
     * | `(LAST_WD)`    | roll_weekday last in month              | `(LAST_FRIDAY)`    |
     * | `(NEXT_WD)`    | roll_weekday on/after base date         | `(NEXT_FRIDAY)`    |
     * | `(PREVIOUS_WD)`| roll_weekday on/before base date        | `(PREVIOUS_FRIDAY)`|
     * | `(WD>=d)`      | roll_weekday on/after  anchor d         | `(MONDAY>=15)`     |
     * | `(WD>d)`       | roll_weekday strictly after anchor d    | `(MONDAY>15)`      |
     * | `(WD<=d)`      | roll_weekday on/before anchor d         | `(FRIDAY<=15)`     |
     * | `(WD<d)`       | roll_weekday strictly before anchor d   | `(FRIDAY<15)`      |
     *
     * `WD` is any of `SUNDAY`–`SATURDAY` (case-insensitive; `SUN`–`SAT` also work).
     * `LAST_` = last in month; `NEXT_` / `PREVIOUS_` = nearest on/after or on/before
     * the base date; `>=` = on or after anchor; `>` = strictly after anchor;
     * `<=` = on or before anchor; `<` = strictly before anchor.
     *
     * **Union / sequence** — `A & B & …` applies each convention in order:
     * | String                    | Type                               |
     * |---------------------------|------------------------------------|
     * | `(15) & (LAST_FRIDAY)`    | business_day_convention_sequence   |
     *
     * @param str      String describing the convention (see above).
     * @return A `ptr_const<business_day_convention>` owning the new object.
     * @throws std::invalid_argument if @p str cannot be parsed, or a calendar
     *         name is missing, unregistered, or given to a convention that
     *         takes none.
     */
    DATETIME_NODISCARD DATETIME_API static ptr_const<business_day_convention> from_string(
        std::string_view str);

    /**
     * @brief True if adjust() returns every date unchanged: UNADJUSTED, which "NONE" names.
     *
     * A schedule treats an unadjusted roll as no roll.
     */
    DATETIME_NODISCARD DATETIME_API virtual bool is_unadjusted() const noexcept;

    /**
     * @brief Virtual destructor to ensure proper cleanup of derived classes.
     */
    DATETIME_API virtual ~business_day_convention();

    /**
     * @brief The text that from_string() built this convention from; empty for any other.
     *
     * from_string(to_string()) rebuilds the convention, provided the calendars it names
     * are registered. A convention made from its constructors has no text, because a
     * calendar object has no name.
     */
    DATETIME_NODISCARD DATETIME_API const std::string& to_string() const noexcept;

protected:
    /**
     * @brief Protected constructor for derived classes.
     *
     * @param holidays Calendar used for business day calculations (can be null for conventions that
     * don't need it)
     */
    explicit business_day_convention(ptr_const<calendar> holidays = nullptr)
        : holidays_(std::move(holidays))
    {
    }

    /**
     * @brief Calendar used for business day calculations.
     *
     * This calendar defines which days are considered business days and holidays.
     * It is used by the roll() method when dealing with business day tenors.
     */
    ptr_const<calendar> holidays_;

    /// The calendar of @p convention, for derived classes that combine conventions.
    static const ptr_const<calendar>& holidays_of(
        const business_day_convention& convention) noexcept
    {
        return convention.holidays_;
    }

private:
    mutable std::string source_text_;  ///< Set by from_string() on the object it returns.
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_H
