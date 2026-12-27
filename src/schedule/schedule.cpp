// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"
#include "common/datetime_macros.h"
#include "schedule_detail.h"

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "day_count_fraction/day_count_fraction.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <variant>

namespace datetime
{
namespace
{
// The FpML roll (FRN, SFE or TBILL) behind a convention, if it is one. Every
// other convention, including other business_day_convention_from_convention
// values, keeps the anchor-based grid.
const business_day_convention_from_convention* fpml_roll(
    const ptr_const<business_day_convention>& convention)
{
    const auto* roll =
        dynamic_cast<const business_day_convention_from_convention*>(convention.get());
    if (roll == nullptr)
    {
        return nullptr;
    }
    switch (roll->convention())
    {
    case business_day_convention_enum::FRN:
    case business_day_convention_enum::SFE:
    case business_day_convention_enum::TBILL:
        return roll;
    default:
        return nullptr;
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
    DATETIME_CHECK_VALUE(value.n() > 0, "Schedule frequency must be positive");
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
        DATETIME_THROW_VALUE("Schedule frequency must use D, W, M or Y");
    }
    DATETIME_CHECK_VALUE(
        count <= std::numeric_limits<int>::max(), "Schedule frequency is too large");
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
        DATETIME_CHECK_VALUE(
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
        const auto  distance = (limit - anchor).count();
        const auto* special  = fpml_roll(convention);
        const bool  treasury =
            special && special->convention() == business_day_convention_enum::TBILL;
        DATETIME_CHECK_VALUE(
            !treasury || step.count_ % 7 == 0, "TBILL requires a whole-week frequency");
        if ((direction > 0 && amount > distance + (treasury ? 6 : 0)) ||
            (direction < 0 && amount < distance - (treasury ? 6 : 0)))
        {
            return std::nullopt;
        }
        result = treasury
                     ? anchor - date::days{anchor.weekday().iso_encoding() - 1} + date::days{amount}
                     : anchor + date::days{amount};
        if (treasury)
        {
            if ((direction > 0 && result > limit) || (direction < 0 && result < limit - 1))
            {
                return std::nullopt;
            }
            result = special->adjust(result);
        }
    }
    if ((direction > 0 && result > limit) || (direction < 0 && result < limit))
    {
        return std::nullopt;
    }
    DATETIME_CHECK_VALUE(valid_date(result), "Schedule roll produced an out-of-range date");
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
    const auto* special = fpml_roll(convention);
    if (special)
    {
        DATETIME_CHECK_VALUE(special->convention() == business_day_convention_enum::TBILL
                                 ? !step.months_ && step.count_ % 7 == 0
                                 : step.months_,
            "FpML roll convention and frequency are incompatible");
    }
    const auto anchor = backwards ? end : start;
    const auto limit  = backwards ? start : end;
    DATETIME_CHECK_VALUE(!convention || convention->adjust(anchor) == anchor,
        "The regular schedule anchor does not match its roll convention");
    std::vector<date> result{anchor};
    bool              irregular = false;
    for (std::int64_t index = 1;; ++index)
    {
        DATETIME_CHECK_VALUE(result.size() <= max_periods, "Schedule exceeds max_periods");
        auto candidate = next_date(anchor, limit, step, index, backwards ? -1 : 1, convention);
        if (special && special->convention() == business_day_convention_enum::FRN)
        {
            DATETIME_CHECK_VALUE(step.months_, "FRN requires a month-based frequency");
            const auto target = std::int64_t(result.back().year()) * 12 + result.back().month() -
                                1 + (backwards ? -std::int64_t(step.count_) : step.count_);
            const auto bound = std::int64_t(limit.year()) * 12 + limit.month() - 1;
            if (backwards ? target < bound : target > bound)
            {
                candidate.reset();
            }
            else
            {
                const tenor month_step(step.count_, tenor_unit_enum::MONTH);
                const auto  next = backwards ? special->previous(result.back(), month_step)
                                             : special->next(result.back(), month_step);
                DATETIME_CHECK_VALUE(valid_date(next), "FRN roll is out of range");
                candidate = (backwards ? next < limit : next > limit) ? std::nullopt
                                                                      : std::optional<date>(next);
            }
        }
        if (!candidate)
        {
            DATETIME_CHECK_VALUE(stub != stub_period_type_enum::NONE,
                "Irregular schedule requires explicit stub terms");
            irregular = true;
            result.push_back(limit);
            break;
        }
        DATETIME_CHECK_VALUE(backwards ? *candidate < result.back() : *candidate > result.back(),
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

void validate_relative_to(pay_relative_to_enum value)
{
    DATETIME_CHECK_VALUE(value == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE ||
                             value == pay_relative_to_enum::CALCULATION_PERIOD_END_DATE,
        "Invalid schedule relative-to value");
}

/// The adjustment of boundary @p index of @p count: the first and last boundaries take their
/// own rules when stated, and a relative endpoint without one is already adjusted.
const business_day_convention* boundary_adjustment(
    const schedule_parameters& p, std::size_t index, std::size_t count)
{
    const auto& first = p.first_period_start_date_ ? p.first_period_start_date_adjustments_
                                                   : p.effective_date_adjustments_;
    const business_day_convention* bdc = p.calculation_period_dates_adjustments_.get();
    if (index == 0 && !p.first_period_start_date_ && !first &&
        std::holds_alternative<relative_date_convention>(p.effective_date_))
    {
        bdc = nullptr;
    }
    if (index + 1 == count && !p.termination_date_adjustments_ &&
        std::holds_alternative<relative_date_convention>(p.termination_date_))
    {
        bdc = nullptr;
    }
    if (index == 0 && first)
    {
        bdc = first.get();
    }
    else if (index + 1 == count && p.termination_date_adjustments_)
    {
        bdc = p.termination_date_adjustments_.get();
    }
    return bdc;
}

std::vector<date> adjusted_boundaries(
    const schedule_parameters& p, const std::vector<date>& unadjusted)
{
    if (!p.explicit_adjusted_dates_.empty())
    {
        return p.explicit_adjusted_dates_;
    }
    std::vector<date> adjusted;
    adjusted.reserve(unadjusted.size());
    for (std::size_t i = 0; i < unadjusted.size(); ++i)
    {
        const auto* bdc = boundary_adjustment(p, i, unadjusted.size());
        adjusted.push_back(bdc ? bdc->adjust(unadjusted[i]) : unadjusted[i]);
    }
    return adjusted;
}

/// Strata combinePeriodsIfNecessary: of two consecutive boundaries that adjust to one date the
/// earlier is dropped, so a period that adjusts to nothing joins its neighbour. The result
/// states every boundary explicitly; a stated regular boundary that is no longer interior is
/// dropped with it. Terms whose boundaries all adjust to one date are left for the strict check.
schedule_parameters combine_equal_adjusted_dates(const schedule_parameters& parameters)
{
    auto unadjusted = schedule::generate_unadjusted_dates(parameters);
    auto adjusted   = adjusted_boundaries(parameters, unadjusted);
    if (adjusted.size() != unadjusted.size() || adjusted.front() == adjusted.back() ||
        std::adjacent_find(adjusted.begin(), adjusted.end()) == adjusted.end())
    {
        return parameters;
    }
    for (std::size_t i = 0; i + 1 < adjusted.size();)
    {
        if (adjusted[i] == adjusted[i + 1])
        {
            adjusted.erase(adjusted.begin() + static_cast<std::ptrdiff_t>(i));
            unadjusted.erase(unadjusted.begin() + static_cast<std::ptrdiff_t>(i));
        }
        else
        {
            ++i;
        }
    }
    auto       result   = parameters;
    const auto interior = [&](const std::optional<date>& boundary)
    {
        return boundary && *boundary > unadjusted.front() && *boundary < unadjusted.back() &&
               std::find(unadjusted.begin(), unadjusted.end(), *boundary) != unadjusted.end();
    };
    if (!interior(result.first_regular_period_start_date_))
    {
        result.first_regular_period_start_date_.reset();
    }
    if (!interior(result.last_regular_period_end_date_))
    {
        result.last_regular_period_end_date_.reset();
    }
    result.effective_date_   = unadjusted.front();
    result.termination_date_ = unadjusted.back();
    result.first_period_start_date_.reset();
    result.explicit_unadjusted_dates_ = std::move(unadjusted);
    result.explicit_adjusted_dates_   = std::move(adjusted);
    return result;
}

/// The start of every period, then the end of the last one.
std::vector<date> boundaries(const std::vector<calculation_period>& periods,
    date calculation_period::* start,
    date calculation_period::* end)
{
    std::vector<date> result;
    if (periods.empty())
    {
        return result;
    }
    result.reserve(periods.size() + 1);
    for (const auto& period : periods)
    {
        result.push_back(period.*start);
    }
    result.push_back(periods.back().*end);
    return result;
}
}  // namespace

std::vector<date> schedule::generate_unadjusted_dates(const schedule_parameters& parameters)
{
    const auto& p = parameters;
    const auto [unadjusted_effective_date, unadjusted_termination_date] =
        schedule_detail::resolve_endpoints(p);
    DATETIME_CHECK_VALUE(
        valid_date(unadjusted_effective_date) && valid_date(unadjusted_termination_date),
        "Schedule requires valid effective and termination dates");
    DATETIME_CHECK_VALUE(unadjusted_effective_date < unadjusted_termination_date,
        "Effective date must precede termination date");
    DATETIME_CHECK_VALUE(
        p.max_periods_ > 0 &&
            p.max_periods_ < static_cast<std::size_t>(std::numeric_limits<int>::max()),
        "Schedule max_periods is out of range");
    DATETIME_CHECK_VALUE(p.stub_period_type_ == stub_period_type_enum::NONE ||
                             p.stub_period_type_ == stub_period_type_enum::SHORT_INITIAL ||
                             p.stub_period_type_ == stub_period_type_enum::LONG_INITIAL ||
                             p.stub_period_type_ == stub_period_type_enum::SHORT_FINAL ||
                             p.stub_period_type_ == stub_period_type_enum::LONG_FINAL,
        "Invalid schedule stub type");
    const auto start = p.first_period_start_date_.value_or(unadjusted_effective_date);
    DATETIME_CHECK_VALUE(valid_date(start) && start <= unadjusted_effective_date,
        "firstPeriodStartDate must not follow effectiveDate");
    const auto regular_start = p.first_regular_period_start_date_.value_or(start);
    const auto regular_end = p.last_regular_period_end_date_.value_or(unadjusted_termination_date);
    DATETIME_CHECK_VALUE(valid_date(regular_start) && valid_date(regular_end) &&
                             start <= regular_start && regular_start < regular_end &&
                             regular_end <= unadjusted_termination_date,
        "Regular schedule boundaries must lie within the accrual range");
    DATETIME_CHECK_VALUE(!p.first_regular_period_start_date_ || regular_start > start,
        "firstRegularPeriodStartDate must define an initial stub");
    DATETIME_CHECK_VALUE(
        !p.last_regular_period_end_date_ || regular_end < unadjusted_termination_date,
        "lastRegularPeriodEndDate must define a final stub");
    const bool explicit_stubs =
        p.first_regular_period_start_date_ || p.last_regular_period_end_date_;
    DATETIME_CHECK_VALUE(!explicit_stubs || p.stub_period_type_ == stub_period_type_enum::NONE,
        "Choose explicit regular boundaries or stubPeriodType, not both");
    if (!p.explicit_unadjusted_dates_.empty())
    {
        const auto& dates = p.explicit_unadjusted_dates_;
        DATETIME_CHECK_VALUE(dates.size() >= 2 && dates.size() - 1 <= p.max_periods_,
            "Explicit accrual dates exceed the period limit or have no period");
        DATETIME_CHECK_VALUE(dates.front() == start && dates.back() == unadjusted_termination_date,
            "Explicit accrual dates must match schedule endpoints");
        for (std::size_t i = 0; i < dates.size(); ++i)
        {
            DATETIME_CHECK_VALUE(valid_date(dates[i]) && (i == 0 || dates[i] > dates[i - 1]),
                "Explicit accrual dates must be valid and strictly increasing");
        }
        return dates;
    }
    if (!p.calculation_period_frequency_)
    {
        DATETIME_CHECK_VALUE(!explicit_stubs &&
                                 p.stub_period_type_ == stub_period_type_enum::NONE &&
                                 (!p.roll_convention_ || p.roll_convention_->is_unadjusted()),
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
    DATETIME_CHECK_VALUE(dates.size() - 1 <= p.max_periods_, "Schedule exceeds max_periods");
    return dates;
}

schedule schedule::with_rate_periods(std::vector<rate_schedule> rates) &&
{
    DATETIME_CHECK_VALUE(
        rates.size() == periods_.size(), "Expected one rate schedule per coupon period");
    rates_ = std::move(rates);
    return std::move(*this);
}

schedule::schedule(const schedule_parameters& parameters)
    : trade_date_(parameters.trade_date_), value_date_(parameters.value_date_)
{
    std::optional<schedule_parameters> combined;
    if (parameters.combine_equal_adjusted_dates_)
    {
        combined = combine_equal_adjusted_dates(parameters);
    }
    const auto& p          = combined ? *combined : parameters;
    const auto  unadjusted = generate_unadjusted_dates(p);
    DATETIME_CHECK_VALUE((!p.fx_resets_ && !p.principal_exchanges_) || p.payments_.has_value(),
        "FX resets and principal exchanges require payment dates");
    if (p.fx_resets_)
    {
        validate_relative_to(p.fx_resets_->fixing_relative_to_);
    }

    auto do_adjust = [](const business_day_convention* bdc, const date& d) -> date
    { return bdc ? bdc->adjust(d) : d; };

    DATETIME_CHECK_VALUE(p.explicit_adjusted_dates_.empty() ||
                             p.explicit_adjusted_dates_.size() == unadjusted.size(),
        "Explicit adjusted dates must match the unadjusted boundary count");
    const auto adjusted = adjusted_boundaries(p, unadjusted);
    for (std::size_t i = 0; i < adjusted.size(); ++i)
    {
        DATETIME_CHECK_VALUE(valid_date(adjusted[i]) && (i == 0 || adjusted[i] > adjusted[i - 1]),
            "Adjusted accrual boundaries must remain strictly increasing");
    }

    const day_count_fraction* counter = p.day_count_fraction_.get();
    periods_.reserve(unadjusted.size() - 1);
    for (std::size_t i = 0; i + 1 < unadjusted.size(); ++i)
    {
        calculation_period period{};
        period.unadjusted_start_date_ = unadjusted[i];
        period.unadjusted_end_date_   = unadjusted[i + 1];
        period.adjusted_start_date_   = adjusted[i];
        period.adjusted_end_date_     = adjusted[i + 1];
        if (p.calculation_period_frequency_)
        {
            const auto step     = frequency(*p.calculation_period_frequency_);
            const auto forward  = step.months_
                                      ? period.unadjusted_start_date_.add_months(step.count_)
                                      : period.unadjusted_start_date_ + date::days{step.count_};
            const auto backward = step.months_
                                      ? period.unadjusted_end_date_.add_months(-step.count_)
                                      : period.unadjusted_end_date_ - date::days{step.count_};
            const auto matches  = [&](const date& candidate, const date& expected)
            {
                return valid_date(candidate) &&
                       do_adjust(p.roll_convention_.get(), candidate) == expected;
            };
            const bool regular_length = matches(forward, period.unadjusted_end_date_) &&
                                        matches(backward, period.unadjusted_start_date_);
            period.is_stub_ =
                (!matches(forward, period.unadjusted_end_date_) &&
                    !matches(backward, period.unadjusted_start_date_)) ||
                do_adjust(p.roll_convention_.get(), period.unadjusted_start_date_) !=
                    period.unadjusted_start_date_ ||
                do_adjust(p.roll_convention_.get(), period.unadjusted_end_date_) !=
                    period.unadjusted_end_date_ ||
                (i == 0 && p.first_regular_period_start_date_.has_value()) ||
                (i + 2 == unadjusted.size() && p.last_regular_period_end_date_.has_value());
            if (p.stub_by_period_length_ && regular_length)
            {
                period.is_stub_ = false;
            }
        }
        if (counter)
        {
            period.year_fraction_ = schedule_detail::year_fraction(p,
                period,
                i == 0,
                p.use_adjusted_dates_for_day_count_ ? adjusted.back() : unadjusted.back());
        }
        periods_.push_back(period);
    }
    rates_.resize(periods_.size());
    schedule_detail::build_resets(p, periods_);
    if (p.payments_)
    {
        const auto& payment = *p.payments_;
        const auto  groups  = schedule_detail::payment_groups(p, unadjusted, periods_);
        DATETIME_CHECK_VALUE(
            payment.reference_dates_.empty() || payment.reference_dates_.size() == groups.size(),
            "Payment reference dates must contain one date per payment");
        for (const auto& [first, group] : groups)
        {
            date base;
            switch (payment.pay_relative_to_)
            {
            case pay_relative_to_enum::CALCULATION_PERIOD_START_DATE:
                base = periods_[first].adjusted_start_date_;
                break;
            case pay_relative_to_enum::CALCULATION_PERIOD_END_DATE:
                base = periods_[first + group - 1].adjusted_end_date_;
                break;
            case pay_relative_to_enum::RESET_DATE:
                if (payment.reference_dates_.empty())
                {
                    const auto& observations = periods_[first + group - 1].reset_periods_;
                    DATETIME_CHECK_VALUE(
                        !observations.empty(), "Reset-relative payments require reset dates");
                    base = observations.back().reset_date_;
                    break;
                }
                [[fallthrough]];
            case pay_relative_to_enum::VALUATION_DATE:
            case pay_relative_to_enum::LAST_PRICING_DATE:
                DATETIME_CHECK_VALUE(
                    !payment.reference_dates_.empty(), "Payment anchor reference is unresolved");
                base = payment.reference_dates_[payments_.size()];
                break;
            default:
                DATETIME_THROW_VALUE("Invalid payment relative-to value");
            }
            DATETIME_CHECK_VALUE(valid_date(base), "Invalid payment anchor date");
            const auto offset_base =
                payment.payment_calendar_offset_ ? base + *payment.payment_calendar_offset_ : base;
            const auto payment_date = do_adjust(payment.payment_days_offset_.get(), offset_base);
            const auto index        = payments_.size();
            payment_calculation_period output;
            output.first_period_ = first;
            output.period_count_ = group;
            output.payment_date_ = payment_date;
            if (p.fx_resets_ &&
                p.fx_resets_->frequency_ == fx_reset_frequency_enum::PAYMENT_PERIOD &&
                !(index == 0 && p.fx_resets_->initial_notional_known_))
            {
                const auto& fx = *p.fx_resets_;
                const auto  anchor =
                    fx.fixing_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                         ? periods_[first].adjusted_start_date_
                         : periods_[first + group - 1].adjusted_end_date_;
                output.fx_fixing_date_ = do_adjust(fx.fixing_days_offset_.get(), anchor);
                DATETIME_CHECK_VALUE(
                    valid_date(*output.fx_fixing_date_), "FX fixing date is out of range");
            }
            DATETIME_CHECK_VALUE(valid_date(payment_date), "Payment date is out of range");
            payments_.push_back(output);
            for (std::size_t i = first; i < first + group; ++i)
            {
                periods_[i].payment_index_ = index;
            }
        }
    }
    schedule_detail::finish_observations(p, periods_, payments_);
    principal_exchanges_ = schedule_detail::build_principal(p, periods_, payments_);
    compounding_periods_ = schedule_detail::build_compounding(p, periods_, payments_);
}

std::vector<date> schedule::unadjusted_dates() const
{
    return boundaries(periods_,
        &calculation_period::unadjusted_start_date_,
        &calculation_period::unadjusted_end_date_);
}

std::vector<date> schedule::adjusted_dates() const
{
    return boundaries(periods_,
        &calculation_period::adjusted_start_date_,
        &calculation_period::adjusted_end_date_);
}
}  // namespace datetime
