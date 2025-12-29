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
#include "common/serialization_macros.h"
#include "date/business_day_convention_enum.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/day_count_convention_enum.h"
#include "date/stub.h"
#include "date/tenor.h"
namespace quarisma
{
class business_day_convention;
class calendar;
class schedule_parameters_builder;
class schedule;

enum class accrual_convention_enum : int
{
    UNADJUSTED                = 0,
    ADJUSTED                  = 1,
    UNADJUSTED_FIRST          = 2,
    UNADJUSTED_LAST           = 3,
    UNADJUSTED_FIRST_AND_LAST = 4,
    INVALID                   = -1
};

enum schedule_dates_enum : int
{
    ADJUSTED_ACCRUAL_DATES = 1,
    PAYMENT_DATES          = 2,
    FORCAST_DATES          = 4,
    DAY_COUNT_FRACTIONS    = 8,
    INVALID                = -1
};

class UTIL_VISIBILITY schedule_parameters
{
public:
    // Default constructor for serialization
    schedule_parameters() = default;

    /*schedule_parameters(const datetime& effective_date) : effective_date_(effective_date) {}

    schedule_parameters(const datetime& effective_date, const datetime& maturity_date)
        : effective_date_(effective_date), maturity_date_(maturity_date)
    {
    }*/

    inline const ptr_const<calendar>& holiday(
        const ptr_const<calendar>& holiday_list) const noexcept
    {
        return holiday_list != nullptr ? holiday_list : holiday_list_;
    }

    inline business_day_convention_enum roll_convention(
        business_day_convention_enum convention) const noexcept
    {
        return convention != business_day_convention_enum::INVALID ? convention
                                                                   : business_day_convention_;
    }

private:
    friend class schedule_parameters_builder;
    friend class schedule;

    datetime                     effective_date_;
    datetime                     maturity_date_;
    tenor                        frequency_;
    business_day_convention_enum business_day_convention_;
    ptr_const<calendar>          holiday_list_;
    day_count_convention_enum    basis_;
    ptr_const<stub>              stub_info_;

    datetime first_roll_date_ = datetime();
    datetime end_roll_date_   = datetime();

    business_day_convention_enum short_tenor_roll_convention_ =
        business_day_convention_enum::INVALID;

    bool                         pay_in_advance_          = false;
    int                          payment_days_adjustment_ = 0;
    business_day_convention_enum payment_roll_convention_ = business_day_convention_enum::INVALID;
    ptr_const<calendar>          payment_holiday_list_    = nullptr;

    int                 fixing_days_adjustment_ = 0;
    ptr_const<calendar> fixing_holiday_list_    = nullptr;

    tenor                        forecast_frequency_;
    business_day_convention_enum forcast_start_roll_convention_ =
        business_day_convention_enum::INVALID;
    business_day_convention_enum forcast_roll_convention_ = business_day_convention_enum::INVALID;
    ptr_const<calendar>          forcast_holiday_list_    = nullptr;

    accrual_convention_enum accrual_convention_ = accrual_convention_enum::ADJUSTED;
    bool                    use_imm_rule_       = false;
    business_day_imm_enum   imm_                = business_day_imm_enum::IMM;
    bool                    use_eom_rule_       = false;
    size_t                  rolling_day_        = 0;
    size_t                  week_of_month_      = 0;
    week_day_enum           day_of_week_        = week_day_enum::INVALID;
    bool                    ignore_leap_years_  = false;

    // Initialize method for serialization
    void initialize() {}

    // Serialization support
    QUARISMA_SERIALIZATION_EXPORT(
        UTIL_API,
        schedule_parameters,
        effective_date_,
        maturity_date_,
        frequency_,
        business_day_convention_,
        holiday_list_,
        basis_,
        stub_info_,
        first_roll_date_,
        end_roll_date_,
        short_tenor_roll_convention_,
        pay_in_advance_,
        payment_days_adjustment_,
        payment_roll_convention_,
        payment_holiday_list_,
        fixing_days_adjustment_,
        fixing_holiday_list_,
        forecast_frequency_,
        forcast_start_roll_convention_,
        forcast_roll_convention_,
        forcast_holiday_list_,
        accrual_convention_,
        use_imm_rule_,
        imm_,
        use_eom_rule_,
        rolling_day_,
        week_of_month_,
        day_of_week_,
        ignore_leap_years_);
};

}  // namespace quarisma