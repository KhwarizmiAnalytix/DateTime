/*
 * Datetime: High-Performance Quantitative Library
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 */

#include "schedule/schedule.h"

#include "business_day_convention/business_day_convention.h"
#include "day_count_fraction.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <variant>

namespace datetime
{
namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::invalid_argument(message);
    }
}

bool valid_date(const date& value)
{
    return !value.invalid() && value.ymd().ok() && date(value.ymd()) == value;
}

struct frequency_step
{
    bool months_;
    int  count_;
};

frequency_step frequency(const tenor& value)
{
    require(value.n() > 0, "Schedule frequency must be positive");
    std::int64_t count  = value.n();
    bool         months = false;
    switch (value.unit())
    {
    case tenor_unit_enum::YEAR:
        count *= 12;
        months = true;
        break;
    case tenor_unit_enum::MONTH:
        months = true;
        break;
    case tenor_unit_enum::WEEK:
        count *= 7;
        break;
    case tenor_unit_enum::DAY:
        break;
    default:
        throw std::invalid_argument("Schedule frequency must use D, W, M or Y");
    }
    require(count <= std::numeric_limits<int>::max(), "Schedule frequency is too large");
    return {months, static_cast<int>(count)};
}

// Return no value when a step overshoots the requested interval. Check the
// target month/day before constructing a date, including near chrono's limits.
std::optional<date> next_date(const date&     anchor,
    const date&                               limit,
    frequency_step                            step,
    std::int64_t                              index,
    int                                       direction,
    const ptr_const<business_day_convention>& convention)
{
    const std::int64_t amount = direction * index * step.count_;
    date               result;
    if (step.months_)
    {
        const auto target =
            static_cast<std::int64_t>(anchor.year()) * 12 + anchor.month() - 1 + amount;
        const auto bound = static_cast<std::int64_t>(limit.year()) * 12 + limit.month() - 1;
        if ((direction > 0 && target > bound) || (direction < 0 && target < bound))
        {
            return std::nullopt;
        }
        require(
            amount >= std::numeric_limits<int>::min() && amount <= std::numeric_limits<int>::max(),
            "Schedule step exceeds the supported range");
        result = anchor.add_months(static_cast<int>(amount));
        if (convention)
        {
            result = convention->adjust(result);
        }
    }
    else
    {
        const auto distance = (limit - anchor).count();
        if ((direction > 0 && amount > distance) || (direction < 0 && amount < distance))
        {
            return std::nullopt;
        }
        result = anchor + date::days{amount};
    }
    if ((direction > 0 && result > limit) || (direction < 0 && result < limit))
    {
        return std::nullopt;
    }
    require(valid_date(result), "Schedule roll produced an out-of-range date");
    return result;
}

std::vector<date> grid(const date&            start,
    const date&                               end,
    frequency_step                            step,
    const ptr_const<business_day_convention>& convention,
    stub_period_type_enum                     stub,
    std::size_t                               max_periods)
{
    const bool backwards =
        stub == stub_period_type_enum::SHORT_INITIAL || stub == stub_period_type_enum::LONG_INITIAL;
    const auto anchor = backwards ? end : start;
    const auto limit  = backwards ? start : end;
    require(!convention || convention->adjust(anchor) == anchor,
        "The regular schedule anchor does not match its roll convention");
    std::vector<date> result{anchor};
    bool              irregular = false;
    for (std::int64_t index = 1;; ++index)
    {
        require(result.size() <= max_periods, "Schedule exceeds max_periods");
        const auto candidate =
            next_date(anchor, limit, step, index, backwards ? -1 : 1, convention);
        if (!candidate)
        {
            require(stub != stub_period_type_enum::NONE,
                "Irregular schedule requires explicit stub terms");
            irregular = true;
            result.push_back(limit);
            break;
        }
        require(backwards ? *candidate < result.back() : *candidate > result.back(),
            "Schedule roll must advance monotonically");
        result.push_back(*candidate);
        if (*candidate == limit)
        {
            break;
        }
    }
    if (irregular && result.size() > 2 &&
        (stub == stub_period_type_enum::LONG_INITIAL || stub == stub_period_type_enum::LONG_FINAL))
    {
        result.erase(result.end() - 2);
    }
    if (backwards)
    {
        std::reverse(result.begin(), result.end());
    }
    return result;
}

