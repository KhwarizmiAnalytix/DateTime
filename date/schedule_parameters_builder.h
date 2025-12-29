/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#pragma once

#include "UtilModule.h"
#include "common/pointer.h"
#include "date/business_day_convention_enum.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/day_count_convention_enum.h"
#include "date/schedule_parameters.h"
#include "date/stub.h"
#include "date/tenor.h"
namespace quarisma
{

class business_day_convention;
class calendar;

/**
 * @brief A generic builder for quarisma::schedule_parameters that provides a fluent interface
 *        for constructing quarisma::schedule_parameters objects with method chaining.
 */
class UTIL_VISIBILITY schedule_parameters_builder
{
public:
    /// @brief Default constructor
    schedule_parameters_builder() : params_(util::make_ptr_mutable<schedule_parameters>()) {}

    // Core schedule dates
    quarisma::schedule_parameters_builder& with_effective_date(const datetime& date)
    {
        params_->effective_date_ = date;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_maturity_date(const datetime& date)
    {
        params_->maturity_date_ = date;
        return *this;
    }

    // Frequency and conventions
    quarisma::schedule_parameters_builder& with_frequency(const frequency_enum& freq)
    {
        params_->frequency_ = tenor(freq);
        return *this;
    }

    quarisma::schedule_parameters_builder& with_frequency(std::string_view freq)
    {
        params_->frequency_ = freq;
        return *this;
    }

    schedule_parameters_builder& with_frequency(const tenor& freq)
    {
        params_->frequency_ = freq;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_business_day_convention(
        business_day_convention_enum convention)
    {
        params_->business_day_convention_ = convention;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_holiday_list(const ptr_const<calendar>& holidays)
    {
        params_->holiday_list_ = holidays;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_day_count_basis(day_count_convention_enum basis)
    {
        params_->basis_ = basis;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_stub_info(const ptr_const<stub>& stub)
    {
        params_->stub_info_ = stub;
        return *this;
    }

    // Roll dates
    quarisma::schedule_parameters_builder& with_first_roll_date(const datetime& date)
    {
        params_->first_roll_date_ = date;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_end_roll_date(const datetime& date)
    {
        params_->end_roll_date_ = date;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_short_tenor_roll_convention(
        business_day_convention_enum convention)
    {
        params_->short_tenor_roll_convention_ = convention;
        return *this;
    }

    // Payment settings
    quarisma::schedule_parameters_builder& with_pay_in_advance(bool advance = true)
    {
        params_->pay_in_advance_ = advance;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_payment_days_adjustment(int days)
    {
        params_->payment_days_adjustment_ = days;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_payment_roll_convention(
        business_day_convention_enum convention)
    {
        params_->payment_roll_convention_ = convention;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_payment_holiday_list(
        const ptr_const<calendar>& holidays)
    {
        params_->payment_holiday_list_ = holidays;
        return *this;
    }

    // Fixing settings
    quarisma::schedule_parameters_builder& with_fixing_days_adjustment(int days)
    {
        params_->fixing_days_adjustment_ = days;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_fixing_holiday_list(
        const ptr_const<calendar>& holidays)
    {
        params_->fixing_holiday_list_ = holidays;
        return *this;
    }

    // Forecast settings
    quarisma::schedule_parameters_builder& with_forecast_frequency(const tenor& freq)
    {
        params_->forecast_frequency_ = freq;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_forecast_start_roll_convention(
        business_day_convention_enum convention)
    {
        params_->forcast_start_roll_convention_ = convention;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_forecast_roll_convention(
        business_day_convention_enum convention)
    {
        params_->forcast_roll_convention_ = convention;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_forecast_holiday_list(
        const ptr_const<calendar>& holidays)
    {
        params_->forcast_holiday_list_ = holidays;
        return *this;
    }

    // Accrual and business day rules
    quarisma::schedule_parameters_builder& with_accrual_convention(accrual_convention_enum convention)
    {
        params_->accrual_convention_ = convention;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_use_imm_rule(bool use_imm = true)
    {
        params_->use_imm_rule_ = use_imm;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_imm_type(business_day_imm_enum imm)
    {
        params_->imm_ = imm;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_use_eom_rule(bool use_eom = true)
    {
        params_->use_eom_rule_ = use_eom;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_rolling_day(size_t day)
    {
        params_->rolling_day_ = day;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_week_of_month(size_t week)
    {
        params_->week_of_month_ = week;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_day_of_week(week_day_enum day)
    {
        params_->day_of_week_ = day;
        return *this;
    }

    quarisma::schedule_parameters_builder& with_ignore_leap_years(bool ignore = true)
    {
        params_->ignore_leap_years_ = ignore;
        return *this;
    }

    // Build methods

    /// @brief Build and return the quarisma::schedule_parameters object by copy
    ptr_const<quarisma::schedule_parameters> build() const { return params_; }

private:
    ptr_mutable<quarisma::schedule_parameters> params_;
};
}  // namespace quarisma