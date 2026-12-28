// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_roll_day.h"
#include "common/datetime_macros.h"
#include "schedule/schedule.h"
#include "schedule_detail.h"
#include "src/datetime_profiling.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <variant>

namespace datetime::schedule_detail
{
namespace
{
date adjust(const business_day_convention* roll_convention, const date& value)
{
    const auto result = roll_convention ? roll_convention->adjust(value) : value;
    DATETIME_CHECK_VALUE(valid(result), "Schedule adjustment produced an invalid date");
    return result;
}

date adjust(const ptr_const<business_day_convention>& roll_convention, const date& value)
{
    return adjust(roll_convention.get(), value);
}

/// Whether @p roll_convention names one day per week, as a weekday or TBILL rule does: over the
/// week from @p from it moves less than a week and changes its result at most once.
bool rolls_weekly(const ptr_const<business_day_convention>& roll_convention, const date& from)
{
    date previous = adjust(roll_convention, from);
    int  changes  = 0;
    for (int i = 0; i < 7; ++i)
    {
        const auto day    = from + date::days{i};
        const auto rolled = adjust(roll_convention, day);
        if (std::abs((rolled - day).count()) >= 7)
        {
            return false;
        }
        changes += rolled != previous ? 1 : 0;
        previous = rolled;
    }
    return changes <= 1;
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

date add_tenor(const date& base, const tenor& step)
{
    DATETIME_CHECK_VALUE(valid(base), "Relative date anchor is invalid");
    return adjust(nullptr, base + step);
}

date resolve_relative(const date& base, const relative_date_convention& relative)
{
    DATETIME_CHECK_VALUE(valid(base), "Relative date anchor is invalid");
    const auto adjusted = adjust(relative.offset_roll_convention_, base);
    DATETIME_CHECK_VALUE(!relative.adjusted_date_ || (valid(*relative.adjusted_date_) &&
                                                         *relative.adjusted_date_ == adjusted),
        "Cached relative adjustedDate disagrees with the resolved date");
    return adjust(relative.relative_date_roll_convention_, adjusted);
}

class date_resolver
{
public:
    date_resolver(
        const calculation_period_convention& period_rules, const schedule_dates& stated_dates)
        : period_rules_(period_rules), stated_dates_(stated_dates)
    {
        DATETIME_CHECK_VALUE(!stated_dates.reference_dates_.contains("effectiveDate") &&
                                 !stated_dates.reference_dates_.contains("terminationDate"),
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
            if (const auto* relative = std::get_if<relative_date_convention>(&value))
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
            else if (const auto* relative = std::get_if<relative_date_convention>(&value))
            {
                auto anchor = values_.at(dependency);
                if (dependency == "effectiveDate" || dependency == "terminationDate")
                {
                    const auto& endpoint = input(dependency);
                    const auto& endpoint_roll_convention =
                        dependency == "effectiveDate"
                            ? period_rules_.effective_date_roll_convention_
                            : period_rules_.termination_date_roll_convention_;
                    if (endpoint_roll_convention)
                    {
                        anchor = adjust(endpoint_roll_convention, anchor);
                    }
                    else if (!std::holds_alternative<relative_date_convention>(endpoint))
                    {
                        anchor =
                            adjust(period_rules_.calculation_period_dates_roll_convention_, anchor);
                    }
                }
                result = resolve_relative(anchor, *relative);
            }
            else
            {
                date anchor;
                if (!dependency.empty())
                {
                    anchor = values_.at(dependency);
                }
                else if (stated_dates_.anchor_date_)
                {
                    anchor = *stated_dates_.anchor_date_;
                }
                else
                {
                    DATETIME_THROW_VALUE("Relative tenor requires anchor_date_");
                }
                result = add_tenor(anchor, std::get<tenor>(value));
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
            return stated_dates_.effective_date_;
        }
        if (name == "terminationDate")
        {
            return stated_dates_.termination_date_;
        }
        const auto found = stated_dates_.reference_dates_.find(name);
        DATETIME_CHECK_VALUE(
            found != stated_dates_.reference_dates_.end(), "Unresolved relative date reference");
        return found->second;
    }

    const calculation_period_convention& period_rules_;
    const schedule_dates&                stated_dates_;
    std::map<std::string, date>          values_;
    std::map<std::string, bool>          visiting_;
};

std::vector<date> subperiod_grid(date start,
    date                              end,
    const tenor&                      step,
    std::size_t                       limit,
    const business_day_convention*    roll_convention)
{
    return generate_grid({start,
        end,
        std::nullopt,
        std::nullopt,
        &step,
        roll_convention,
        stub_period_type_enum::SHORT_FINAL,
        limit});
}
}  // namespace

std::pair<date, date> resolve_endpoints(
    const calculation_period_convention& period_rules, const schedule_dates& stated_dates)
{
    // Stated dates need no resolver: its maps are keyed by strings.
    const auto* first = std::get_if<date>(&stated_dates.effective_date_);
    const auto* last  = std::get_if<date>(&stated_dates.termination_date_);
    if (first && last && stated_dates.reference_dates_.empty())
    {
        DATETIME_CHECK_VALUE(
            valid(*first) && valid(*last), "Date reference resolves to an invalid date");
        return {*first, *last};
    }
    date_resolver resolver(period_rules, stated_dates);
    const auto    start = resolver.resolve("effectiveDate");
    return {start, resolver.resolve("terminationDate")};
}

double year_fraction(const day_count_fraction& counter,
    const calculation_period_convention&       period_rules,
    const schedule_dates&                      stated_dates,
    std::size_t                                max_periods,
    const std::optional<tenor>&                frequency_terms,
    const calculation_period&                  period,
    bool                                       initial,
    const date&                                maturity)
{
    const auto start = period_rules.use_adjusted_dates_for_day_count_
                           ? period.adjusted_start_date_
                           : period.unadjusted_start_date_;
    const auto end   = period_rules.use_adjusted_dates_for_day_count_ ? period.adjusted_end_date_
                                                                      : period.unadjusted_end_date_;
    if (!stated_dates.day_count_context_ &&
        counter.type() != day_count_fraction_enum::ACT_ACT_ICMA &&
        counter.type() != day_count_fraction_enum::ACT_365L &&
        counter.type() != day_count_fraction_enum::B_30E_360_ISDA)
    {
        return counter.fraction(start, end);  // Reads no coupon terms.
    }
    day_count_context context;
    if (stated_dates.day_count_context_)
    {
        const auto& supplied      = *stated_dates.day_count_context_;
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
    if (context.coupons_per_year_ == 0.0 && frequency_terms)
    {
        const auto& frequency_value = *frequency_terms;
        const auto [months, count]  = frequency(frequency_value);
        context.coupons_per_year_ =
            months ? 12.0 / static_cast<double>(count)
                   : (frequency_value.unit() == tenor_unit_enum::WEEK ? 364.0 : 365.0) /
                         static_cast<double>(count);
    }
    if (counter.type() == day_count_fraction_enum::ACT_ACT_ICMA &&
        context.reference_periods_.empty())
    {
        DATETIME_CHECK_VALUE(frequency_terms,
            "ICMA requires a periodic frequency or explicit nominal coupon context");
        if (!period.is_stub_)
        {
            context.reference_periods_.emplace_back(start, end);
        }
        else
        {
            const auto& step = *frequency_terms;
            const bool  backwards =
                initial &&
                stub_period_type(period_rules, stated_dates) !=
                    stub_period_type_enum::SHORT_FINAL &&
                stub_period_type(period_rules, stated_dates) != stub_period_type_enum::LONG_FINAL;
            const auto anchor =
                backwards ? period.unadjusted_end_date_ : period.unadjusted_start_date_;
            auto current = anchor;
            for (std::size_t index = 1;; ++index)
            {
                DATETIME_CHECK_VALUE(
                    index <= max_periods, "ICMA nominal periods exceed max_periods");
                const auto multiple = std::int64_t(step.n()) * static_cast<std::int64_t>(index);
                DATETIME_CHECK_VALUE(multiple <= std::numeric_limits<int>::max(),
                    "ICMA frequency exceeds the supported range");
                const tenor offset(static_cast<int>(backwards ? -multiple : multiple), step.unit());
                const auto  candidate =
                    adjust(period_rules.roll_convention_, add_tenor(anchor, offset));
                DATETIME_CHECK_VALUE(backwards ? candidate < current : candidate > current,
                    "ICMA nominal coupon dates must advance");
                const auto nominal_start = backwards ? candidate : current;
                const auto nominal_end   = backwards ? current : candidate;
                context.reference_periods_.emplace_back(
                    period_rules.use_adjusted_dates_for_day_count_
                        ? adjust(
                              period_rules.calculation_period_dates_roll_convention_, nominal_start)
                        : nominal_start,
                    period_rules.use_adjusted_dates_for_day_count_
                        ? adjust(
                              period_rules.calculation_period_dates_roll_convention_, nominal_end)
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
    result.reserve(periods.size() / size + 1);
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
groups merge_bounded(const calculation_period_convention& period_rules,
    const schedule_dates&                                 stated_dates,
    const payment_convention&                             payment,
    const std::vector<calculation_period>&                periods,
    std::size_t                                           size)
{
    const bool in_advance =
        payment.pay_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    DATETIME_CHECK_VALUE(
        in_advance || !stated_dates.first_payment_date_ ||
            !stated_dates.last_regular_payment_date_ ||
            *stated_dates.first_payment_date_ < *stated_dates.last_regular_payment_date_,
        "First payment date must precede the last regular payment date");
    if (periods.size() == 1)
    {
        // One accrual is one payment; its boundaries can only be those of the accrual.
        const auto& only = periods.front();
        for (const auto& boundary :
            {stated_dates.first_payment_date_, stated_dates.last_regular_payment_date_})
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
    if (stated_dates.first_payment_date_ && in_advance)
    {
        DATETIME_CHECK_VALUE(
            *stated_dates.first_payment_date_ == periods.front().unadjusted_start_date_,
            "An advance first payment must reference the first calculation start");
    }
    else if (stated_dates.first_payment_date_)
    {
        const auto found = std::find_if(periods.begin(),
            periods.end(),
            [&](const calculation_period& period)
            {
                return period.unadjusted_start_date_ == *stated_dates.first_payment_date_ ||
                       period.adjusted_start_date_ == *stated_dates.first_payment_date_;
            });
        DATETIME_CHECK_VALUE(
            found != periods.end(), "First payment date must coincide with a calculation boundary");
        begin = static_cast<std::size_t>(found - periods.begin());
    }
    if (stated_dates.last_regular_payment_date_)
    {
        auto boundary = *stated_dates.last_regular_payment_date_;
        if (in_advance && payment.payment_frequency_)
        {
            // The last regular payment is made at the start of the period it pays.
            boundary =
                adjust(period_rules.roll_convention_, boundary + *payment.payment_frequency_);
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

/// payment_convention::group_calculation_periods_: Strata PaymentSchedule.createSchedule.
groups group_calculation_periods(const calculation_period_convention& period_rules,
    const schedule_dates&                                             stated_dates,
    const payment_convention&                                         payment,
    const std::vector<calculation_period>&                            periods)
{
    const bool bounded =
        stated_dates.first_payment_date_ || stated_dates.last_regular_payment_date_;
    DATETIME_CHECK_VALUE(!bounded || payment.payment_frequency_.has_value(),
        "Payment boundaries require a payment frequency");
    std::size_t size = 1;
    if (payment.payment_frequency_)
    {
        DATETIME_CHECK_VALUE(period_rules.calculation_period_frequency_.has_value(),
            "Term accrual cannot have periodic payments");
        const auto pay     = frequency(*payment.payment_frequency_);
        const auto accrual = frequency(*period_rules.calculation_period_frequency_);
        DATETIME_CHECK_VALUE(pay.first == accrual.first && pay.second % accrual.second == 0,
            "Payment frequency must be a multiple of the calculation period frequency");
        size = static_cast<std::size_t>(pay.second / accrual.second);
    }
    return bounded ? merge_bounded(period_rules, stated_dates, payment, periods, size)
                   : merge_regular(periods, size);
}
}  // namespace

std::vector<std::pair<std::size_t, std::size_t>> payment_groups(const payment_convention& payment,
    const calculation_period_convention&   period_rules,
    const schedule_dates&                  stated_dates,
    std::size_t                            max_periods,
    const std::vector<date>&               dates,
    const std::vector<std::size_t>&        kept,
    const std::vector<calculation_period>& periods)
{
    DATETIME_SCOPE("payment_groups");
    DATETIME_CHECK_VALUE(!payment.payment_term_ ||
                             (!payment.payment_frequency_ && !stated_dates.first_payment_date_ &&
                                 !stated_dates.last_regular_payment_date_),
        "Term payment cannot specify periodic payment terms");
    std::vector<std::pair<std::size_t, std::size_t>> result;
    if (payment.payment_term_)
    {
        return {{0, periods.size()}};
    }
    if (payment.group_calculation_periods_)
    {
        return group_calculation_periods(period_rules, stated_dates, payment, periods);
    }
    if (!payment.payment_frequency_)
    {
        DATETIME_CHECK_VALUE(
            !stated_dates.first_payment_date_ && !stated_dates.last_regular_payment_date_,
            "Payment stub boundaries require payment_frequency_");
        for (std::size_t i = 0; i < periods.size(); ++i)
        {
            result.emplace_back(i, 1);
        }
        return result;
    }
    DATETIME_CHECK_VALUE(
        period_rules.calculation_period_frequency_, "Term accrual cannot have periodic payments");
    const auto accrual = frequency(*period_rules.calculation_period_frequency_);
    const auto pay     = frequency(*payment.payment_frequency_);
    DATETIME_CHECK_VALUE(pay.first == accrual.first && pay.second % accrual.second == 0,
        "Payment frequency must be an integral multiple of the calculation frequency");
    std::optional<date> regular_start = stated_dates.first_regular_period_start_date_;
    std::optional<date> regular_end   = stated_dates.last_regular_period_end_date_;
    auto                stub          = stub_period_type(period_rules, stated_dates);
    if (stated_dates.first_payment_date_ || stated_dates.last_regular_payment_date_)
    {
        const bool in_advance =
            payment.pay_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
        if (in_advance && stated_dates.first_payment_date_)
        {
            DATETIME_CHECK_VALUE(*stated_dates.first_payment_date_ == dates.front(),
                "An advance first payment must reference the first calculation start");
        }
        else
        {
            regular_start = stated_dates.first_payment_date_;
        }
        regular_end = stated_dates.last_regular_payment_date_;
        if (in_advance && stated_dates.last_regular_payment_date_)
        {
            const auto end = adjust(period_rules.roll_convention_,
                *stated_dates.last_regular_payment_date_ + *payment.payment_frequency_);
            DATETIME_CHECK_VALUE(
                end <= dates.back(), "Last regular advance payment extends beyond termination");
            regular_end = end == dates.back() ? std::nullopt : std::optional<date>(end);
        }
        stub = stub_period_type_enum::NONE;
    }
    const auto boundaries = generate_grid({dates.front(),
        dates.back(),
        regular_start,
        regular_end,
        &*payment.payment_frequency_,
        period_rules.roll_convention_.get(),
        stub,
        max_periods});
    result.reserve(boundaries.size());
    std::size_t previous = 0;
    for (std::size_t i = 1; i < boundaries.size(); ++i)
    {
        const auto found = std::lower_bound(dates.begin(), dates.end(), boundaries[i]);
        DATETIME_CHECK_VALUE(found != dates.end() && *found == boundaries[i],
            "Payment boundaries must coincide with calculation boundaries");
        auto end = static_cast<std::size_t>(found - dates.begin());
        if (!kept.empty())
        {
            // A dropped payment boundary moves to the one its accrual joined. A payment left
            // without accruals joins the next payment in the same way.
            end = kept[end];
            if (end == previous)
            {
                continue;
            }
        }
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

/// reset_convention::per_calculation_period_: Strata SchedulePeriod.subSchedule of each accrual.
void build_resets_per_period(const calculation_period_convention& period_rules,
    const schedule_dates&                                         stated_dates,
    std::size_t                                                   max_periods,
    const reset_convention&                                       reset,
    std::vector<calculation_period>&                              periods)
{
    DATETIME_CHECK_VALUE(!reset.term_ && stated_dates.explicit_reset_dates_.empty() &&
                             !reset.reset_roll_convention_ && !reset.rate_cut_off_roll_convention_,
        "Per-period resets take no term, explicit reset dates, reset roll or rate cut-off");
    const auto& accrual     = period_rules.calculation_period_frequency_;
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
    const auto* reset_dates_roll_convention =
        inherited_roll_convention(reset.reset_dates_roll_convention_, period_rules);
    std::size_t                        observations = 0;
    std::vector<std::pair<date, date>> intervals;
    for (std::size_t i = 0; i < periods.size(); ++i)
    {
        auto&      period = periods[i];
        const bool stub   = period.is_stub_ && (i == 0 || i + 1 == periods.size());
        intervals.clear();
        if (divided && !stub)
        {
            const bool combine = month_based && !frequency(*reset.reset_frequency_).first;
            auto       dates   = subperiod_grid(period.unadjusted_start_date_,
                period.unadjusted_end_date_,
                *reset.reset_frequency_,
                max_periods,
                !combine && accrual ? period_rules.roll_convention_.get() : nullptr);
            for (auto& value : dates)
            {
                value = reset_dates_roll_convention ? reset_dates_roll_convention->adjust(value)
                                                    : value;
            }
            if (combine && dates.front() != dates.back())
            {
                dates.erase(std::unique(dates.begin(), dates.end()), dates.end());
            }
            for (std::size_t j = 0; j < dates.size(); ++j)
            {
                DATETIME_CHECK_VALUE(valid(dates[j]) && (j == 0 || dates[j] > dates[j - 1]),
                    "Adjusted accrual boundaries must remain strictly increasing");
                if (j != 0)
                {
                    intervals.emplace_back(dates[j - 1], dates[j]);
                }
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
                ++observations <= max_periods, "Reset schedule exceeds max_periods");
            const auto reset_date = adjust(reset_dates_roll_convention, in_advance ? start : end);
            auto       fixing     = adjust(reset.fixing_roll_convention_, reset_date);
            if (i == 0 && period.reset_periods_.empty())
            {
                if (stated_dates.initial_fixing_date_)
                {
                    fixing = *stated_dates.initial_fixing_date_;
                }
                else if (reset.initial_fixing_roll_convention_)
                {
                    fixing = adjust(reset.initial_fixing_roll_convention_, reset_date);
                }
                DATETIME_CHECK_VALUE(valid(fixing), "Initial fixing date is invalid");
            }
            period.reset_periods_.push_back({start, end, reset_date, fixing});
        }
    }
}
}  // namespace

void build_resets(const reset_convention& reset,
    bool                                  has_payments,
    const calculation_period_convention&  period_rules,
    const schedule_dates&                 stated_dates,
    std::size_t                           max_periods,
    std::vector<calculation_period>&      periods)
{
    DATETIME_SCOPE("resets");
    DATETIME_CHECK_VALUE(
        reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE ||
            reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_END_DATE,
        "Invalid reset relative-to value");
    DATETIME_CHECK_VALUE(
        !stated_dates.initial_fixing_date_ || !reset.initial_fixing_roll_convention_,
        "Choose a resolved initial fixing or an initial fixing rule");
    if (reset.per_calculation_period_)
    {
        build_resets_per_period(period_rules, stated_dates, max_periods, reset, periods);
        return;
    }
    DATETIME_CHECK_VALUE(
        !reset.term_ || (!reset.reset_frequency_ && stated_dates.explicit_reset_dates_.empty()),
        "Term resets cannot specify periodic resets");
    DATETIME_CHECK_VALUE(!reset.rate_cut_off_roll_convention_ || has_payments,
        "Rate cut-off requires payment groups");
    const bool rolled =
        reset.reset_frequency_ && (reset.reset_frequency_->unit() == tenor_unit_enum::DAY ||
                                      reset.reset_frequency_->unit() == tenor_unit_enum::WEEK);
    DATETIME_CHECK_VALUE(!reset.reset_roll_convention_ || rolled,
        "A reset roll requires a daily or weekly reset frequency");
    if (reset.reset_frequency_)
    {
        (void)frequency(*reset.reset_frequency_);
        DATETIME_CHECK_VALUE(
            !rolled || reset.reset_roll_convention_ || !stated_dates.explicit_reset_dates_.empty(),
            "Daily and weekly resets require a reset roll or resolved reset dates");
        DATETIME_CHECK_VALUE(
            reset.reset_frequency_->unit() != tenor_unit_enum::DAY ||
                reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE,
            "Daily reset frequency does not allow resetRelativeTo end");
    }
    for (std::size_t i = 0; i < stated_dates.explicit_reset_dates_.size(); ++i)
    {
        DATETIME_CHECK_VALUE(valid(stated_dates.explicit_reset_dates_[i]) &&
                                 (i == 0 || stated_dates.explicit_reset_dates_[i] >
                                                stated_dates.explicit_reset_dates_[i - 1]),
            "Explicit reset dates must be valid and strictly increasing");
    }
    if (!stated_dates.explicit_reset_dates_.empty())
    {
        const bool in_advance =
            reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
        DATETIME_CHECK_VALUE(
            in_advance
                ? stated_dates.explicit_reset_dates_.front() <= periods.front().adjusted_start_date_
                : stated_dates.explicit_reset_dates_.back() >= periods.back().adjusted_end_date_,
            "Explicit reset dates must cover the requested accrual range");
    }
    auto observation_dates = stated_dates.explicit_reset_dates_;
    if (observation_dates.empty() && rolled)
    {
        const auto  start                 = periods.front().adjusted_start_date_;
        const auto  end                   = periods.back().adjusted_end_date_;
        const auto& step                  = *reset.reset_frequency_;
        const auto& reset_roll_convention = reset.reset_roll_convention_;
        // The reset in force at the start: the last one on or before it.
        date current = adjust(reset_roll_convention, start);
        if (step.unit() == tenor_unit_enum::WEEK)
        {
            DATETIME_CHECK_VALUE(rolls_weekly(reset_roll_convention, start),
                "A weekly reset roll must name one day per week");
            if (current > start)
            {
                current = adjust(reset_roll_convention, start - date::days{7});
            }
        }
        DATETIME_CHECK_VALUE(
            current <= start, "The reset roll must give a reset on or before accrual start");
        while (true)
        {
            DATETIME_CHECK_VALUE(valid(current) && observation_dates.size() <= max_periods,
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
                    next = reset_roll_convention->roll(
                        current, tenor(step.n(), tenor_unit_enum::BUSINESS_DAY));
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
                next = adjust(reset_roll_convention, add_tenor(current, step));
            }
            DATETIME_CHECK_VALUE(next > current, "Reset schedule must advance");
            current = next;
        }
    }
    if (observation_dates.empty() && reset.reset_frequency_ &&
        reset.reset_frequency_->is_month_based_interval())
    {
        const auto start         = periods.front().unadjusted_start_date_;
        const auto end           = periods.back().unadjusted_end_date_;
        auto       grid_start    = start;
        auto       stub          = stub_period_type_enum::SHORT_FINAL;
        bool       prepend_start = false;
        if (adjust(period_rules.roll_convention_, start) != start)
        {
            // Combining equal dates can drop the stated boundary, or move the start past it.
            if (stated_dates.first_regular_period_start_date_ &&
                *stated_dates.first_regular_period_start_date_ > start)
            {
                grid_start    = *stated_dates.first_regular_period_start_date_;
                prepend_start = true;
            }
            else
            {
                DATETIME_CHECK_VALUE(adjust(period_rules.roll_convention_, end) == end,
                    "Monthly reset grid requires a regular anchor or explicit reset dates");
                stub = stub_period_type_enum::SHORT_INITIAL;
            }
        }
        auto dates = generate_grid({grid_start,
            end,
            std::nullopt,
            std::nullopt,
            &*reset.reset_frequency_,
            period_rules.roll_convention_.get(),
            stub,
            max_periods});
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
                    : adjust(period_rules.calculation_period_dates_roll_convention_, dates[i]);
            DATETIME_CHECK_VALUE(observation_dates.empty() || adjusted >= observation_dates.back(),
                "Adjusted reset grid must remain ordered");
            if (observation_dates.empty() || adjusted != observation_dates.back())
            {
                observation_dates.push_back(adjusted);
            }
        }
    }
    const auto* reset_dates_roll_convention =
        inherited_roll_convention(reset.reset_dates_roll_convention_, period_rules);
    // Sorted by reset date. Adjusted resets normally ascend, so a new one is appended.
    std::vector<std::pair<date, date>> known_fixings;
    std::size_t                        observations      = 0;
    bool                               first_observation = true;
    std::optional<reset_period>        term_observation;
    const bool                         in_advance =
        reset.reset_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE;
    auto next_observation = observation_dates.begin();  // The first one after the period's start.
    for (auto& period : periods)
    {
        const auto start = period.adjusted_start_date_;
        const auto end   = period.adjusted_end_date_;
        if (reset.term_ && term_observation)
        {
            auto observation        = *term_observation;
            observation.start_date_ = start;
            observation.end_date_   = end;
            period.reset_periods_.push_back(observation);
            continue;
        }
        // Periods ascend, so one cursor over the ordered grid replaces a search per period.
        while (next_observation != observation_dates.end() && *next_observation <= start)
        {
            ++next_observation;
        }
        const auto first = next_observation;
        while (next_observation != observation_dates.end() && *next_observation < end)
        {
            ++next_observation;
        }
        const auto count = static_cast<std::size_t>(next_observation - first) + 1;
        period.reset_periods_.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            DATETIME_CHECK_VALUE(
                ++observations <= max_periods, "Reset schedule exceeds max_periods");
            const auto at     = static_cast<std::ptrdiff_t>(i);
            const date from   = i == 0 ? start : first[at - 1];
            const date to     = i + 1 == count ? end : first[at];
            date       anchor = in_advance ? from : to;
            if (!observation_dates.empty() && in_advance && i == 0)
            {
                DATETIME_CHECK_VALUE(
                    first != observation_dates.begin(), "Missing reset before accrual start");
                anchor = *(first - 1);
            }
            else if (!observation_dates.empty() && !in_advance && i + 1 == count)
            {
                DATETIME_CHECK_VALUE(
                    next_observation != observation_dates.end(), "Missing reset after accrual end");
                anchor = *next_observation;
            }
            if (reset.term_)
            {
                anchor = in_advance ? periods.front().adjusted_start_date_
                                    : periods.back().adjusted_end_date_;
            }
            const auto reset_date = adjust(reset_dates_roll_convention, anchor);
            // Preserve the first fixing (including its override) on duplicate reset dates.
            auto known = known_fixings.end();
            if (!known_fixings.empty() && reset_date <= known_fixings.back().first)
            {
                known = std::lower_bound(known_fixings.begin(),
                    known_fixings.end(),
                    reset_date,
                    [](const auto& entry, const date& value) { return entry.first < value; });
            }
            date fixing;
            if (known != known_fixings.end() && known->first == reset_date)
            {
                fixing = known->second;
            }
            else
            {
                fixing = adjust(reset.fixing_roll_convention_, reset_date);
                if (first_observation)
                {
                    if (stated_dates.initial_fixing_date_)
                    {
                        fixing = *stated_dates.initial_fixing_date_;
                    }
                    else if (reset.initial_fixing_roll_convention_)
                    {
                        fixing = adjust(reset.initial_fixing_roll_convention_, reset_date);
                    }
                    DATETIME_CHECK_VALUE(valid(fixing), "Initial fixing date is invalid");
                    first_observation = false;
                }
                if (reset_dates_roll_convention)
                {
                    known_fixings.insert(known, {reset_date, fixing});
                }
                else
                {
                    known_fixings.assign(1, {reset_date, fixing});  // Duplicates are adjacent.
                }
            }
            period.reset_periods_.push_back({from, to, reset_date, fixing});
        }
        if (reset.term_)
        {
            term_observation = period.reset_periods_.front();
        }
    }
}

void finish_observations(const reset_convention* reset_rules,
    const fx_reset_convention*                   fx_reset_rules,
    bool                                         initial_notional_known,
    std::vector<calculation_period>&             periods,
    std::vector<payment_calculation_period>&     payments)
{
    DATETIME_SCOPE("finish_observations");
    if (reset_rules && reset_rules->rate_cut_off_roll_convention_)
    {
        const auto& reset = *reset_rules;
        for (const auto& payment : payments)
        {
            auto&      period = periods[payment.first_period_ + payment.period_count_ - 1];
            const auto cutoff =
                adjust(reset.rate_cut_off_roll_convention_, period.adjusted_end_date_);
            DATETIME_CHECK_VALUE(
                cutoff >= period.adjusted_start_date_ && cutoff < period.adjusted_end_date_,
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
        }
    }
    if (!fx_reset_rules)
    {
        return;
    }
    const auto& fx = *fx_reset_rules;
    DATETIME_CHECK_VALUE(fx.frequency_ == fx_reset_frequency_enum::PAYMENT_PERIOD ||
                             fx.frequency_ == fx_reset_frequency_enum::CALCULATION_PERIOD,
        "Invalid FX reset frequency");
    for (std::size_t i = 0; i < periods.size(); ++i)
    {
        auto&      period        = periods[i];
        const auto payment_index = assigned_payment(period);
        if (fx.frequency_ == fx_reset_frequency_enum::PAYMENT_PERIOD)
        {
            period.fx_fixing_date_ = payments[payment_index].fx_fixing_date_;
        }
        else if (!(i == 0 && initial_notional_known))
        {
            const auto anchor =
                fx.fixing_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                    ? period.adjusted_start_date_
                    : period.adjusted_end_date_;
            period.fx_fixing_date_ = adjust(fx.fixing_roll_convention_, anchor);
            // A payment-level observation is unambiguous only for a single accrual.
            if (payments[payment_index].period_count_ == 1)
            {
                payments[payment_index].fx_fixing_date_ = period.fx_fixing_date_;
            }
        }
    }
}

std::vector<principal_exchange> build_principal(const principal_exchange_convention& terms,
    const fx_reset_convention*                                                       fx_reset_rules,
    const schedule_dates&                                                            stated_dates,
    const std::vector<calculation_period>&                                           periods,
    const std::vector<payment_calculation_period>&                                   payments)
{
    DATETIME_SCOPE("principal");
    std::vector<principal_exchange> result;
    const bool                      calculation_fx =
        fx_reset_rules && fx_reset_rules->frequency_ == fx_reset_frequency_enum::CALCULATION_PERIOD;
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
            when = adjust(terms.initial_exchange_roll_convention_,
                stated_dates.initial_exchange_date_.value_or(when));
        }
        else if (type == principal_exchange_type_enum::FINAL)
        {
            when = adjust(terms.final_exchange_roll_convention_,
                stated_dates.final_exchange_date_.value_or(when));
        }
        else
        {
            when = adjust(terms.intermediate_exchange_roll_convention_, when);
        }
        DATETIME_CHECK_VALUE(valid(when), "Principal exchange date is invalid");
        const auto fixing = calculation_index ? periods[*calculation_index].fx_fixing_date_
                                              : payments[index].fx_fixing_date_;
        result.push_back({type, index, when, fixing, calculation_index});
    };
    auto changes = stated_dates.notional_change_dates_;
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
    const auto count = calculation_fx || !stated_dates.notional_change_dates_.empty()
                           ? periods.size()
                           : payments.size();
    for (std::size_t i = 0; i < count; ++i)
    {
        const bool per_calculation = calculation_fx || !stated_dates.notional_change_dates_.empty();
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
        const auto when = calculation_fx || !stated_dates.notional_change_dates_.empty()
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

namespace
{
/// The roll of a month-based grid that starts at @p start inside a leg without a roll convention.
/// Such a leg steps from one anchor and so keeps its day: 31 Jan, 29 Feb, 31 Mar. A grid that
/// starts again on the short month needs that day stated; a start off the leg's grid keeps its own.
business_day_convention_roll_day anchor_roll_convention(
    const calculation_period_convention&   period_rules,
    const schedule_dates&                  stated_dates,
    const std::vector<calculation_period>& periods,
    const date&                            start)
{
    const auto& accrual = period_rules.calculation_period_frequency_;
    if (!accrual || frequency(*accrual).first)
    {
        const bool backwards =
            stub_period_type(period_rules, stated_dates) == stub_period_type_enum::SHORT_INITIAL ||
            stub_period_type(period_rules, stated_dates) == stub_period_type_enum::LONG_INITIAL;
        const auto                       anchor = backwards ? periods.back().unadjusted_end_date_
                                                            : stated_dates.first_regular_period_start_date_.value_or(
                                            periods.front().unadjusted_start_date_);
        business_day_convention_roll_day result_roll_convention(anchor.day(), false);
        if (result_roll_convention.adjust(start) == start)
        {
            return result_roll_convention;
        }
    }
    return business_day_convention_roll_day(start.day(), false);
}
}  // namespace

std::vector<compounding_period> build_compounding(const std::optional<tenor>& compounding_frequency,
    const day_count_fraction*                                                 day_count,
    const calculation_period_convention&                                      period_rules,
    const schedule_dates&                                                     stated_dates,
    std::size_t                                                               max_periods,
    const std::vector<calculation_period>&                                    periods,
    const std::vector<payment_calculation_period>&                            payments)
{
    DATETIME_SCOPE("compounding");
    std::vector<compounding_period> result;
    const auto&                     accrual = period_rules.calculation_period_frequency_;
    const auto                      step = compounding_frequency ? compounding_frequency : accrual;
    DATETIME_CHECK_VALUE(step, "Compounding requires a frequency");
    const bool month_based = frequency(*step).first;
    // At the accrual frequency the compounding periods are the accruals themselves.
    const bool per_accrual = accrual && same_frequency(*step, *accrual);
    const bool unrolled =
        !period_rules.roll_convention_ || period_rules.roll_convention_->is_unadjusted();
    const auto add = [&](const calculation_period& compounding,
                         std::size_t               index,
                         std::optional<double>     fraction)
    {
        DATETIME_CHECK_VALUE(
            result.size() < max_periods, "Compounding schedule exceeds max_periods");
        DATETIME_CHECK_VALUE(compounding.adjusted_start_date_ < compounding.adjusted_end_date_,
            "Adjusted compounding period has collapsed");
        if (!fraction)
        {
            fraction = !day_count ? 0.0
                                  : year_fraction(*day_count,
                                        period_rules,
                                        stated_dates,
                                        max_periods,
                                        step,
                                        compounding,
                                        result.empty(),
                                        period_rules.use_adjusted_dates_for_day_count_
                                            ? periods.back().adjusted_end_date_
                                            : periods.back().unadjusted_end_date_);
        }
        result.push_back({compounding.unadjusted_start_date_,
            compounding.unadjusted_end_date_,
            compounding.adjusted_start_date_,
            compounding.adjusted_end_date_,
            index,
            *fraction});
    };
    result.reserve(periods.size());
    std::vector<date> boundaries;
    for (std::size_t index = 0; index < payments.size(); ++index)
    {
        const auto& payment = payments[index];
        const auto group = std::span(periods).subspan(payment.first_period_, payment.period_count_);
        const auto& first = group.front();
        const auto& last  = group.back();
        auto        start = first.unadjusted_start_date_;
        boundaries.clear();
        if (index == 0 && stated_dates.first_compounding_period_end_date_)
        {
            const auto initial_end = *stated_dates.first_compounding_period_end_date_;
            DATETIME_CHECK_VALUE(valid(initial_end) && initial_end > start &&
                                     initial_end <= last.unadjusted_end_date_,
                "Initial compounding end must lie in the first payment period");
            boundaries.push_back(start);
            start = initial_end;
        }
        // The accruals from start on, unless a stated first end falls inside one.
        const auto accruals = std::find_if(group.begin(),
            group.end(),
            [&](const calculation_period& period)
            { return period.unadjusted_start_date_ == start; });
        const bool reuse    = per_accrual && accruals != group.end();
        std::optional<business_day_convention_roll_day> implied_roll_convention;
        const business_day_convention* roll_convention = period_rules.roll_convention_.get();
        if (unrolled && month_based)
        {
            roll_convention = &implied_roll_convention.emplace(
                anchor_roll_convention(period_rules, stated_dates, periods, start));
        }
        if (reuse || start == last.unadjusted_end_date_)
        {
            boundaries.push_back(start);
        }
        else
        {
            const auto rest = subperiod_grid(
                start, last.unadjusted_end_date_, *step, max_periods, roll_convention);
            boundaries.insert(boundaries.end(), rest.begin(), rest.end());
        }
        for (std::size_t i = 0; i + 1 < boundaries.size(); ++i)
        {
            calculation_period compounding{};
            compounding.unadjusted_start_date_ = boundaries[i];
            compounding.unadjusted_end_date_   = boundaries[i + 1];
            compounding.adjusted_start_date_ =
                i == 0
                    ? first.adjusted_start_date_
                    : adjust(period_rules.calculation_period_dates_roll_convention_, boundaries[i]);
            compounding.adjusted_end_date_ =
                i + 2 < boundaries.size()
                    ? adjust(
                          period_rules.calculation_period_dates_roll_convention_, boundaries[i + 1])
                : reuse ? accruals->adjusted_start_date_
                        : last.adjusted_end_date_;
            compounding.is_stub_ =
                adjust(roll_convention, boundaries[i] + *step) != boundaries[i + 1];
            add(compounding, index, std::nullopt);
        }
        if (reuse)
        {
            for (auto period = accruals; period != group.end(); ++period)
            {
                add(*period, index, period->year_fraction_);
            }
        }
    }
    return result;
}
}  // namespace datetime::schedule_detail