date resolve(const adjustable_or_relative_date& d, const std::optional<date>& anchor)
{
    if (const auto* dt = std::get_if<date>(&d))
    {
        return *dt;
    }
    if (!anchor)
    {
        throw std::invalid_argument(
            "anchor_date_ is required when effective_date_ or termination_date_ is a tenor");
    }
    return *anchor + std::get<tenor>(d);
}

void validate_relative_to(pay_relative_to_enum value)
{
    require(value == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE ||
                value == pay_relative_to_enum::CALCULATION_PERIOD_END_DATE,
        "Invalid schedule relative-to value");
}

bool regular_periods(const std::vector<date>& dates, const schedule_parameters& parameters)
{
    auto regular              = parameters;
    regular.stub_period_type_ = stub_period_type_enum::NONE;
    regular.first_regular_period_start_date_.reset();
    regular.last_regular_period_end_date_.reset();
    try
    {
        return schedule::generate_unadjusted_dates(regular) == dates;
    }
    catch (const std::invalid_argument&)
    {
        return false;
    }
}
}  // namespace

std::vector<date> schedule::generate_unadjusted_dates(const schedule_parameters& parameters)
{
    const auto& p                         = parameters;
    const date  unadjusted_effective_date = resolve(p.effective_date_, p.anchor_date_);
    const date  unadjusted_termination_date =
        resolve(p.termination_date_, unadjusted_effective_date);
    require(valid_date(unadjusted_effective_date) && valid_date(unadjusted_termination_date),
        "Schedule requires valid effective and termination dates");
    require(unadjusted_effective_date < unadjusted_termination_date,
        "Effective date must precede termination date");
    require(p.max_periods_ > 0 &&
                p.max_periods_ < static_cast<std::size_t>(std::numeric_limits<int>::max()),
        "Schedule max_periods is out of range");
    require(p.stub_period_type_ == stub_period_type_enum::NONE ||
                p.stub_period_type_ == stub_period_type_enum::SHORT_INITIAL ||
                p.stub_period_type_ == stub_period_type_enum::LONG_INITIAL ||
                p.stub_period_type_ == stub_period_type_enum::SHORT_FINAL ||
                p.stub_period_type_ == stub_period_type_enum::LONG_FINAL,
        "Invalid schedule stub type");
    const auto start = p.first_period_start_date_.value_or(unadjusted_effective_date);
    require(valid_date(start) && start <= unadjusted_effective_date,
        "firstPeriodStartDate must not follow effectiveDate");
    const auto regular_start = p.first_regular_period_start_date_.value_or(start);
    const auto regular_end = p.last_regular_period_end_date_.value_or(unadjusted_termination_date);
    require(valid_date(regular_start) && valid_date(regular_end) && start <= regular_start &&
                regular_start < regular_end && regular_end <= unadjusted_termination_date,
        "Regular schedule boundaries must lie within the accrual range");
    require(!p.first_regular_period_start_date_ || regular_start > start,
        "firstRegularPeriodStartDate must define an initial stub");
    require(!p.last_regular_period_end_date_ || regular_end < unadjusted_termination_date,
        "lastRegularPeriodEndDate must define a final stub");
    const bool explicit_stubs =
        p.first_regular_period_start_date_ || p.last_regular_period_end_date_;
    require(!explicit_stubs || p.stub_period_type_ == stub_period_type_enum::NONE,
        "Choose explicit regular boundaries or stubPeriodType, not both");
    if (!p.calculation_period_frequency_)
    {
        require(!explicit_stubs && p.stub_period_type_ == stub_period_type_enum::NONE &&
                    !p.roll_convention_,
            "Term frequency cannot have regular roll or stub terms");
        return {start, unadjusted_termination_date};
    }
    const auto step  = frequency(*p.calculation_period_frequency_);
    auto       dates = grid(
        regular_start, regular_end, step, p.roll_convention_, p.stub_period_type_, p.max_periods_);
    if (regular_start != start)
    {
        dates.insert(dates.begin(), start);
    }
    if (regular_end != unadjusted_termination_date)
    {
        dates.push_back(unadjusted_termination_date);
    }
    require(dates.size() - 1 <= p.max_periods_, "Schedule exceeds max_periods");
    return dates;
}

