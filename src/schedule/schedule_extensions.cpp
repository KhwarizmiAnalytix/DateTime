// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_from_convention.h"
#include "common/datetime_macros.h"
#include "schedule/schedule.h"
#include "schedule_detail.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <variant>

namespace datetime::schedule_detail
{
namespace
{
bool valid(const date& value)
{
    return !value.invalid() && value.ymd().ok() && date(value.ymd()) == value;
}

date adjust(const ptr_const<business_day_convention>& rule, const date& value)
{
    const auto result = rule ? rule->adjust(value) : value;
    DATETIME_CHECK_VALUE(valid(result), "Schedule adjustment produced an invalid date");
    return result;
}

std::size_t assigned_payment(const calculation_period& period)
{
    if (!period.payment_index_)
    {
        DATETIME_THROW_LOGIC("Calculation period has no assigned payment");
    }
    return *period.payment_index_;
}

std::pair<bool, std::int64_t> frequency(const tenor& value)
{
    DATETIME_CHECK_VALUE(value.n() > 0, "Schedule frequency must be positive");
    switch (value.unit())
    {
    case tenor_unit_enum::YEAR:
        return {true, std::int64_t(value.n()) * 12};
    case tenor_unit_enum::MONTH:
        return {true, value.n()};
    case tenor_unit_enum::WEEK:
        return {false, std::int64_t(value.n()) * 7};
    case tenor_unit_enum::DAY:
        return {false, value.n()};
    default:
        DATETIME_THROW_VALUE("Frequency must use D, W, M or Y");
    }
}

date add_offset(const date& base, const relative_date_offset& offset)
{
    DATETIME_CHECK_VALUE(valid(base), "Relative date anchor is invalid");
    date adjusted;
    if (offset.offset_.unit() == tenor_unit_enum::BUSINESS_DAY)
    {
        DATETIME_CHECK_VALUE(
            offset.calendar_ != nullptr, "Business-day relative dates require a calendar");
        adjusted = adjust(offset.date_adjustments_,
            offset.calendar_->add_business_days(base, offset.offset_.n()));
    }
    else
    {
        adjusted = adjust(offset.date_adjustments_, base + offset.offset_);
    }
    DATETIME_CHECK_VALUE(!offset.adjusted_date_ ||
                             (valid(*offset.adjusted_date_) && *offset.adjusted_date_ == adjusted),
        "Cached relative adjustedDate disagrees with the resolved date");
    return adjust(offset.relative_date_adjustments_, adjusted);
}

class date_resolver
{
public:
    explicit date_resolver(const schedule_parameters& parameters) : parameters_(parameters)
    {
        DATETIME_CHECK_VALUE(!parameters.reference_dates_.contains("effectiveDate") &&
                                 !parameters.reference_dates_.contains("terminationDate"),
            "Reference dates cannot redefine reserved schedule endpoints");
    }

    date resolve(const std::string& root)
    {
        std::vector<std::string> stack{root};
        while (!stack.empty())
        {
            const auto name = stack.back();
            if (values_.contains(name))
            {
                stack.pop_back();
                continue;
            }
            const auto& value = input(name);
            std::string dependency;
            if (const auto* relative = std::get_if<relative_date_offset>(&value))
            {
                DATETIME_CHECK_VALUE(
                    !relative->reference_.empty(), "Relative date reference is missing");
                dependency = relative->reference_;
            }
            else if (std::holds_alternative<tenor>(value) && name == "terminationDate")
            {
                dependency = "effectiveDate";
            }
            if (!dependency.empty() && !values_.contains(dependency))
            {
                DATETIME_CHECK_VALUE(
                    !visiting_.contains(dependency), "Cyclic relative date references");
                visiting_[name] = true;
                stack.push_back(dependency);
                continue;
            }
            date result;
            if (const auto* absolute = std::get_if<date>(&value))
            {
                result = *absolute;
            }
            else if (const auto* relative = std::get_if<relative_date_offset>(&value))
            {
                auto anchor = values_.at(dependency);
                if (dependency == "effectiveDate" || dependency == "terminationDate")
                {
                    const auto& endpoint = input(dependency);
                    const auto& override = dependency == "effectiveDate"
                                               ? parameters_.effective_date_adjustments_
                                               : parameters_.termination_date_adjustments_;
                    if (override)
                    {
                        anchor = adjust(override, anchor);
                    }
                    else if (!std::holds_alternative<relative_date_offset>(endpoint))
                    {
                        anchor = adjust(parameters_.calculation_period_dates_adjustments_, anchor);
                    }
                }
                result = add_offset(anchor, *relative);
            }
            else
            {
                date anchor;
                if (!dependency.empty())
                {
                    anchor = values_.at(dependency);
                }
                else if (parameters_.anchor_date_)
                {
                    anchor = *parameters_.anchor_date_;
                }
                else
                {
                    DATETIME_THROW_VALUE("Relative tenor requires anchor_date_");
                }
                relative_date_offset offset;
                offset.offset_ = std::get<tenor>(value);
                result         = add_offset(anchor, offset);
            }
            DATETIME_CHECK_VALUE(valid(result), "Date reference resolves to an invalid date");
            values_[name] = result;
            visiting_.erase(name);
            stack.pop_back();
        }
        return values_.at(root);
    }

private:
    const adjustable_or_relative_date& input(const std::string& name) const
    {
        if (name == "effectiveDate")
        {
            return parameters_.effective_date_;
        }
        if (name == "terminationDate")
        {
            return parameters_.termination_date_;
        }
        const auto found = parameters_.reference_dates_.find(name);
        DATETIME_CHECK_VALUE(
            found != parameters_.reference_dates_.end(), "Unresolved relative date reference");
        return found->second;
    }

