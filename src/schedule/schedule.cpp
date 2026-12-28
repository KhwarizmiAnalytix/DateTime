// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule.h"
#include "common/datetime_macros.h"
#include "schedule_detail.h"
#include "src/datetime_profiling.h"

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_enum.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "day_count_fraction/day_count_fraction.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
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
const business_day_convention_from_convention* as_fpml_roll_convention(
    const business_day_convention* roll_convention)
{
    const auto* fpml_roll_convention =
        dynamic_cast<const business_day_convention_from_convention*>(roll_convention);
    if (fpml_roll_convention == nullptr)
    {
        return nullptr;
    }
    switch (fpml_roll_convention->convention())
    {
    case business_day_convention_enum::FRN:
    case business_day_convention_enum::SFE:
    case business_day_convention_enum::TBILL:
        return fpml_roll_convention;
    default:
        return nullptr;
    }
}

using schedule_detail::valid;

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
/// What every step of one grid shares.
struct grid_rule
{
    date                                           anchor_;
    date                                           limit_;
    frequency_step                                 step_;
    int                                            direction_;
    const business_day_convention*                 roll_convention_;
    const business_day_convention_from_convention* fpml_roll_convention_;
    std::int64_t anchor_month_ = std::int64_t(anchor_.year()) * 12 + anchor_.month() - 1;
    std::int64_t limit_month_  = std::int64_t(limit_.year()) * 12 + limit_.month() - 1;
};

std::optional<date> next_date(const grid_rule& rule, std::int64_t index)
{
    const auto         direction = rule.direction_;
    const auto&        step      = rule.step_;
    const auto&        limit     = rule.limit_;
    const std::int64_t amount    = direction * index * step.count_;
    date               result;
    if (step.months_)
    {
        const auto target = rule.anchor_month_ + amount;
        if (direction > 0 ? target > rule.limit_month_ : target < rule.limit_month_)
        {
            return std::nullopt;
        }
        DATETIME_CHECK_VALUE(
            amount >= std::numeric_limits<int>::min() && amount <= std::numeric_limits<int>::max(),
            "Schedule step exceeds the supported range");
        result = rule.anchor_.add_months(static_cast<int>(amount));
        if (rule.roll_convention_)
        {
            result = rule.roll_convention_->adjust(result);
        }
    }
    else
    {
        const auto distance = (limit - rule.anchor_).count();
        const bool treasury =
            rule.fpml_roll_convention_ &&
            rule.fpml_roll_convention_->convention() == business_day_convention_enum::TBILL;
        DATETIME_CHECK_VALUE(
            !treasury || step.count_ % 7 == 0, "TBILL requires a whole-week frequency");
        if ((direction > 0 && amount > distance + (treasury ? 6 : 0)) ||
            (direction < 0 && amount < distance - (treasury ? 6 : 0)))
        {
            return std::nullopt;
        }
        result = treasury ? rule.anchor_ - date::days{rule.anchor_.weekday().iso_encoding() - 1} +
                                date::days{amount}
                          : rule.anchor_ + date::days{amount};
        if (treasury)
        {
            if ((direction > 0 && result > limit) || (direction < 0 && result < limit - 1))
            {
                return std::nullopt;
            }
            result = rule.fpml_roll_convention_->adjust(result);
        }
    }
    if ((direction > 0 && result > limit) || (direction < 0 && result < limit))
    {
        return std::nullopt;
    }
    DATETIME_CHECK_VALUE(valid(result), "Schedule roll produced an out-of-range date");
    return result;
}