schedule::schedule(const schedule_parameters& parameters)
    : unadjusted_dates_(generate_unadjusted_dates(parameters))
{
    const auto& p = parameters;
    require((!p.fx_resets_ && !p.principal_exchanges_) || p.payments_.has_value(),
        "FX resets and principal exchanges require payment dates");
    if (p.fx_resets_)
    {
        validate_relative_to(p.fx_resets_->fixing_relative_to_);
    }

    auto do_adjust = [](const business_day_convention* bdc, const date& d) -> date
    { return bdc ? bdc->adjust(d) : d; };

    const business_day_convention* calculation_bdc = p.calculation_period_dates_adjustments_.get();
    const auto& first_ptr = p.first_period_start_date_ ? p.first_period_start_date_adjustments_
                                                       : p.effective_date_adjustments_;
    const business_day_convention* first_bdc       = first_ptr.get();
    const business_day_convention* termination_bdc = p.termination_date_adjustments_.get();

    adjusted_dates_.reserve(unadjusted_dates_.size());
    for (std::size_t i = 0; i < unadjusted_dates_.size(); ++i)
    {
        const business_day_convention* bdc = calculation_bdc;
        if (i == 0 && first_bdc)
        {
            bdc = first_bdc;
        }
        else if (i == unadjusted_dates_.size() - 1 && termination_bdc)
        {
            bdc = termination_bdc;
        }
        const auto adjusted = do_adjust(bdc, unadjusted_dates_[i]);
        require(
            valid_date(adjusted) && (adjusted_dates_.empty() || adjusted > adjusted_dates_.back()),
            "Adjusted accrual boundaries must remain strictly increasing");
        adjusted_dates_.push_back(adjusted);
    }

    const day_count_fraction* counter = p.day_count_fraction_.get();
    periods_.reserve(unadjusted_dates_.size() - 1);
    for (std::size_t i = 0; i + 1 < unadjusted_dates_.size(); ++i)
    {
        calculation_period period;
        period.unadjusted_start_date_ = unadjusted_dates_[i];
        period.unadjusted_end_date_   = unadjusted_dates_[i + 1];
        period.adjusted_start_date_   = adjusted_dates_[i];
        period.adjusted_end_date_     = adjusted_dates_[i + 1];
        if (counter)
        {
            period.year_fraction_ =
                p.use_adjusted_dates_for_day_count_
                    ? counter->fraction(period.adjusted_start_date_, period.adjusted_end_date_)
                    : counter->fraction(period.unadjusted_start_date_, period.unadjusted_end_date_);
        }
        if (p.resets_)
        {
            const auto& r = *p.resets_;
            validate_relative_to(r.reset_relative_to_);
            const auto base =
                r.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                    ? period.adjusted_start_date_
                    : period.adjusted_end_date_;
            period.reset_date_  = do_adjust(r.reset_dates_adjustments_.get(), base);
            const auto shifted  = r.fixing_dates_ ? r.fixing_dates_->adjust(*period.reset_date_)
                                                  : *period.reset_date_;
            period.fixing_date_ = do_adjust(r.fixing_dates_adjustments_.get(), shifted);
        }
        periods_.push_back(period);
    }
    if (p.payments_)
    {
        const auto& payment = *p.payments_;
        validate_relative_to(payment.pay_relative_to_);
        require(!payment.term_ || !payment.payment_frequency_,
            "Term payment cannot also specify a frequency");
        std::size_t group = payment.term_ ? periods_.size() : 1;
        if (payment.payment_frequency_)
        {
            if (!p.calculation_period_frequency_)
            {
                throw std::invalid_argument("Term accrual cannot have periodic payments");
            }
            const auto accrual = frequency(*p.calculation_period_frequency_);
            const auto pay     = frequency(*payment.payment_frequency_);
            require(pay.months_ == accrual.months_ && pay.count_ % accrual.count_ == 0,
                "Payment frequency must be an integral multiple of the calculation frequency");
            group = static_cast<std::size_t>(pay.count_ / accrual.count_);
            require(group == 1 || regular_periods(unadjusted_dates_, p),
                "Coarser periodic payments require a regular accrual schedule");
        }
        require(
            periods_.size() % group == 0, "Payment frequency leaves an incomplete payment group");
        for (std::size_t first = 0; first < periods_.size(); first += group)
        {
            const auto base =
                payment.pay_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                    ? periods_[first].adjusted_start_date_
                    : periods_[first + group - 1].adjusted_end_date_;
            const auto shifted_base =
                payment.payment_days_offset_ ? payment.payment_days_offset_->adjust(base) : base;
            const auto payment_date =
                do_adjust(payment.payment_dates_adjustments_.get(), shifted_base);
            const auto                 index = payments_.size();
            payment_calculation_period output;
            output.first_period_ = first;
            output.period_count_ = group;
            output.base_date_    = base;
            output.payment_date_ = payment_date;
            if (p.fx_resets_ && !(index == 0 && p.fx_resets_->initial_notional_known_))
            {
                const auto& fx = *p.fx_resets_;
                output.fx_reset_date_ =
                    fx.fixing_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                        ? periods_[first].adjusted_start_date_
                        : periods_[first + group - 1].adjusted_end_date_;
                const auto shifted =
                    do_adjust(fx.fixing_days_offset_.get(), *output.fx_reset_date_);
                output.fx_fixing_date_ = do_adjust(fx.fixing_dates_adjustments_.get(), shifted);
                require(valid_date(*output.fx_fixing_date_), "FX fixing date is out of range");
            }
            payments_.push_back(output);
            for (std::size_t i = first; i < first + group; ++i)
            {
                periods_[i].payment_index_ = index;
            }
        }
    }
    if (p.principal_exchanges_)
    {
        const auto& exchanges = *p.principal_exchanges_;
        // As in Strata, retain both interim principal movements. They reference
        // different FX observations and can only be netted after conversion.
        const bool has_fx = std::any_of(payments_.begin(),
            payments_.end(),
            [](const auto& payment) { return payment.fx_fixing_date_.has_value(); });
        auto add_exchange = [&](principal_exchange_type_enum type, std::size_t index, date when)
        {
            if (type == principal_exchange_type_enum::INTERMEDIATE_RETURN ||
                type == principal_exchange_type_enum::INTERMEDIATE_RESET)
            {
                when = do_adjust(exchanges.intermediate_exchange_days_offset_.get(), when);
                when = do_adjust(exchanges.intermediate_exchange_dates_adjustments_.get(), when);
            }
            require(valid_date(when), "Principal exchange date is out of range");
            principal_exchanges_.push_back(
                principal_exchange{type, index, when, payments_[index].fx_fixing_date_});
        };
        for (std::size_t i = 0; i < payments_.size(); ++i)
        {
            if (i == 0 && exchanges.initial_exchange_)
            {
                add_exchange(principal_exchange_type_enum::INITIAL, i, adjusted_dates_.front());
            }
            else if (i > 0 && has_fx && exchanges.intermediate_exchange_)
            {
                add_exchange(principal_exchange_type_enum::INTERMEDIATE_RESET,
                    i,
                    payments_[i - 1].payment_date_);
            }
            if (i + 1 == payments_.size() && exchanges.final_exchange_)
            {
                add_exchange(principal_exchange_type_enum::FINAL, i, payments_[i].payment_date_);
            }
            else if (i + 1 < payments_.size() && has_fx && exchanges.intermediate_exchange_)
            {
                add_exchange(principal_exchange_type_enum::INTERMEDIATE_RETURN,
                    i,
                    payments_[i].payment_date_);
            }
        }
    }
}
}  // namespace datetime