    const schedule_parameters&  parameters_;
    std::map<std::string, date> values_;
    std::map<std::string, bool> visiting_;
};

std::vector<date> subperiod_grid(date  start,
    date                               end,
    const tenor&                       step,
    std::size_t                        limit,
    ptr_const<business_day_convention> roll = nullptr)
{
    schedule_parameters parameters;
    parameters.effective_date_               = start;
    parameters.termination_date_             = end;
    parameters.calculation_period_frequency_ = step;
    parameters.stub_period_type_             = stub_period_type_enum::SHORT_FINAL;
    parameters.max_periods_                  = limit;
    parameters.roll_convention_              = std::move(roll);
    return schedule::generate_unadjusted_dates(parameters);
}
}  // namespace

std::pair<date, date> resolve_endpoints(const schedule_parameters& parameters)
{
    date_resolver resolver(parameters);
    const auto    start = resolver.resolve("effectiveDate");
    return {start, resolver.resolve("terminationDate")};
}

double year_fraction(const schedule_parameters& parameters,
    const calculation_period&                   period,
    bool                                        initial,
    const date&                                 maturity)
{
    if (!parameters.day_count_fraction_)
    {
        return 0.0;
    }
    const auto& counter = *parameters.day_count_fraction_;
    const auto  start   = parameters.use_adjusted_dates_for_day_count_ ? period.adjusted_start_date_
                                                                       : period.unadjusted_start_date_;
    const auto  end     = parameters.use_adjusted_dates_for_day_count_ ? period.adjusted_end_date_
                                                                       : period.unadjusted_end_date_;
    day_count_context context;
    if (parameters.day_count_context_)
    {
        const auto& supplied      = *parameters.day_count_context_;
        context.coupons_per_year_ = supplied.coupons_per_year_;
        context.maturity_date_    = supplied.maturity_date_;
        context.coupon_end_date_  = supplied.coupon_end_date_;
        const auto& grid          = supplied.reference_periods_;
        if (counter.type() == day_count_fraction_enum::ACT_ACT_ICMA && !grid.empty())
        {
            // The first accrual validates the entire grid, including unused tails.
            // Later accruals only need the overlapping nominal periods. Compare
            // civil days just as fraction() does, even for intraday references.
            auto first = grid.begin();
            auto last  = grid.end();
            if (!initial)
            {
                first = std::upper_bound(first,
                    last,
                    start,
                    [](const date& d, const auto& ref)
                    { return d.to_sys_days() < ref.second.to_sys_days(); });
                last  = std::lower_bound(first,
                    last,
                    end,
                    [](const auto& ref, const date& d)
                    { return ref.first.to_sys_days() < d.to_sys_days(); });
                DATETIME_CHECK_VALUE(
                    first != last, "ICMA nominal periods do not cover the accrual");
            }
            context.reference_periods_.assign(first, last);
        }
    }
    context.maturity_date_   = context.maturity_date_.value_or(maturity);
    context.coupon_end_date_ = context.coupon_end_date_.value_or(end);
    if (context.coupons_per_year_ == 0.0 && parameters.calculation_period_frequency_)
    {
        const auto& frequency_value = *parameters.calculation_period_frequency_;
        const auto [months, count]  = frequency(frequency_value);
        context.coupons_per_year_ =
            months ? 12.0 / static_cast<double>(count)
                   : (frequency_value.unit() == tenor_unit_enum::WEEK ? 364.0 : 365.0) /
                         static_cast<double>(count);
    }
    if (counter.type() == day_count_fraction_enum::ACT_ACT_ICMA &&
        context.reference_periods_.empty())
    {
        DATETIME_CHECK_VALUE(parameters.calculation_period_frequency_,
            "ICMA requires a periodic frequency or explicit nominal coupon context");
        if (!period.is_stub_)
        {
            context.reference_periods_.emplace_back(start, end);
        }
        else
        {
            const auto& step = *parameters.calculation_period_frequency_;
            const bool  backwards =
                initial && parameters.stub_period_type_ != stub_period_type_enum::SHORT_FINAL &&
                parameters.stub_period_type_ != stub_period_type_enum::LONG_FINAL;
            const auto anchor =
                backwards ? period.unadjusted_end_date_ : period.unadjusted_start_date_;
            auto current = anchor;
            for (std::size_t index = 1;; ++index)
            {
                DATETIME_CHECK_VALUE(
                    index <= parameters.max_periods_, "ICMA nominal periods exceed max_periods");
                const auto multiple = std::int64_t(step.n()) * static_cast<std::int64_t>(index);
                DATETIME_CHECK_VALUE(multiple <= std::numeric_limits<int>::max(),
                    "ICMA frequency exceeds the supported range");
                relative_date_offset offset;
                offset.offset_ =
                    tenor(static_cast<int>(backwards ? -multiple : multiple), step.unit());
                const auto candidate =
                    adjust(parameters.roll_convention_, add_offset(anchor, offset));
                DATETIME_CHECK_VALUE(backwards ? candidate < current : candidate > current,
                    "ICMA nominal coupon dates must advance");
                const auto nominal_start = backwards ? candidate : current;
                const auto nominal_end   = backwards ? current : candidate;
                context.reference_periods_.emplace_back(
                    parameters.use_adjusted_dates_for_day_count_
                        ? adjust(parameters.calculation_period_dates_adjustments_, nominal_start)
                        : nominal_start,
                    parameters.use_adjusted_dates_for_day_count_
                        ? adjust(parameters.calculation_period_dates_adjustments_, nominal_end)
                        : nominal_end);
                current = candidate;
                if (backwards ? candidate <= period.unadjusted_start_date_
                              : candidate >= period.unadjusted_end_date_)
                {
                    break;
                }
            }
            if (backwards)
            {
                std::reverse(context.reference_periods_.begin(), context.reference_periods_.end());
            }
        }
    }
    return counter.fraction(start, end, context);
}

namespace
{
using groups = std::vector<std::pair<std::size_t, std::size_t>>;

/// The initial and final stub of @p periods, as Strata Schedule.getStubs finds them.
std::pair<bool, bool> stubs(const std::vector<calculation_period>& periods)
{
    return {periods.front().is_stub_, periods.size() > 1 && periods.back().is_stub_};
}

/// Strata Schedule.mergeRegular: stubs keep their own payment; a partial group comes first
/// after an initial stub, else last.
groups merge_regular(const std::vector<calculation_period>& periods, std::size_t size)
{
    const auto [initial, final] = stubs(periods);
    const std::size_t begin     = initial ? 1 : 0;
    const std::size_t end       = periods.size() - (final ? 1 : 0);
    groups            result;
    if (initial)
    {
        result.emplace_back(0, 1);
    }
    const std::size_t odd = (end - begin) % size;
    std::size_t       at  = begin;
    if (initial && odd != 0)
    {
        result.emplace_back(at, odd);
        at += odd;
    }
    for (; at < end; at += size)
    {
        result.emplace_back(at, std::min(size, end - at));
    }
    if (final)
    {
        result.emplace_back(end, 1);
    }
    return result;
}

/// Strata Schedule.merge between stated payment boundaries, which always apply: FpML's
/// firstPaymentDate pays a stub with the first regular accrual even when Strata would not.
groups merge_bounded(const schedule_parameters& parameters,
    const payment_dates&                        payment,
    const std::vector<calculation_period>&      periods,
    std::size_t                                 size)
{
    const bool in_advance =
        payment.pay_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    DATETIME_CHECK_VALUE(in_advance || !payment.first_payment_date_ ||
                             !payment.last_regular_payment_date_ ||
                             *payment.first_payment_date_ < *payment.last_regular_payment_date_,
        "First payment date must precede the last regular payment date");
    if (periods.size() == 1)
    {
        // One accrual is one payment; its boundaries can only be those of the accrual.
        const auto& only = periods.front();
        for (const auto& boundary :
            {payment.first_payment_date_, payment.last_regular_payment_date_})
        {
            DATETIME_CHECK_VALUE(!boundary || *boundary == only.unadjusted_start_date_ ||
                                     *boundary == only.unadjusted_end_date_ ||
                                     *boundary == only.adjusted_start_date_ ||
                                     *boundary == only.adjusted_end_date_,
                "Payment dates must coincide with a calculation boundary");
        }
        return {{0, 1}};
    }
    const auto [initial, final] = stubs(periods);
    std::size_t begin           = initial ? 1 : 0;
    std::size_t end             = periods.size() - (final ? 1 : 0);
    if (payment.first_payment_date_ && in_advance)
    {
        DATETIME_CHECK_VALUE(*payment.first_payment_date_ == periods.front().unadjusted_start_date_,
            "An advance first payment must reference the first calculation start");
    }
    else if (payment.first_payment_date_)
    {
        const auto found = std::find_if(periods.begin(),
            periods.end(),
            [&](const calculation_period& period)
            {
                return period.unadjusted_start_date_ == *payment.first_payment_date_ ||
                       period.adjusted_start_date_ == *payment.first_payment_date_;
            });
        DATETIME_CHECK_VALUE(
            found != periods.end(), "First payment date must coincide with a calculation boundary");
        begin = static_cast<std::size_t>(found - periods.begin());
    }
    if (payment.last_regular_payment_date_)
    {
        auto boundary = *payment.last_regular_payment_date_;
        if (in_advance && payment.payment_frequency_)
        {
            // The last regular payment is made at the start of the period it pays.
            boundary = adjust(parameters.roll_convention_, boundary + *payment.payment_frequency_);
        }
        const auto found = std::find_if(periods.begin(),
            periods.end(),
            [&](const calculation_period& period)
            {
                return period.unadjusted_end_date_ == boundary ||
                       period.adjusted_end_date_ == boundary;
            });
        DATETIME_CHECK_VALUE(found != periods.end(),
            "Last regular payment date must coincide with a calculation boundary");
        end = static_cast<std::size_t>(found - periods.begin()) + 1;
    }
    DATETIME_CHECK_VALUE(begin <= end && (end - begin) % size == 0,
        "Payment boundaries do not enclose whole payment periods");
    groups result;
    if (begin > 0)
    {
        result.emplace_back(0, begin);
    }
    for (auto at = begin; at < end; at += size)
    {
        result.emplace_back(at, size);
    }
    if (end < periods.size())
    {
        result.emplace_back(end, periods.size() - end);
    }
    return result;
}

/// payment_dates::group_calculation_periods_: Strata PaymentSchedule.createSchedule.
groups group_calculation_periods(const schedule_parameters& parameters,
    const payment_dates&                                    payment,
    const std::vector<calculation_period>&                  periods)
{
    const bool bounded = payment.first_payment_date_ || payment.last_regular_payment_date_;
    DATETIME_CHECK_VALUE(!bounded || payment.payment_frequency_.has_value(),
        "Payment boundaries require a payment frequency");
    std::size_t size = 1;
    if (payment.payment_frequency_)
    {
        DATETIME_CHECK_VALUE(parameters.calculation_period_frequency_.has_value(),
            "Term accrual cannot have periodic payments");
        const auto pay     = frequency(*payment.payment_frequency_);
        const auto accrual = frequency(*parameters.calculation_period_frequency_);
        DATETIME_CHECK_VALUE(pay.first == accrual.first && pay.second % accrual.second == 0,
            "Payment frequency must be a multiple of the calculation period frequency");
        size = static_cast<std::size_t>(pay.second / accrual.second);
    }
    return bounded ? merge_bounded(parameters, payment, periods, size)
                   : merge_regular(periods, size);
}
}  // namespace

std::vector<std::pair<std::size_t, std::size_t>> payment_groups(
    const schedule_parameters&             parameters,
    const std::vector<date>&               dates,
    const std::vector<calculation_period>& periods)
{
    if (!parameters.payments_)
    {
        DATETIME_THROW_LOGIC("Payment grouping requires payment terms");
    }
    const auto& payment = *parameters.payments_;
    DATETIME_CHECK_VALUE(
        !payment.term_ || (!payment.payment_frequency_ && !payment.first_payment_date_ &&
                              !payment.last_regular_payment_date_),
        "Term payment cannot specify periodic payment terms");
    std::vector<std::pair<std::size_t, std::size_t>> result;
    if (payment.term_)
    {
        return {{0, dates.size() - 1}};
    }
    if (payment.group_calculation_periods_)
    {
        return group_calculation_periods(parameters, payment, periods);
    }
    if (!payment.payment_frequency_)
    {
        DATETIME_CHECK_VALUE(!payment.first_payment_date_ && !payment.last_regular_payment_date_,
            "Payment stub boundaries require payment_frequency_");
        for (std::size_t i = 0; i + 1 < dates.size(); ++i)
        {
            result.emplace_back(i, 1);
        }
        return result;
    }
    DATETIME_CHECK_VALUE(
        parameters.calculation_period_frequency_, "Term accrual cannot have periodic payments");
    const auto accrual = frequency(*parameters.calculation_period_frequency_);
    const auto pay     = frequency(*payment.payment_frequency_);
    DATETIME_CHECK_VALUE(pay.first == accrual.first && pay.second % accrual.second == 0,
        "Payment frequency must be an integral multiple of the calculation frequency");
    auto grid_parameters                          = parameters;
    grid_parameters.calculation_period_frequency_ = payment.payment_frequency_;
    grid_parameters.explicit_unadjusted_dates_.clear();
    grid_parameters.explicit_adjusted_dates_.clear();
    if (payment.first_payment_date_ || payment.last_regular_payment_date_)
    {
        const bool in_advance =
            payment.pay_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
        if (in_advance && payment.first_payment_date_)
        {
            DATETIME_CHECK_VALUE(*payment.first_payment_date_ == dates.front(),
                "An advance first payment must reference the first calculation start");
            grid_parameters.first_regular_period_start_date_ =
                parameters.first_regular_period_start_date_;
        }
        else
        {
            grid_parameters.first_regular_period_start_date_ = payment.first_payment_date_;
        }
        grid_parameters.last_regular_period_end_date_ = payment.last_regular_payment_date_;
        if (in_advance && payment.last_regular_payment_date_)
        {
            const auto regular_end = adjust(parameters.roll_convention_,
                *payment.last_regular_payment_date_ + *payment.payment_frequency_);
            DATETIME_CHECK_VALUE(regular_end <= dates.back(),
                "Last regular advance payment extends beyond termination");
            grid_parameters.last_regular_period_end_date_ =
                regular_end == dates.back() ? std::nullopt : std::optional<date>(regular_end);
        }
        grid_parameters.stub_period_type_ = stub_period_type_enum::NONE;
    }
    const auto  boundaries = schedule::generate_unadjusted_dates(grid_parameters);
    std::size_t previous   = 0;
    for (std::size_t i = 1; i < boundaries.size(); ++i)
    {
        const auto found = std::lower_bound(dates.begin(), dates.end(), boundaries[i]);
        DATETIME_CHECK_VALUE(found != dates.end() && *found == boundaries[i],
            "Payment boundaries must coincide with calculation boundaries");
        const auto end = static_cast<std::size_t>(found - dates.begin());
        DATETIME_CHECK_VALUE(end > previous, "Payment groups must advance");
        result.emplace_back(previous, end - previous);
        previous = end;
    }
    return result;
}

namespace
{
/// Strata Frequency equality as resets compare it: equal tenors, or month-based tenors of
/// equal length (12M and 1Y).
bool same_frequency(const tenor& left, const tenor& right)
{
    const auto a = frequency(left);
    const auto b = frequency(right);
    return left == right || (a.first && b.first && a.second == b.second);
}

/// reset_dates::per_calculation_period_: Strata SchedulePeriod.subSchedule of each accrual.
void build_resets_per_period(const schedule_parameters& parameters,
    const reset_dates&                                  reset,
    std::vector<calculation_period>&                    periods)
{
    DATETIME_CHECK_VALUE(!reset.term_ && reset.explicit_reset_dates_.empty() &&
                             !reset.weekly_roll_day_ && !reset.weekly_tbill_ &&
                             reset.rate_cut_off_days_offset_ == 0,
        "Per-period resets take no term, explicit, weekly-roll reset dates or rate cut-off");
    const auto& accrual     = parameters.calculation_period_frequency_;
    const bool  month_based = accrual && frequency(*accrual).first;
    const bool  in_advance =
        reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    bool divided = false;
    if (reset.reset_frequency_)
    {
        const bool sub_month = !frequency(*reset.reset_frequency_).first;
        DATETIME_CHECK_VALUE(sub_month || month_based || !accrual,
            "Month-based resets require a month-based calculation period frequency");
        divided = !accrual || !same_frequency(*reset.reset_frequency_, *accrual);
    }
    std::size_t observations = 0;
    for (std::size_t i = 0; i < periods.size(); ++i)
    {
        auto&      period = periods[i];
        const bool stub   = period.is_stub_ && (i == 0 || i + 1 == periods.size());
        std::vector<std::pair<date, date>> intervals;
        if (divided && !stub)
        {
            schedule_parameters sub;
            sub.effective_date_                       = period.unadjusted_start_date_;
            sub.termination_date_                     = period.unadjusted_end_date_;
            sub.calculation_period_frequency_         = reset.reset_frequency_;
            sub.stub_period_type_                     = stub_period_type_enum::SHORT_FINAL;
            sub.calculation_period_dates_adjustments_ = reset.reset_period_dates_adjustments_;
            sub.max_periods_                          = parameters.max_periods_;
            if (month_based && !frequency(*reset.reset_frequency_).first)
            {
                sub.combine_equal_adjusted_dates_ = true;
            }
            else if (accrual)
            {
                sub.roll_convention_ = parameters.roll_convention_;
            }
            const schedule parts(sub);
            for (const auto& part : parts.periods())
            {
                intervals.emplace_back(part.adjusted_start_date_, part.adjusted_end_date_);
            }
        }
        else
        {
            intervals.emplace_back(period.adjusted_start_date_, period.adjusted_end_date_);
        }
        period.reset_periods_.clear();
        period.reset_periods_.reserve(intervals.size());
        for (const auto& [start, end] : intervals)
        {
            DATETIME_CHECK_VALUE(
                ++observations <= parameters.max_periods_, "Reset schedule exceeds max_periods");
            const auto reset_date =
                adjust(reset.reset_dates_adjustments_, in_advance ? start : end);
            auto fixing = adjust(reset.fixing_dates_, reset_date);
            if (i == 0 && period.reset_periods_.empty())
            {
                if (reset.initial_fixing_date_)
                {
                    fixing = *reset.initial_fixing_date_;
                }
                else if (reset.initial_fixing_dates_)
                {
                    fixing = adjust(reset.initial_fixing_dates_, reset_date);
                }
                DATETIME_CHECK_VALUE(valid(fixing), "Initial fixing date is invalid");
            }
            period.reset_periods_.push_back({start, end, reset_date, fixing});
        }
        period.reset_date_  = period.reset_periods_.front().reset_date_;
        period.fixing_date_ = period.reset_periods_.front().fixing_date_;
    }
}
}  // namespace

void build_resets(const schedule_parameters& parameters, std::vector<calculation_period>& periods)
{
    if (!parameters.resets_)
    {
        return;
    }
    const auto& reset = *parameters.resets_;
    DATETIME_CHECK_VALUE(
        reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE ||
            reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_END_DATE,
        "Invalid reset relative-to value");
    DATETIME_CHECK_VALUE(!reset.initial_fixing_date_ || !reset.initial_fixing_dates_,
        "Choose a resolved initial fixing or an initial fixing rule");
    if (reset.per_calculation_period_)
    {
        build_resets_per_period(parameters, reset, periods);
        return;
    }
    DATETIME_CHECK_VALUE(
        !reset.term_ || (!reset.reset_frequency_ && reset.explicit_reset_dates_.empty()),
        "Term resets cannot specify periodic resets");
    DATETIME_CHECK_VALUE(reset.rate_cut_off_days_offset_ <= 0,
        "Rate cut-off must be a negative business-day offset");
    DATETIME_CHECK_VALUE(
        reset.rate_cut_off_days_offset_ == 0 || (reset.reset_calendar_ && parameters.payments_),
        "Rate cut-off requires a calendar and payment groups");
    if (reset.weekly_roll_day_)
    {
        DATETIME_CHECK_VALUE(*reset.weekly_roll_day_ >= 1 && *reset.weekly_roll_day_ <= 7 &&
                                 reset.reset_frequency_ &&
                                 reset.reset_frequency_->unit() == tenor_unit_enum::WEEK,
            "Weekly roll requires a weekly frequency and an ISO weekday 1..7");
    }
    DATETIME_CHECK_VALUE(
        !reset.weekly_tbill_ ||
            (reset.reset_calendar_ && reset.reset_frequency_ &&
                reset.reset_frequency_->unit() == tenor_unit_enum::WEEK && !reset.weekly_roll_day_),
        "TBILL weekly resets require a weekly frequency and calendar, without another weekly roll");
    if (reset.reset_frequency_)
    {
        (void)frequency(*reset.reset_frequency_);
        DATETIME_CHECK_VALUE(reset.reset_frequency_->unit() != tenor_unit_enum::WEEK ||
                                 reset.weekly_roll_day_ || reset.weekly_tbill_ ||
                                 !reset.explicit_reset_dates_.empty(),
            "Weekly resets require weeklyRollConvention or resolved reset dates");
        DATETIME_CHECK_VALUE(
            reset.reset_frequency_->unit() != tenor_unit_enum::DAY || reset.reset_calendar_,
            "Daily resets require a business-day calendar");
        DATETIME_CHECK_VALUE(
            reset.reset_frequency_->unit() != tenor_unit_enum::DAY ||
                reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE,
            "Daily reset frequency does not allow resetRelativeTo end");
    }
    for (std::size_t i = 0; i < reset.explicit_reset_dates_.size(); ++i)
    {
        DATETIME_CHECK_VALUE(
            valid(reset.explicit_reset_dates_[i]) &&
                (i == 0 || reset.explicit_reset_dates_[i] > reset.explicit_reset_dates_[i - 1]),
            "Explicit reset dates must be valid and strictly increasing");
    }
    if (!reset.explicit_reset_dates_.empty())
    {
        const bool in_advance =
            reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
        DATETIME_CHECK_VALUE(
            in_advance ? reset.explicit_reset_dates_.front() <= periods.front().adjusted_start_date_
                       : reset.explicit_reset_dates_.back() >= periods.back().adjusted_end_date_,
            "Explicit reset dates must cover the requested accrual range");
    }
    auto observation_dates = reset.explicit_reset_dates_;
    if (observation_dates.empty() && reset.reset_frequency_ &&
        (reset.reset_frequency_->unit() == tenor_unit_enum::DAY ||
            reset.reset_frequency_->unit() == tenor_unit_enum::WEEK))
    {
        const auto  start = periods.front().adjusted_start_date_;
        const auto  end   = periods.back().adjusted_end_date_;
        const auto& step  = *reset.reset_frequency_;
        date        current;
        if (step.unit() == tenor_unit_enum::DAY)
        {
            current = reset.reset_calendar_->previous_business_day(start);
        }
        else if (reset.weekly_tbill_)
        {
            const business_day_convention_from_convention auction(
                business_day_convention_enum::TBILL, reset.reset_calendar_);
            current = auction.adjust(start);
            if (current > start)
            {
                current = auction.adjust(start - date::days{7});
            }
        }
        else
        {
            const auto weekday = start.weekday().iso_encoding();
            current = start - date::days{(weekday + 7 - reset.weekly_roll_day_.value_or(1)) % 7};
        }
        while (true)
        {
            DATETIME_CHECK_VALUE(
                valid(current) && observation_dates.size() <= parameters.max_periods_,
                "Reset schedule exceeds max_periods or the supported date range");
            observation_dates.push_back(current);
            if (current >= end)
            {
                break;
            }
            const bool advance =
                reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
            date next;
            bool beyond_end = false;
            if (step.unit() == tenor_unit_enum::DAY)
            {
                // current is a business day, so [current, end) holds at most step.n()
                // business days exactly when the next reset reaches end. The
                // calendar-day bound keeps a long step from walking past end.
                beyond_end = step.n() >= (end - current).count();
                if (!beyond_end)
                {
                    next       = reset.reset_calendar_->add_business_days(current, step.n());
                    beyond_end = next >= end;
                }
            }
            else
            {
                beyond_end = std::int64_t(step.n()) * 7 >= (end - current).count() + 1;
            }
            if (advance && beyond_end)
            {
                observation_dates.push_back(end);
                break;
            }
            if (step.unit() != tenor_unit_enum::DAY)
            {
                relative_date_offset offset;
                offset.offset_ = step;
                next           = add_offset(current, offset);
                if (reset.weekly_tbill_)
                {
                    next = business_day_convention_from_convention(
                        business_day_convention_enum::TBILL, reset.reset_calendar_)
                               .adjust(next);
                }
            }
            DATETIME_CHECK_VALUE(next > current, "Reset schedule must advance");
            current = next;
        }
    }
    if (observation_dates.empty() && reset.reset_frequency_ &&
        reset.reset_frequency_->is_month_based_interval())
    {
        schedule_parameters reset_grid;
        const auto          start                = periods.front().unadjusted_start_date_;
        const auto          end                  = periods.back().unadjusted_end_date_;
        reset_grid.effective_date_               = start;
        reset_grid.termination_date_             = end;
        reset_grid.calculation_period_frequency_ = reset.reset_frequency_;
        reset_grid.roll_convention_              = parameters.roll_convention_;
        reset_grid.stub_period_type_             = stub_period_type_enum::SHORT_FINAL;
        reset_grid.max_periods_                  = parameters.max_periods_;
        bool prepend_start                       = false;
        if (adjust(parameters.roll_convention_, start) != start)
        {
            if (parameters.first_regular_period_start_date_)
            {
                reset_grid.effective_date_ = *parameters.first_regular_period_start_date_;
                prepend_start              = true;
            }
            else
            {
                DATETIME_CHECK_VALUE(adjust(parameters.roll_convention_, end) == end,
                    "Monthly reset grid requires a regular anchor or explicit reset dates");
                reset_grid.stub_period_type_ = stub_period_type_enum::SHORT_INITIAL;
            }
        }
        auto dates = schedule::generate_unadjusted_dates(reset_grid);
        if (prepend_start)
        {
            dates.insert(dates.begin(), start);
        }
        for (std::size_t i = 0; i < dates.size(); ++i)
        {
            const auto adjusted =
                i == 0 ? periods.front().adjusted_start_date_
                : i + 1 == dates.size()
                    ? periods.back().adjusted_end_date_
                    : adjust(parameters.calculation_period_dates_adjustments_, dates[i]);
            DATETIME_CHECK_VALUE(observation_dates.empty() || adjusted >= observation_dates.back(),
                "Adjusted reset grid must remain ordered");
            if (observation_dates.empty() || adjusted != observation_dates.back())
            {
                observation_dates.push_back(adjusted);
            }
        }
    }
    std::map<date, date>        known_fixings;
    date                        previous_reset;
    date                        previous_fixing;
    std::size_t                 observations      = 0;
    bool                        first_observation = true;
    std::optional<reset_period> term_observation;
    for (auto& period : periods)
    {
        const auto        start = period.adjusted_start_date_;
        const auto        end   = period.adjusted_end_date_;
        std::vector<date> boundaries{start, end};
        const bool        in_advance =
            reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
        if (reset.term_ && term_observation)
        {
            auto observation        = *term_observation;
            observation.start_date_ = start;
            observation.end_date_   = end;
            period.reset_periods_.push_back(observation);
        }
        else
        {
            if (!observation_dates.empty())
            {
                boundaries = {start};
                const auto first =
                    std::upper_bound(observation_dates.begin(), observation_dates.end(), start);
                const auto last = std::lower_bound(first, observation_dates.end(), end);
                boundaries.insert(boundaries.end(), first, last);
                boundaries.push_back(end);
            }
            // Every interior boundary came directly from the observation grid.
            period.reset_periods_.reserve(boundaries.size() - 1);
            for (std::size_t i = 0; i + 1 < boundaries.size(); ++i)
            {
                DATETIME_CHECK_VALUE(++observations <= parameters.max_periods_,
                    "Reset schedule exceeds max_periods");
                date anchor = in_advance ? boundaries[i] : boundaries[i + 1];
                if (!observation_dates.empty() &&
                    (in_advance ? i == 0 : i + 2 == boundaries.size()))
                {
                    if (in_advance)
                    {
                        auto found = std::upper_bound(
                            observation_dates.begin(), observation_dates.end(), anchor);
                        DATETIME_CHECK_VALUE(found != observation_dates.begin(),
                            "Missing reset before accrual start");
                        anchor = *--found;
                    }
                    else
                    {
                        const auto found = std::lower_bound(
                            observation_dates.begin(), observation_dates.end(), anchor);
                        DATETIME_CHECK_VALUE(
                            found != observation_dates.end(), "Missing reset after accrual end");
                        anchor = *found;
                    }
                }
                if (reset.term_)
                {
                    anchor = in_advance ? periods.front().adjusted_start_date_
                                        : periods.back().adjusted_end_date_;
                }
                auto reset_date = adjust(reset.reset_dates_adjustments_, anchor);
                auto fixing     = adjust(reset.fixing_dates_, reset_date);
                if (first_observation)
                {
                    if (reset.initial_fixing_date_)
                    {
                        fixing = *reset.initial_fixing_date_;
                    }
                    else if (reset.initial_fixing_dates_)
                    {
                        fixing = adjust(reset.initial_fixing_dates_, reset_date);
                    }
                    DATETIME_CHECK_VALUE(valid(fixing), "Initial fixing date is invalid");
                    first_observation = false;
                }
                // Preserve the first fixing (including its override) on duplicate reset dates.
                if (reset.reset_dates_adjustments_)
                {
                    // A custom adjustment may map nonadjacent anchors to the same day.
                    fixing = known_fixings.try_emplace(reset_date, fixing).first->second;
                }
                else if (reset_date == previous_reset)
                {
                    fixing = previous_fixing;
                }
                else
                {
                    // Unadjusted observations are ordered, so duplicates are adjacent.
                    previous_reset  = reset_date;
                    previous_fixing = fixing;
                }
                period.reset_periods_.push_back(
                    {boundaries[i], boundaries[i + 1], reset_date, fixing});
            }
            if (reset.term_)
            {
                term_observation = period.reset_periods_.front();
            }
        }
        period.reset_date_  = period.reset_periods_.front().reset_date_;
        period.fixing_date_ = period.reset_periods_.front().fixing_date_;
    }
}

void finish_observations(const schedule_parameters& parameters,
    std::vector<calculation_period>&                periods,
    std::vector<payment_calculation_period>&        payments)
{
    if (parameters.resets_ && parameters.resets_->rate_cut_off_days_offset_ != 0)
    {
        const auto& reset = *parameters.resets_;
        for (const auto& payment : payments)
        {
            auto& period = periods[payment.first_period_ + payment.period_count_ - 1];
            DATETIME_CHECK_VALUE(-std::int64_t(reset.rate_cut_off_days_offset_) <=
                                     reset.reset_calendar_->number_of_business_days(
                                         period.adjusted_start_date_, period.adjusted_end_date_),
                "Rate cut-off lies outside the final accrual");
            const auto cutoff = reset.reset_calendar_->add_business_days(
                period.adjusted_end_date_, reset.rate_cut_off_days_offset_);
            DATETIME_CHECK_VALUE(valid(cutoff) && cutoff >= period.adjusted_start_date_ &&
                                     cutoff < period.adjusted_end_date_,
                "Rate cut-off lies outside the final accrual");
            std::optional<date> fixing;
            for (const auto& observation : period.reset_periods_)
            {
                if (observation.reset_date_ <= cutoff)
                {
                    fixing = observation.fixing_date_;
                }
            }
            DATETIME_CHECK_VALUE(fixing, "No observation is available at the rate cut-off");
            for (auto& observation : period.reset_periods_)
            {
                if (observation.reset_date_ >= cutoff)
                {
                    observation.fixing_date_ = *fixing;
                }
            }
            period.fixing_date_ = period.reset_periods_.front().fixing_date_;
        }
    }
    if (!parameters.fx_resets_)
    {
        return;
    }
    const auto& fx = *parameters.fx_resets_;
    DATETIME_CHECK_VALUE(fx.frequency_ == fx_reset_frequency_enum::PAYMENT_PERIOD ||
                             fx.frequency_ == fx_reset_frequency_enum::CALCULATION_PERIOD,
        "Invalid FX reset frequency");
    for (std::size_t i = 0; i < periods.size(); ++i)
    {
        auto&      period        = periods[i];
        const auto payment_index = assigned_payment(period);
        if (fx.frequency_ == fx_reset_frequency_enum::PAYMENT_PERIOD)
        {
            period.fx_reset_date_  = payments[payment_index].fx_reset_date_;
            period.fx_fixing_date_ = payments[payment_index].fx_fixing_date_;
        }
        else if (!(i == 0 && fx.initial_notional_known_))
        {
            period.fx_reset_date_ =
                fx.fixing_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                    ? period.adjusted_start_date_
                    : period.adjusted_end_date_;
            period.fx_fixing_date_ = adjust(fx.fixing_days_offset_, *period.fx_reset_date_);
            // A payment-level observation is unambiguous only for a single accrual.
            if (payments[payment_index].period_count_ == 1)
            {
                payments[payment_index].fx_reset_date_  = period.fx_reset_date_;
                payments[payment_index].fx_fixing_date_ = period.fx_fixing_date_;
            }
        }
    }
}

std::vector<principal_exchange> build_principal(const schedule_parameters& parameters,
    const std::vector<calculation_period>&                                 periods,
    const std::vector<payment_calculation_period>&                         payments)
{
    std::vector<principal_exchange> result;
    if (!parameters.principal_exchanges_)
    {
        return result;
    }
    const auto& terms = *parameters.principal_exchanges_;
    const bool  calculation_fx =
        parameters.fx_resets_ &&
        parameters.fx_resets_->frequency_ == fx_reset_frequency_enum::CALCULATION_PERIOD;
    const bool has_fx = std::any_of(periods.begin(),
        periods.end(),
        [](const auto& period) { return period.fx_fixing_date_.has_value(); });
    auto       add    = [&](principal_exchange_type_enum type,
                   std::size_t                  index,
                   date                         when,
                   std::optional<std::size_t>   calculation_index)
    {
        if (type == principal_exchange_type_enum::INITIAL)
        {
            when = adjust(
                terms.initial_exchange_days_offset_, terms.initial_exchange_date_.value_or(when));
        }
        else if (type == principal_exchange_type_enum::FINAL)
        {
            when = adjust(
                terms.final_exchange_days_offset_, terms.final_exchange_date_.value_or(when));
        }
        else
        {
            when = adjust(terms.intermediate_exchange_days_offset_, when);
        }
        DATETIME_CHECK_VALUE(valid(when), "Principal exchange date is invalid");
        const auto fixing = calculation_index ? periods[*calculation_index].fx_fixing_date_
                                              : payments[index].fx_fixing_date_;
        result.push_back({type, index, when, fixing, calculation_index});
    };
    auto changes = terms.notional_change_dates_;
    std::sort(changes.begin(), changes.end());
    DATETIME_CHECK_VALUE(std::adjacent_find(changes.begin(), changes.end()) == changes.end(),
        "Notional change dates must be unique");
    for (const auto& changed : changes)
    {
        const auto found = std::lower_bound(periods.begin() + 1,
            periods.end(),
            changed,
            [](const auto& period, const date& value)
            { return period.adjusted_start_date_ < value; });
        DATETIME_CHECK_VALUE(
            valid(changed) && found != periods.end() && found->adjusted_start_date_ == changed,
            "Notional changes must identify internal adjusted accrual boundaries");
    }
    const auto count =
        calculation_fx || !terms.notional_change_dates_.empty() ? periods.size() : payments.size();
    for (std::size_t i = 0; i < count; ++i)
    {
        const bool per_calculation = calculation_fx || !terms.notional_change_dates_.empty();
        const auto payment_index   = per_calculation ? assigned_payment(periods[i]) : i;
        const std::optional<std::size_t> calculation_index =
            per_calculation ? std::optional<std::size_t>(i) : std::nullopt;
        if (i == 0 && terms.initial_exchange_)
        {
            add(principal_exchange_type_enum::INITIAL,
                payment_index,
                periods.front().adjusted_start_date_,
                calculation_index);
        }
        if (i + 1 == count && terms.final_exchange_)
        {
            add(principal_exchange_type_enum::FINAL,
                payment_index,
                payments.back().payment_date_,
                calculation_index);
        }
        if (i + 1 == count || !terms.intermediate_exchange_)
        {
            continue;
        }
        const auto next_index = per_calculation ? assigned_payment(periods[i + 1]) : i + 1;
        const auto boundary   = per_calculation
                                    ? periods[i + 1].adjusted_start_date_
                                    : periods[payments[i + 1].first_period_].adjusted_start_date_;
        const bool changed    = std::binary_search(changes.begin(), changes.end(), boundary);
        const bool fx_changed =
            has_fx && (!per_calculation || calculation_fx ||
                          periods[i].fx_fixing_date_ != periods[i + 1].fx_fixing_date_);
        if (!fx_changed && !changed)
        {
            continue;
        }
        const auto when = calculation_fx || !terms.notional_change_dates_.empty()
                              ? boundary
                              : payments[i].payment_date_;
        add(principal_exchange_type_enum::INTERMEDIATE_RETURN,
            payment_index,
            when,
            calculation_index);
        add(principal_exchange_type_enum::INTERMEDIATE_RESET,
            next_index,
            when,
            per_calculation ? std::optional<std::size_t>(i + 1) : std::nullopt);
    }
    return result;
}

std::vector<compounding_period> build_compounding(const schedule_parameters& parameters,
    const std::vector<calculation_period>&                                   periods,
    const std::vector<payment_calculation_period>&                           payments)
{
    std::vector<compounding_period> result;
    DATETIME_CHECK_VALUE(
        parameters.compounding_ ||
            (!parameters.compounding_frequency_ && !parameters.first_compounding_period_end_date_),
        "Compounding date terms require compounding_ to be enabled");
    if (!parameters.compounding_)
    {
        return result;
    }
    DATETIME_CHECK_VALUE(parameters.payments_.has_value(), "Compounding requires payments");
    const auto step = parameters.compounding_frequency_ ? parameters.compounding_frequency_
                                                        : parameters.calculation_period_frequency_;
    DATETIME_CHECK_VALUE(step, "Compounding requires a frequency");
    (void)frequency(*step);
    auto compounding_parameters                          = parameters;
    compounding_parameters.calculation_period_frequency_ = step;
    for (std::size_t index = 0; index < payments.size(); ++index)
    {
        const auto&       payment = payments[index];
        const auto&       first   = periods[payment.first_period_];
        const auto&       last    = periods[payment.first_period_ + payment.period_count_ - 1];
        auto              start   = first.unadjusted_start_date_;
        std::vector<date> boundaries;
        if (index == 0 && parameters.first_compounding_period_end_date_)
        {
            const auto initial_end = *parameters.first_compounding_period_end_date_;
            DATETIME_CHECK_VALUE(valid(initial_end) && initial_end > start &&
                                     initial_end <= last.unadjusted_end_date_,
                "Initial compounding end must lie in the first payment period");
            boundaries.push_back(start);
            start = initial_end;
        }
        if (start == last.unadjusted_end_date_)
        {
            boundaries.push_back(start);
        }
        else
        {
            const auto rest = subperiod_grid(start,
                last.unadjusted_end_date_,
                *step,
                parameters.max_periods_,
                parameters.roll_convention_);
            boundaries.insert(boundaries.end(), rest.begin(), rest.end());
        }
        for (std::size_t i = 0; i + 1 < boundaries.size(); ++i)
        {
            DATETIME_CHECK_VALUE(result.size() < parameters.max_periods_,
                "Compounding schedule exceeds max_periods");
            const auto adjusted_start =
                i == 0 ? first.adjusted_start_date_
                       : adjust(parameters.calculation_period_dates_adjustments_, boundaries[i]);
            const auto adjusted_end =
                i + 2 == boundaries.size()
                    ? last.adjusted_end_date_
                    : adjust(parameters.calculation_period_dates_adjustments_, boundaries[i + 1]);
            DATETIME_CHECK_VALUE(
                adjusted_start < adjusted_end, "Adjusted compounding period has collapsed");
            calculation_period compounding;
            compounding.unadjusted_start_date_ = boundaries[i];
            compounding.unadjusted_end_date_   = boundaries[i + 1];
            compounding.adjusted_start_date_   = adjusted_start;
            compounding.adjusted_end_date_     = adjusted_end;
            compounding.is_stub_ =
                adjust(parameters.roll_convention_, boundaries[i] + *step) != boundaries[i + 1];
            const auto fraction = year_fraction(compounding_parameters,
                compounding,
                index == 0 && i == 0,
                parameters.use_adjusted_dates_for_day_count_ ? periods.back().adjusted_end_date_
                                                             : periods.back().unadjusted_end_date_);
            result.push_back(
                {boundaries[i], boundaries[i + 1], adjusted_start, adjusted_end, index, fraction});
        }
    }
    return result;
}
}  // namespace datetime::schedule_detail
