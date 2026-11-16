#pragma once

#include "common/serialization_macros.h"
#include "date/calendar.h"
#include "date/datetime.h"
#include "date/datetime_helper.h"
#include "date/tenor.h"

namespace quarisma
{
/**
 * @brief Top-level interface for date adjustments (i.e. transformations on a date).
 */
class UTIL_VISIBILITY date_adjustment
{
public:
    /**
     * @brief Adjusts the given date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    virtual datetime adjust(const datetime& base_date) const = 0;

    UTIL_API datetime advance(const datetime& d, const tenor& t, bool end_of_month = false) const;

protected:
    date_adjustment(const ptr_const<calendar>& holidays = nullptr) : holidays_(holidays) {};
    ptr_const<calendar> holidays_ = nullptr;
};

/**
 * @brief A collection of zero or more date_adjustments that are applied in sequence to the base date.
 */
class UTIL_VISIBILITY date_adjustment_sequence : public date_adjustment
{
public:
    /**
     * @brief Constructs a sequence of date adjustments.
     *
     * @param adjustments A vector of date_adjustment pointers to apply in sequence.
     */
    UTIL_API explicit date_adjustment_sequence(
        std::vector<ptr_const<date_adjustment>>&& adjustments = {});

    /**
     * @brief Applies the sequence of date adjustments to the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    void                                    initialize() {};
    std::vector<ptr_const<date_adjustment>> adjustments_;
    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_sequence, adjustments);
};

/**
 * @brief Returns the adjusted date based on the business day convention.
 */
class UTIL_VISIBILITY date_adjustment_from_convention : public date_adjustment
{
public:
    UTIL_API date_adjustment_from_convention(
        business_day_convention_type convention = business_day_convention_type::UNADJUSTED,
        const ptr_const<calendar>&   holidays   = nullptr);

    /**
     * @brief Returns the base date unchanged.
     *
     * @param base_date The base date to return.
     * @return The base date unchanged.
     */
    UTIL_API datetime adjust(const datetime& d) const override;

private:
    void validate() const;

    void initialize() {};

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_from_convention, convention, holidays);

    business_day_convention_type convention_ = business_day_convention_type::UNADJUSTED;
};

/**
 * @brief Returns a date that is the nth day of the month of the base date (or throws an exception if n is not valid for that month).
 */
class UTIL_VISIBILITY date_adjustment_roll_day : public date_adjustment
{
public:
    /**
     * @brief Constructs an nth_day_offset adjustment.
     *
     * @param n The nth day of the month to return.
     */
    UTIL_API date_adjustment_roll_day(int roll_day = 0, bool ignore_leap_years = false);

    /**
     * @brief Returns a date that is the nth day of the month of the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    void validate() const;
    void initialize() {};

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_roll_day, roll_day, ignore_leap_years);

    int  roll_day_;
    bool ignore_leap_years_;
};

/**
 * @brief Abstract base class for date_adjustments that attempt to return the date of a specified day of the week (e.g. Monday) relative to the base date.
 */
class UTIL_VISIBILITY date_adjustment_weekday : public date_adjustment
{
public:
    virtual datetime adjust(const datetime& base_date) const = 0;

protected:
    date_adjustment_weekday(week_day_type weekday);
    date_adjustment_weekday()      = default;
    quarisma::week_day_type weekday_ = quarisma::week_day_type::INVALID;
};

/**
 * @brief Attempts to return the date of the nth specified day of the week (e.g. 3rd Wednesday) of the month of the base date.
 */
class UTIL_VISIBILITY date_adjustment_roll_nth_weekday : public date_adjustment_weekday
{
public:
    date_adjustment_roll_nth_weekday() = default;
    /**
     * @brief Constructs an date_adjustment_roll_nth_weekday adjustment.
     *
     * @param n The nth occurrence of the weekday.
     * @param weekday The specified day of the week.
     */
    UTIL_API date_adjustment_roll_nth_weekday(int n, quarisma::week_day_type weekday);

    /**
     * @brief Returns the date of the nth specified day of the week of the month of the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    void validate() const;

    void initialize() {};

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_roll_nth_weekday, weekday, n);

    int n_ = -1;
};

/**
 * @brief Returns the date of the last specified day of the week (e.g. last Wednesday) of the month of the base date.
 */
class UTIL_VISIBILITY date_adjustment_roll_last_week_day : public date_adjustment_weekday
{
public:
    UTIL_API date_adjustment_roll_last_week_day() = default;
    /**
     * @brief Constructs a date_adjustment_roll_last_week_day adjustment.
     *
     * @param weekday The specified day of the week.
     */
    UTIL_API date_adjustment_roll_last_week_day(quarisma::week_day_type weekday);

    /**
     * @brief Returns the date of the last specified day of the week of the month of the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

protected:
    void initialize() {};

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_roll_last_week_day, weekday);
};

/**
 * @brief Returns the date of the specified day of the week that is on or before the base date.
 */
class UTIL_VISIBILITY date_adjustment_roll_before_week_day : public date_adjustment_weekday
{
public:
    UTIL_API date_adjustment_roll_before_week_day() = default;
    /**
     * @brief Constructs an date_adjustment_roll_before_week_day adjustment.
     *
     * @param weekday The specified day of the week.
     */
    UTIL_API date_adjustment_roll_before_week_day(int month_day, quarisma::week_day_type weekday);

    /**
     * @brief Returns the date of the specified day of the week that is on or before the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    void initialize() {};

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_roll_before_week_day, weekday, month_day);

    int month_day_ = -1;
};

/**
 * @brief Returns the date of the specified day of the week that is on or after the base date.
 */
class UTIL_VISIBILITY date_adjustment_roll_after_week_day : public date_adjustment_weekday
{
public:
    UTIL_API date_adjustment_roll_after_week_day() = default;
    /**
     * @brief Constructs an date_adjustment_roll_after_week_day adjustment.
     *
     * @param weekday The specified day of the week.
     */
    UTIL_API date_adjustment_roll_after_week_day(int month_day, quarisma::week_day_type weekday);

    /**
     * @brief Returns the date of the specified day of the week that is on or after the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

private:
    void initialize() {};

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_roll_after_week_day, weekday, month_day);

    int month_day_ = -1;
};

/**
 * @brief Returns the date of the specified day of the week that is in the same week as the base date.
 *
 * @note Weeks are considered to begin on Monday and end the following Sunday.
 */
class UTIL_VISIBILITY date_adjustment_roll_same_week_day : public date_adjustment_weekday
{
public:
    UTIL_API date_adjustment_roll_same_week_day() = default;
    /**
     * @brief Constructs a date_adjustment_roll_same_week_day adjustment.
     *
     * @param weekday The specified day of the week.
     */
    UTIL_API date_adjustment_roll_same_week_day(quarisma::week_day_type weekday);

    /**
     * @brief Returns the date of the specified day of the week that is in the same week as the base date.
     *
     * @param base_date The base date to adjust.
     * @return The adjusted date.
     */
    UTIL_API datetime adjust(const datetime& base_date) const override;

protected:
    void initialize() {};
    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, date_adjustment_roll_same_week_day, weekday);
};

}  // namespace quarisma