std::vector<date> grid(const date& start,
    const date&                    end,
    frequency_step                 step,
    const business_day_convention* roll_convention,
    stub_period_type_enum          stub,
    std::size_t                    max_periods)
{
    const bool backwards =
        stub == stub_period_type_enum::SHORT_INITIAL || stub == stub_period_type_enum::LONG_INITIAL;
    const auto* fpml_roll_convention = as_fpml_roll_convention(roll_convention);
    if (fpml_roll_convention)
    {
        DATETIME_CHECK_VALUE(
            fpml_roll_convention->convention() == business_day_convention_enum::TBILL
                ? !step.months_ && step.count_ % 7 == 0
                : step.months_,
            "FpML roll convention and frequency are incompatible");
    }
    const auto anchor = backwards ? end : start;
    const auto limit  = backwards ? start : end;
    DATETIME_CHECK_VALUE(!roll_convention || roll_convention->adjust(anchor) == anchor,
        "The regular schedule anchor does not match its roll convention");
    const grid_rule rule{
        anchor, limit, step, backwards ? -1 : 1, roll_convention, fpml_roll_convention};
    const auto        span     = std::int64_t{std::abs((limit - anchor).count())};
    const auto        estimate = span / (std::int64_t{step.count_} * (step.months_ ? 28 : 1)) + 4;
    std::vector<date> result;
    result.reserve(static_cast<std::size_t>(
        std::min<std::int64_t>(estimate, static_cast<std::int64_t>(max_periods) + 2)));
    result.push_back(anchor);
    bool irregular = false;
    for (std::int64_t index = 1;; ++index)
    {
        DATETIME_CHECK_VALUE(result.size() <= max_periods, "Schedule exceeds max_periods");
        auto candidate = next_date(rule, index);
        if (fpml_roll_convention &&
            fpml_roll_convention->convention() == business_day_convention_enum::FRN)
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
                const auto  next = backwards
                                       ? fpml_roll_convention->previous(result.back(), month_step)
                                       : fpml_roll_convention->next(result.back(), month_step);
                DATETIME_CHECK_VALUE(valid(next), "FRN roll is out of range");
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
const business_day_convention* boundary_roll_convention(
    const schedule_inputs& p, std::size_t index, std::size_t count)
{
    const auto&                    first_roll_convention = p.dates_.first_period_start_date_
                                                               ? p.periods_.first_period_start_date_roll_convention_
                                                               : p.periods_.effective_date_roll_convention_;
    const business_day_convention* roll_convention =
        p.periods_.calculation_period_dates_roll_convention_.get();
    if (index == 0 && !p.dates_.first_period_start_date_ && !first_roll_convention &&
        std::holds_alternative<relative_date_convention>(p.dates_.effective_date_))
    {
        roll_convention = nullptr;
    }
    if (index + 1 == count && !p.periods_.termination_date_roll_convention_ &&
        std::holds_alternative<relative_date_convention>(p.dates_.termination_date_))
    {
        roll_convention = nullptr;
    }
    if (index == 0 && first_roll_convention)
    {
        roll_convention = first_roll_convention.get();
    }
    else if (index + 1 == count && p.periods_.termination_date_roll_convention_)
    {
        roll_convention = p.periods_.termination_date_roll_convention_.get();
    }
    return roll_convention;
}

std::vector<date> adjusted_boundaries(const schedule_inputs& p, const std::vector<date>& unadjusted)
{
    DATETIME_SCOPE("adjust_boundaries");
    if (!p.dates_.explicit_adjusted_dates_.empty())
    {
        return p.dates_.explicit_adjusted_dates_;
    }
    std::vector<date> adjusted;
    adjusted.reserve(unadjusted.size());
    for (std::size_t i = 0; i < unadjusted.size(); ++i)
    {
        const auto* roll_convention = boundary_roll_convention(p, i, unadjusted.size());
        adjusted.push_back(
            roll_convention ? roll_convention->adjust(unadjusted[i]) : unadjusted[i]);
    }
    return adjusted;
}

/// The boundaries before equal adjusted dates were combined, and the index each one has
/// afterwards, a dropped one that of the boundary it joins. Empty if none was dropped.
struct combined_dates
{
    std::vector<date>        stated_;
    std::vector<std::size_t> kept_;
};

/// Strata combinePeriodsIfNecessary: of two consecutive boundaries that adjust to one date the
/// earlier is dropped, so a period that adjusts to nothing joins its neighbour. Boundaries that
/// all adjust to one date are left for the strict check.
/// Returns the stated boundaries and where each one went, or nothing if none is dropped.
combined_dates combine_equal_adjusted_periods(
    std::vector<date>& unadjusted, std::vector<date>& adjusted)
{
    combined_dates combined;
    if (adjusted.size() != unadjusted.size() || adjusted.front() == adjusted.back() ||
        std::adjacent_find(adjusted.begin(), adjusted.end()) == adjusted.end())
    {
        return combined;
    }
    combined.stated_ = unadjusted;
    combined.kept_.reserve(adjusted.size());
    std::size_t kept = 0;
    for (std::size_t i = 0; i < adjusted.size(); ++i)
    {
        combined.kept_.push_back(kept);
        if (i + 1 == adjusted.size() || adjusted[i] != adjusted[i + 1])
        {
            adjusted[kept]     = adjusted[i];
            unadjusted[kept++] = unadjusted[i];
        }
    }
    adjusted.resize(kept);
    unadjusted.resize(kept);
    return combined;
}

/// The conventions and dates @p owner holds, for one call.
schedule_inputs borrow(const schedule_parameters& owner)
{
    const auto part = [](const auto& optional) { return optional ? &*optional : nullptr; };
    return {.periods_                    = owner,
        .dates_                          = owner,
        .day_count_fraction_             = owner.day_count_fraction_.get(),
        .payments_                       = part(owner.payments_),
        .resets_                         = part(owner.resets_),
        .fx_resets_                      = part(owner.fx_resets_),
        .principal_exchanges_            = part(owner.principal_exchanges_),
        .initial_notional_known_         = owner.initial_notional_known_,
        .combine_equal_adjusted_periods_ = owner.combine_equal_adjusted_periods_,
        .stub_by_period_length_          = owner.stub_by_period_length_,
        .compounding_                    = owner.compounding_,
        .compounding_frequency_          = owner.compounding_frequency_,
        .max_periods_                    = owner.max_periods_};
}

/// A stated date without the convention that reads it is an error, never dropped.
void require_conventions(const schedule_inputs& p)
{
    const auto& dates = p.dates_;
    DATETIME_CHECK_VALUE(
        p.payments_ || (!dates.first_payment_date_ && !dates.last_regular_payment_date_ &&
                           dates.payment_reference_dates_.empty()),
        "Payment dates require a payment convention");
    DATETIME_CHECK_VALUE(
        p.resets_ || (dates.explicit_reset_dates_.empty() && !dates.initial_fixing_date_),
        "Reset and initial fixing dates require a reset convention");
    DATETIME_CHECK_VALUE(
        p.principal_exchanges_ || (!dates.initial_exchange_date_ && !dates.final_exchange_date_ &&
                                      dates.notional_change_dates_.empty()),
        "Exchange and notional change dates require a principal exchange convention");
    DATETIME_CHECK_VALUE(p.fx_resets_ || !p.initial_notional_known_,
        "A known initial notional requires an FX reset convention");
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

std::vector<date> schedule::generate_unadjusted_dates(const schedule_inputs& inputs)
{
    DATETIME_SCOPE("unadjusted");
    const auto& p = inputs;
    const auto [unadjusted_effective_date, unadjusted_termination_date] =
        schedule_detail::resolve_endpoints(p);
    DATETIME_CHECK_VALUE(valid(unadjusted_effective_date) && valid(unadjusted_termination_date),
        "Schedule requires valid effective and termination dates");
    DATETIME_CHECK_VALUE(unadjusted_effective_date < unadjusted_termination_date,
        "Effective date must precede termination date");
    DATETIME_CHECK_VALUE(
        p.max_periods_ > 0 &&
            p.max_periods_ < static_cast<std::size_t>(std::numeric_limits<int>::max()),
        "Schedule max_periods is out of range");
    DATETIME_CHECK_VALUE(p.periods_.stub_period_type_ == stub_period_type_enum::NONE ||
                             p.periods_.stub_period_type_ == stub_period_type_enum::SHORT_INITIAL ||
                             p.periods_.stub_period_type_ == stub_period_type_enum::LONG_INITIAL ||
                             p.periods_.stub_period_type_ == stub_period_type_enum::SHORT_FINAL ||
                             p.periods_.stub_period_type_ == stub_period_type_enum::LONG_FINAL,
        "Invalid schedule stub type");
    const auto start = p.dates_.first_period_start_date_.value_or(unadjusted_effective_date);
    DATETIME_CHECK_VALUE(valid(start) && start <= unadjusted_effective_date,
        "firstPeriodStartDate must not follow effectiveDate");
    const auto regular_start = p.dates_.first_regular_period_start_date_.value_or(start);
    const auto regular_end =
        p.dates_.last_regular_period_end_date_.value_or(unadjusted_termination_date);
    DATETIME_CHECK_VALUE(valid(regular_start) && valid(regular_end) && start <= regular_start &&
                             regular_start < regular_end &&
                             regular_end <= unadjusted_termination_date,
        "Regular schedule boundaries must lie within the accrual range");
    DATETIME_CHECK_VALUE(!p.dates_.first_regular_period_start_date_ || regular_start > start,
        "firstRegularPeriodStartDate must define an initial stub");
    DATETIME_CHECK_VALUE(
        !p.dates_.last_regular_period_end_date_ || regular_end < unadjusted_termination_date,
        "lastRegularPeriodEndDate must define a final stub");
    const bool explicit_stubs =
        p.dates_.first_regular_period_start_date_ || p.dates_.last_regular_period_end_date_;
    DATETIME_CHECK_VALUE(
        !explicit_stubs || p.periods_.stub_period_type_ == stub_period_type_enum::NONE,
        "Choose explicit regular boundaries or stubPeriodType, not both");
    if (!p.dates_.explicit_unadjusted_dates_.empty())
    {
        const auto& dates = p.dates_.explicit_unadjusted_dates_;
        DATETIME_CHECK_VALUE(dates.size() >= 2 && dates.size() - 1 <= p.max_periods_,
            "Explicit accrual dates exceed the period limit or have no period");
        DATETIME_CHECK_VALUE(dates.front() == start && dates.back() == unadjusted_termination_date,
            "Explicit accrual dates must match schedule endpoints");
        for (std::size_t i = 0; i < dates.size(); ++i)
        {
            DATETIME_CHECK_VALUE(valid(dates[i]) && (i == 0 || dates[i] > dates[i - 1]),
                "Explicit accrual dates must be valid and strictly increasing");
        }
        return dates;
    }
    if (!p.periods_.calculation_period_frequency_)
    {
        DATETIME_CHECK_VALUE(
            !explicit_stubs && p.periods_.stub_period_type_ == stub_period_type_enum::NONE &&
                (!p.periods_.roll_convention_ || p.periods_.roll_convention_->is_unadjusted()),
            "Term frequency cannot have regular roll or stub terms");
        return {start, unadjusted_termination_date};
    }
    return schedule_detail::generate_grid({start,
        unadjusted_termination_date,
        p.dates_.first_regular_period_start_date_,
        p.dates_.last_regular_period_end_date_,
        &*p.periods_.calculation_period_frequency_,
        p.periods_.roll_convention_.get(),
        p.periods_.stub_period_type_,
        p.max_periods_});
}

std::vector<date> schedule_detail::generate_grid(const grid_terms& p)
{
    DATETIME_CHECK_VALUE(
        valid(p.start_) && valid(p.end_), "Date reference resolves to an invalid date");
    DATETIME_CHECK_VALUE(p.start_ < p.end_, "Effective date must precede termination date");
    const auto regular_start = p.regular_start_.value_or(p.start_);
    const auto regular_end   = p.regular_end_.value_or(p.end_);
    DATETIME_CHECK_VALUE(valid(regular_start) && valid(regular_end) && p.start_ <= regular_start &&
                             regular_start < regular_end && regular_end <= p.end_,
        "Regular schedule boundaries must lie within the accrual range");
    DATETIME_CHECK_VALUE(!p.regular_start_ || regular_start > p.start_,
        "firstRegularPeriodStartDate must define an initial stub");
    DATETIME_CHECK_VALUE(!p.regular_end_ || regular_end < p.end_,
        "lastRegularPeriodEndDate must define a final stub");
    DATETIME_CHECK_VALUE(
        (!p.regular_start_ && !p.regular_end_) || p.stub_ == stub_period_type_enum::NONE,
        "Choose explicit regular boundaries or stubPeriodType, not both");
    auto dates = grid(regular_start,
        regular_end,
        frequency(*p.frequency_),
        p.roll_convention_,
        p.stub_,
        p.max_periods_);
    if (regular_start != p.start_)
    {
        dates.insert(dates.begin(), p.start_);
    }
    if (regular_end != p.end_)
    {
        dates.push_back(p.end_);
    }
    DATETIME_CHECK_VALUE(dates.size() - 1 <= p.max_periods_, "Schedule exceeds max_periods");
    return dates;
}

schedule schedule::with_rate_periods(std::vector<rate_schedule> rates) &&
{
    DATETIME_SCOPE("attach_rates");
    DATETIME_CHECK_VALUE(
        rates.size() == periods_.size(), "Expected one rate schedule per coupon period");
    rates_ = std::move(rates);
    return std::move(*this);
}

std::vector<date> schedule::generate_unadjusted_dates(const schedule_parameters& parameters)
{
    return generate_unadjusted_dates(borrow(parameters));
}

schedule::schedule(const schedule_parameters& parameters) : schedule(borrow(parameters)) {}

schedule::schedule(const schedule_inputs& inputs)
    : trade_date_(inputs.dates_.trade_date_), value_date_(inputs.dates_.value_date_)
{
    DATETIME_SCOPE("schedule");
    const auto&    p             = inputs;
    auto           unadjusted    = generate_unadjusted_dates(p);
    auto           adjusted      = adjusted_boundaries(p, unadjusted);
    bool           initial_named = p.dates_.first_regular_period_start_date_.has_value();
    bool           final_named   = p.dates_.last_regular_period_end_date_.has_value();
    combined_dates combined;
    if (p.combine_equal_adjusted_periods_)
    {
        combined = combine_equal_adjusted_periods(unadjusted, adjusted);
    }
    if (!combined.kept_.empty())
    {
        const auto interior = [&](const std::optional<date>& boundary)
        {
            return boundary && *boundary > unadjusted.front() && *boundary < unadjusted.back() &&
                   std::binary_search(unadjusted.begin(), unadjusted.end(), *boundary);
        };
        initial_named = interior(p.dates_.first_regular_period_start_date_);
        final_named   = interior(p.dates_.last_regular_period_end_date_);
    }
    DATETIME_CHECK_VALUE((!p.fx_resets_ && !p.principal_exchanges_) || p.payments_ != nullptr,
        "FX resets and principal exchanges require payment dates");
    if (p.fx_resets_)
    {
        validate_relative_to(p.fx_resets_->fixing_relative_to_);
    }
    require_conventions(p);

    auto do_adjust = [](const business_day_convention* roll_convention, const date& d) -> date
    { return roll_convention ? roll_convention->adjust(d) : d; };

    DATETIME_CHECK_VALUE(adjusted.size() == unadjusted.size(),
        "Explicit adjusted dates must match the unadjusted boundary count");
    for (std::size_t i = 0; i < adjusted.size(); ++i)
    {
        DATETIME_CHECK_VALUE(valid(adjusted[i]) && (i == 0 || adjusted[i] > adjusted[i - 1]),
            "Adjusted accrual boundaries must remain strictly increasing");
    }

    const day_count_fraction* counter = p.day_count_fraction_;
    periods_.reserve(unadjusted.size() - 1);
    const auto  step            = p.periods_.calculation_period_frequency_
                                      ? std::optional(frequency(*p.periods_.calculation_period_frequency_))
                                      : std::nullopt;
    const auto* roll_convention = p.periods_.roll_convention_.get();
    // Whether each boundary is a fixed point of the roll; shared by the periods it separates.
    bool start_rolled =
        step && do_adjust(roll_convention, unadjusted.front()) == unadjusted.front();
    for (std::size_t i = 0; i + 1 < unadjusted.size(); ++i)
    {
        auto& period                  = periods_.emplace_back();
        period.unadjusted_start_date_ = unadjusted[i];
        period.unadjusted_end_date_   = unadjusted[i + 1];
        period.adjusted_start_date_   = adjusted[i];
        period.adjusted_end_date_     = adjusted[i + 1];
        if (step)
        {
            const auto length = [&](const date& from, int sign)
            {
                return step->months_ ? from.add_months(sign * step->count_)
                                     : from + date::days{sign * step->count_};
            };
            const auto matches = [&](const date& candidate, const date& expected)
            {
                // An unrolled candidate that is already the boundary needs no second roll.
                return valid(candidate) && do_adjust(roll_convention, candidate) == expected;
            };
            const bool end_rolled = do_adjust(roll_convention, period.unadjusted_end_date_) ==
                                    period.unadjusted_end_date_;
            const auto forward         = length(period.unadjusted_start_date_, 1);
            const bool forward_matches = forward == period.unadjusted_end_date_
                                             ? end_rolled
                                             : matches(forward, period.unadjusted_end_date_);
            const bool named_stub =
                (i == 0 && initial_named) || (i + 2 == unadjusted.size() && final_named);
            const bool by_length = p.stub_by_period_length_;
            // Only a length override, or a failed forward match, needs the backward step.
            bool backward_matches = false;
            if (!forward_matches || (by_length && (named_stub || !start_rolled || !end_rolled)))
            {
                const auto backward = length(period.unadjusted_end_date_, -1);
                backward_matches    = backward == period.unadjusted_start_date_
                                          ? start_rolled
                                          : matches(backward, period.unadjusted_start_date_);
            }
            period.is_stub_ = (!forward_matches && !backward_matches) || !start_rolled ||
                              !end_rolled || named_stub;
            if (by_length && forward_matches && backward_matches)
            {
                period.is_stub_ = false;
            }
            start_rolled = end_rolled;
        }
        if (counter)
        {
            period.year_fraction_ = schedule_detail::year_fraction(p,
                p.periods_.calculation_period_frequency_,
                period,
                i == 0,
                p.periods_.use_adjusted_dates_for_day_count_ ? adjusted.back() : unadjusted.back());
        }
    }
    rates_.resize(periods_.size());
    schedule_detail::build_resets(p, periods_);
    if (p.payments_)
    {
        const auto& payment = *p.payments_;
        const auto  groups  = schedule_detail::payment_groups(
            p, combined.kept_.empty() ? unadjusted : combined.stated_, combined.kept_, periods_);
        payments_.reserve(groups.size());
        DATETIME_CHECK_VALUE(p.dates_.payment_reference_dates_.empty() ||
                                 p.dates_.payment_reference_dates_.size() == groups.size(),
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
                if (p.dates_.payment_reference_dates_.empty())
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
                DATETIME_CHECK_VALUE(!p.dates_.payment_reference_dates_.empty(),
                    "Payment anchor reference is unresolved");
                base = p.dates_.payment_reference_dates_[payments_.size()];
                break;
            default:
                DATETIME_THROW_VALUE("Invalid payment relative-to value");
            }
            DATETIME_CHECK_VALUE(valid(base), "Invalid payment anchor date");
            const auto offset_base =
                payment.payment_calendar_offset_ ? base + *payment.payment_calendar_offset_ : base;
            const auto payment_date =
                do_adjust(payment.payment_dates_roll_convention_.get(), offset_base);
            const auto                 index = payments_.size();
            payment_calculation_period output;
            output.first_period_ = first;
            output.period_count_ = group;
            output.payment_date_ = payment_date;
            if (p.fx_resets_ &&
                p.fx_resets_->frequency_ == fx_reset_frequency_enum::PAYMENT_PERIOD &&
                !(index == 0 && p.initial_notional_known_))
            {
                const auto& fx = *p.fx_resets_;
                const auto  anchor =
                    fx.fixing_relative_to_ == pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                         ? periods_[first].adjusted_start_date_
                         : periods_[first + group - 1].adjusted_end_date_;
                output.fx_fixing_date_ = do_adjust(fx.fixing_roll_convention_.get(), anchor);
                DATETIME_CHECK_VALUE(
                    valid(*output.fx_fixing_date_), "FX fixing date is out of range");
            }
            DATETIME_CHECK_VALUE(valid(payment_date), "Payment date is out of range");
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
