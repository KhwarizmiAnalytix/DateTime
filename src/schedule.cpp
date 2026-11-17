#include "common/datetime_macros.h"
/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include "schedule.h"

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_roll_after_week_day.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "business_day_convention/business_day_convention_roll_nth_weekday.h"
#include "calendar.h"
#include "datetime_helper.h"
#include "day_count_convention.h"
#include "stub.h"
#include "datetime.h"

namespace datetime
{
namespace
{
constexpr int cds_roll_day = 20;

// Day-of-month rule that defines each IMM date family.
const business_day_convention& imm_rule(business_day_imm_enum imm)
{
    // 3rd Wednesday (CME/ICE, Montreal)
    static const business_day_convention_roll_nth_weekday third_wednesday(3, std::chrono::Wednesday);
    // 2nd Friday (ASX)
    static const business_day_convention_roll_nth_weekday second_friday(2, std::chrono::Friday);
    // First Wednesday on or after the 9th (NZFE)
    static const business_day_convention_roll_after_week_day wednesday_after_9th(9, std::chrono::Wednesday);
    // 20th of the month (CDS)
    static const business_day_convention_roll_day twentieth(cds_roll_day, false);

    switch (imm)
    {
    case business_day_imm_enum::IMM:
    case business_day_imm_enum::IMM_CAD:
        return third_wednesday;
    case business_day_imm_enum::IMM_AUD:
        return second_friday;
    case business_day_imm_enum::IMM_NZD:
        return wednesday_after_9th;
    case business_day_imm_enum::IMM_CDS:
        return twentieth;
    default:
        DATETIME_THROW("error");
    }
}

// Next IMM date, with roll months every 3 * multiplier months.
// Futures IMM: the IMM date of the first roll month strictly after the month of d.
// CDS: the first CDS roll date strictly after d.
datetime add_tenor(const datetime& d, business_day_imm_enum imm, int multiplier = 1)
{
    const int  months_in_period = 3 * multiplier;
    const auto ymd              = d.ymd();
    const int  month            = month_of(ymd);

    const bool before_cds_roll_in_roll_month = imm == business_day_imm_enum::IMM_CDS &&
                                               month % months_in_period == 0 &&
                                               day_of(ymd) < cds_roll_day;

    const int roll_month = before_cds_roll_in_roll_month
                               ? month
                               : (month / months_in_period + 1) * months_in_period;

    return imm_rule(imm).adjust(datetime(year_of(ymd), roll_month, 1));
}
int number_of_periods(const tenor& frequency, const datetime& from, const datetime& to)
{
    if (frequency.is_month_based_interval())
    {
        const auto to_d   = to.ymd();
        const auto from_d = from.ymd();

        if (frequency.unit() == tenor_unit_enum::MONTH)
        {
            return (12 * (year_of(to_d) - year_of(from_d)) + month_of(to_d) - month_of(from_d)) /
                   frequency.n();
        }

        if (frequency.unit() == tenor_unit_enum::YEAR)
        {
            return (year_of(to_d) - year_of(from_d)) / frequency.n();
        }
    }

    return (to - from).count() / frequency.days(true).value();
}

ptr_unique_const<business_day_convention> business_day_convention_rule(
    bool          use_eom_rule,
    size_t        week_of_month,
    std::chrono::weekday day_of_week,
    size_t        rolling_day,
    bool          ignore_leap_years)
{
    if (use_eom_rule)
    {
        return ::datetime::util::make_ptr_unique_const<business_day_convention_from_convention>(
            business_day_convention_enum::LAST_DAY);
    }
    if (week_of_month > 0 && day_of_week.ok())
    {
        return ::datetime::util::make_ptr_unique_const<business_day_convention_roll_nth_weekday>(
            week_of_month, day_of_week);
    }
    if (rolling_day > 0)
    {
        return ::datetime::util::make_ptr_unique_const<business_day_convention_roll_day>(
            rolling_day, ignore_leap_years);
    }

    return nullptr;
}

void build_payment_dates(
    std::vector<datetime>&         output,
    const std::vector<datetime>&   accrual_dates,
    bool                           pay_in_advance,
    size_t                         payment_days_adjustment,
    const business_day_convention& adjustment,
    bool                           adjust_date)
{
    const size_t shift = pay_in_advance ? 0 : 1;
    output.reserve(accrual_dates.size());

    auto iter = accrual_dates.begin() + shift;
    if (payment_days_adjustment == 0)
    {
        if (!adjust_date)
        {
            for (; iter < accrual_dates.end(); ++iter)
            {
                output.emplace_back(*iter);
            }
        }
        else
        {
            for (; iter < accrual_dates.end(); ++iter)
            {
                output.emplace_back(adjustment.adjust(*iter));
            }
        }
    }
    else
    {
        auto payement_lag = tenor((int)payment_days_adjustment, tenor_unit_enum::BUSINESS_DAY);
        for (; iter < accrual_dates.end(); ++iter)
        {
            output.emplace_back(adjustment.advance(*iter, payement_lag));
        }
    }
}
}  // namespace

schedule::schedule(const ptr_const<schedule_parameters>& parameters, unsigned output_type)
{
    auto rolling_day = parameters->rolling_day_;

    auto use_eom_rule = parameters->use_eom_rule_ || rolling_day == 31;

    const auto& adjustment = business_day_convention_rule(
        use_eom_rule,
        parameters->week_of_month_,
        parameters->day_of_week_,
        rolling_day,
        parameters->ignore_leap_years_);

    auto first_roll_date          = parameters->first_roll_date_;
    auto last_roll_date           = parameters->end_roll_date_;
    auto first_roll_date_adjusted = first_roll_date;
    auto last_roll_date_adjusted  = last_roll_date;

    if (rolling_day != 0)
    {
        if (first_roll_date.invalid() && last_roll_date.invalid())
        {
            const bool start_on_roll = datetime_helper::is_same_day(
                static_cast<int>(parameters->effective_date_.serial()),
                static_cast<int>(rolling_day));

            const bool maturity_on_roll = datetime_helper::is_same_day(
                static_cast<int>(parameters->maturity_date_.serial()),
                static_cast<int>(rolling_day));

            if (start_on_roll != maturity_on_roll)
            {
                if (start_on_roll)
                {
                    first_roll_date = parameters->effective_date_;
                }
                else
                {
                    last_roll_date = parameters->maturity_date_;
                }
            }
        }

        if (!first_roll_date.invalid())
        {
            first_roll_date_adjusted = adjustment->adjust(first_roll_date);
        }
        if (!last_roll_date.invalid())
        {
            last_roll_date_adjusted = adjustment->adjust(last_roll_date);
        }
    }

    if (parameters->use_imm_rule_ && first_roll_date_adjusted.invalid())
    {
        first_roll_date_adjusted = add_tenor(
            parameters->effective_date_ - 1,
            parameters->imm_,
            parameters->frequency_.months().value() / 3);
    }

    auto start =
        first_roll_date_adjusted.invalid() ? parameters->effective_date_ : first_roll_date_adjusted;
    auto end =
        last_roll_date_adjusted.invalid() ? parameters->maturity_date_ : last_roll_date_adjusted;

    int number_of_potential_dates = number_of_periods(parameters->frequency_, start, end);

    const bool is_backward_direction =
        (parameters->stub_info_ != nullptr &&
         parameters->stub_info_->placement() != stub_placement_enum::FRONT) ||
        first_roll_date_adjusted.invalid();

    const auto& stub_min_tenor = parameters->stub_info_ != nullptr
                                     ? parameters->stub_info_->minimum_tenor(parameters->frequency_)
                                     : tenor(0, tenor_unit_enum::DAY);

    if (is_backward_direction)
    {
        auto current =
            datetime_helper::add_tenor(end, parameters->frequency_, -number_of_potential_dates);

        DATETIME_CHECK_DEBUG(
            current >= start,
            "first_roll_date from rolling ",
            current.to_string(),
            " is before the first rolling date ",
            start.to_string());

        if (current > datetime_helper::add_tenor(parameters->effective_date_, stub_min_tenor))
        {
            start = current;
            number_of_potential_dates++;
        }
        else
        {
            start = datetime_helper::add_tenor(
                end, parameters->frequency_, -number_of_potential_dates + 1);
        }
    }
    else
    {
        auto current =
            datetime_helper::add_tenor(start, parameters->frequency_, number_of_potential_dates);

        DATETIME_CHECK_DEBUG(
            current <= end,
            "first_roll_date from rolling ",
            current.to_string(),
            " is before the first rolling date ",
            end.to_string());

        if (current < datetime_helper::add_tenor(parameters->maturity_date_, stub_min_tenor, -1) ||
            current == end)
        {
            number_of_potential_dates++;
            end = current;
        }
        else
        {
            end = datetime_helper::add_tenor(
                start, parameters->frequency_, number_of_potential_dates - 1);
        }
    }

    number_of_potential_dates++;
    accrual_dates_.reserve(number_of_potential_dates);
    accrual_dates_.emplace_back(parameters->effective_date_);

    if (parameters->use_imm_rule_)
    {
        generate_unadjusted_grid(accrual_dates_, start, end, parameters->imm_);
    }
    else
    {
        generate_unadjusted_grid(accrual_dates_, start, end, parameters->frequency_);
        if (adjustment != nullptr)
        {
            for (auto& t : accrual_dates_)
            {
                t = adjustment->adjust(t);
            }
        }
    }

    const auto& adjustment_convention = business_day_convention_from_convention(
        parameters->business_day_convention_, parameters->holiday_list_);

    if (parameters->business_day_convention_ != business_day_convention_enum::UNADJUSTED &&
        parameters->accrual_convention_ != accrual_convention_enum::UNADJUSTED)
    {
        schedule::adjust_grid(
            accrual_dates_, adjustment_convention, parameters->accrual_convention_);
    }

    //payment dates
    if (output_type & static_cast<unsigned>(schedule_dates_enum::PAYMENT_DATES))
    {
        auto first_payment_date = first_roll_date;
        if (!first_roll_date.invalid() && first_roll_date != first_roll_date_adjusted)
        {
            first_payment_date = adjustment_convention.adjust(first_roll_date);
            DATETIME_CHECK_DEBUG(
                std::find(accrual_dates_.begin(), accrual_dates_.end(), first_payment_date) !=
                    accrual_dates_.end(),
                "first_regular_date is not consistent with roll_day and business_day_convention");
        }

        auto last_payment_date = last_roll_date;
        if (!last_roll_date.invalid() && last_roll_date != last_roll_date_adjusted)
        {
            last_payment_date = adjustment_convention.adjust(last_roll_date);
            DATETIME_CHECK_DEBUG(
                std::find(accrual_dates_.begin(), accrual_dates_.end(), last_payment_date) !=
                    accrual_dates_.end(),
                "last_regular_date is not consistent with roll_day and business_day_convention");
        }

        const auto& payment_holiday_list = parameters->holiday(parameters->payment_holiday_list_);

        const auto& payment_roll_convention =
            parameters->roll_convention(parameters->payment_roll_convention_);

        const auto& payment_adjustment_convention =
            business_day_convention_from_convention(payment_roll_convention, payment_holiday_list);

        build_payment_dates(
            payment_dates_,
            accrual_dates_,
            parameters->pay_in_advance_,
            parameters->payment_days_adjustment_,
            payment_adjustment_convention,
            parameters->payment_holiday_list_ != nullptr ||
                payment_roll_convention != parameters->business_day_convention_);
    }
    else
    {
        payment_dates_.assign(accrual_dates_.begin() + 1, accrual_dates_.end());
    }

    //fixme: forecast date need to be treated carfully!!!!!
    //for now we cap the forcast end to maturity
    if (output_type & static_cast<unsigned>(schedule_dates_enum::FORCAST_DATES))
    {  //fixing dates
        const auto& fixing_holiday_list  = parameters->holiday(parameters->fixing_holiday_list_);
        const auto& forcast_holiday_list = parameters->holiday(parameters->forcast_holiday_list_);

        fixing_dates_.reserve(accrual_dates_.size());
        if (parameters->fixing_days_adjustment_ == 0)
        {
            for (auto iter = accrual_dates_.begin(); iter < accrual_dates_.end() - 1; ++iter)
            {
                fixing_dates_.emplace_back(*iter);
            }
        }
        else
        {
            for (auto iter = accrual_dates_.begin(); iter < accrual_dates_.end() - 1; ++iter)
            {
                fixing_dates_.emplace_back(fixing_holiday_list->add_business_days(
                    *iter, -parameters->fixing_days_adjustment_));
            }
        }

        tenor settlment_days(parameters->fixing_days_adjustment_, tenor_unit_enum::BUSINESS_DAY);

        const auto& start_adjustment = business_day_convention_from_convention(
            parameters->roll_convention(parameters->forcast_start_roll_convention_),
            fixing_holiday_list);

        const auto& end_adjustment = business_day_convention_from_convention(
            parameters->roll_convention(parameters->forcast_roll_convention_),
            forcast_holiday_list);

        const auto& forecast_frequency = parameters->forecast_frequency_.empty()
                                             ? parameters->frequency_
                                             : parameters->forecast_frequency_;

        forcast_start_dates_.reserve(fixing_dates_.size());
        forcast_end_dates_.reserve(fixing_dates_.size());
        for (const auto& fixing_date : fixing_dates_)
        {
            const auto& forcast_start = start_adjustment.advance(fixing_date, settlment_days);
            const auto& forcast_end   = end_adjustment.advance(forcast_start, forecast_frequency);

            forcast_start_dates_.emplace_back(forcast_start);
            forcast_end_dates_.emplace_back(forcast_end);
        }
        //fixme: tempoary bug fix
        if (forcast_end_dates_.back() > accrual_dates_.back())
        {
            forcast_end_dates_[forcast_end_dates_.size() - 1] = accrual_dates_.back();
        }
    }

    //day count fractions
    if (output_type & static_cast<unsigned>(schedule_dates_enum::DAY_COUNT_FRACTIONS))
    {
        const auto& convention =
            day_count_convention(parameters->basis_, parameters->holiday_list_);

        auto prev = accrual_dates_.front();
        for (auto iter = accrual_dates_.begin() + 1; iter < accrual_dates_.end(); ++iter)
        {
            const auto& next = *iter;
            dcf_.emplace_back(convention.fraction(prev, next));
            prev = next;
        }
    }
}

//-----------------------------------------------------------------------------
void schedule::generate_unadjusted_grid(
    std::vector<datetime>& output, const datetime& from, const datetime& to, const tenor& period)
{
    DATETIME_CHECK_DEBUG(
        from <= to, "start date ", from.to_string(), " is after end date ", to.to_string());

    // Use anchor-based generation: each date is from + k*period, NOT cumulative stepping.
    // Cumulative stepping loses the original day (e.g. Jan-31 → Feb-29 → Mar-29, not Mar-31).
    output.emplace_back(from);
    for (int k = 1; ; ++k)
    {
        datetime current = datetime_helper::add_tenor(from, period, k);
        if (current >= to) {
            break;
}
        output.emplace_back(current);
    }
    output.emplace_back(to);
}

//-----------------------------------------------------------------------------
void schedule::generate_unadjusted_grid(std::vector<datetime>& output,
    const datetime&                                            from,
    const datetime&                                            to,
    business_day_imm_enum                                      period)
{
    DATETIME_CHECK_DEBUG(
        from < to, "start date ", from.to_string(), " is after end date ", to.to_string());

    auto current = from;

    while (current < to)
    {
        output.emplace_back(current);
        current = add_tenor(current, period);
    }

    output.emplace_back(to);
}

//-----------------------------------------------------------------------------
void schedule::adjust_grid(std::vector<datetime>& output,
    const business_day_convention&                adjustment,
    accrual_convention_enum                       accrual_convention)
{
    DATETIME_CHECK_DEBUG(
        accrual_convention != accrual_convention_enum::UNADJUSTED &&
            accrual_convention != accrual_convention_enum::INVALID,
        "generate_adjusted_grid does not need to be run for unadjusted accrual_convention");

    auto from = output.front();
    auto end  = output.back();

    for (auto& t : output)
    {
        t = adjustment.adjust(t);
    }

    if (accrual_convention == accrual_convention_enum::UNADJUSTED_FIRST ||
        accrual_convention == accrual_convention_enum::UNADJUSTED_FIRST_AND_LAST)
    {
        output.front() = from;
    }

    if (accrual_convention == accrual_convention_enum::UNADJUSTED_LAST ||
        accrual_convention == accrual_convention_enum::UNADJUSTED_FIRST_AND_LAST)
    {
        output.back() = end;
    }
}

//-----------------------------------------------------------------------------
void schedule::generate_payement_grid(std::vector<datetime>& output,
    const std::vector<datetime>&                             adjusted_grid,
    const business_day_convention&                           payement_adjustment,
    const tenor&                                             payment_delay,
    bool                                                     pay_in_advance)
{
    const size_t shift = pay_in_advance ? 0 : 1;
    if (!output.empty())
    {
        output.clear();
    }
    output.reserve(adjusted_grid.size());
    for (auto itr = adjusted_grid.begin() + shift; itr < adjusted_grid.end(); ++itr)
    {
        output.emplace_back(payement_adjustment.advance(*itr, payment_delay));
    }
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(schedule_parameters);
DATETIME_REGISTER_DERIVED_SERIALIZATION(schedule_parameters);

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(schedule);
DATETIME_REGISTER_DERIVED_SERIALIZATION(schedule);
}  // namespace datetime
