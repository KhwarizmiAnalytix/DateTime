// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// DateTime against OpenGamma Strata 2.12.78: the values and the speed of every case, which
// xbench compares with the files of Testing/Reference/xbench/cpp. Those files hold Strata's
// results; Testing/Reference/xbench/inputs holds only what the cases are given.
// Testing/Python/regression_datetime.py runs the day_count and business_day cases too.
#include "Testing/schedule_terms.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "calendar/calendar.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "day_count_fraction/day_count_fraction_enum.h"
#include "schedule/schedule.h"

#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <xbench/xbench.h>

namespace datetime::regression
{
enum class calendar_id_enum : int
{
#define INPUT_CALENDAR(name, weekend, ...) name,
#include "Testing/Reference/xbench/inputs/calendars.inc"
#undef INPUT_CALENDAR
};

enum class roll_operation_enum : int
{
    ADJUST,
    NEXT,
    PREVIOUS
};
}  // namespace datetime::regression

namespace
{
namespace dt = datetime;
using dt::regression::calendar_id_enum;
using dt::regression::roll_operation_enum;

dt::date unpack(int packed)
{
    return {packed / 10000, packed / 100 % 100, packed % 100};
}

int pack(const dt::date& value)
{
    return value.year() * 10000 + value.month() * 100 + value.day();
}

dt::ptr_const<dt::calendar> make_calendar(
    dt::weekend_enum weekend, std::initializer_list<int> holidays = {})
{
    std::vector<dt::date> dates;
    dates.reserve(holidays.size());
    for (const int holiday : holidays)
    {
        dates.push_back(unpack(holiday));
    }
    return dt::util::make_ptr_const<dt::calendar_single>(weekend, dates);
}

const dt::ptr_const<dt::calendar>& reference_calendar(calendar_id_enum id)
{
    static const std::array calendars{
#define INPUT_CALENDAR(name, weekend, ...) make_calendar(dt::weekend_enum::weekend, {__VA_ARGS__}),
#include "Testing/Reference/xbench/inputs/calendars.inc"
#undef INPUT_CALENDAR
    };
    return calendars.at(static_cast<std::size_t>(id));
}

// The rows of one convention, with a rule for each of its calendars.
template <class Rule, class Input> struct rule_cases
{
    std::map<calendar_id_enum, Rule>                rules_;
    std::vector<std::pair<const Rule*, Input>> rows_;
};

struct day_count_row
{
    std::string_view            name_;
    dt::day_count_fraction_enum convention_;
    calendar_id_enum                 calendar_;
    int                         start_;
    int                         end_;
};

constexpr day_count_row kDayCountRows[] = {
#define INPUT_DAY_COUNT(convention, calendar, start, end)                                          \
    {#convention, dt::day_count_fraction_enum::convention, calendar_id_enum::calendar, start, end},
#include "Testing/Reference/xbench/inputs/day_counts.inc"
#undef INPUT_DAY_COUNT
};

struct business_day_row
{
    std::string_view                 name_;
    dt::business_day_convention_enum convention_;
    calendar_id_enum                      calendar_;
    int                              input_;
};

constexpr business_day_row kBusinessDayRows[] = {
#define INPUT_BUSINESS_DAY(convention, calendar, input)                                            \
    {#convention, dt::business_day_convention_enum::convention, calendar_id_enum::calendar, input},
#include "Testing/Reference/xbench/inputs/business_days.inc"
#undef INPUT_BUSINESS_DAY
};

void run_day_counts(xbench::runner& bench)
{
    using cases = rule_cases<dt::day_count_fraction, std::pair<dt::date, dt::date>>;
    std::map<std::string_view, cases> conventions;
    for (const auto& row : kDayCountRows)
    {
        auto&       group = conventions[row.name_];
        const auto& rule =
            group.rules_
                .try_emplace(row.calendar_, row.convention_, reference_calendar(row.calendar_))
                .first->second;
        group.rows_.push_back({&rule, {unpack(row.start_), unpack(row.end_)}});
    }
    for (const auto& [name, group] : conventions)
    {
        bench.run("day_count/" + std::string(name),
            [&rows = group.rows_]
            {
                std::vector<double> fractions;
                fractions.reserve(rows.size());
                for (const auto& [rule, period] : rows)
                {
                    fractions.push_back(rule->fraction(period.first, period.second));
                }
                return fractions;
            });
    }
}

void run_business_days(xbench::runner& bench)
{
    using cases = rule_cases<dt::business_day_convention_from_convention, dt::date>;
    std::map<std::string_view, cases> conventions;
    for (const auto& row : kBusinessDayRows)
    {
        auto&       group = conventions[row.name_];
        const auto& rule =
            group.rules_
                .try_emplace(row.calendar_, row.convention_, reference_calendar(row.calendar_))
                .first->second;
        group.rows_.emplace_back(&rule, unpack(row.input_));
    }
    for (const auto& [name, group] : conventions)
    {
        bench.run("business_day/" + std::string(name),
            [&rows = group.rows_]
            {
                std::vector<dt::date> dates;
                dates.reserve(rows.size());
                for (const auto& [rule, date] : rows)
                {
                    dates.push_back(rule->adjust(date));
                }
                // A view: the dates become numbers when written, outside the timing.
                return std::move(dates) | std::views::transform(pack);
            });
    }
}

struct roll_row
{
    std::string_view                 name_;
    dt::business_day_convention_enum convention_;
    roll_operation_enum                   operation_;
    const char*                      frequency_;
    int                              input_;
};

constexpr roll_row kRollRows[] = {
#define INPUT_CENTER(...)
#define INPUT_ROLL(convention, operation, frequency, input)                                        \
    {#convention,                                                                                  \
        dt::business_day_convention_enum::convention,                                              \
        roll_operation_enum::operation,                                                                 \
        frequency,                                                                                 \
        input},
#include "Testing/Reference/xbench/inputs/rolls.inc"
#undef INPUT_ROLL
#undef INPUT_CENTER
};

// IMMCAD and IMMAUD read registered calendars: give them the holidays that Strata uses.
void register_centers()
{
    std::map<std::string, std::vector<dt::date>> centers;
    const auto add = [&centers](const char* name, std::initializer_list<int> holidays)
    {
        for (const int holiday : holidays)
        {
            centers[name].push_back(unpack(holiday));
        }
    };
#define INPUT_CENTER(name, ...) add(#name, {__VA_ARGS__});
#define INPUT_ROLL(...)
#include "Testing/Reference/xbench/inputs/rolls.inc"
#undef INPUT_ROLL
#undef INPUT_CENTER
    for (const auto& [name, holidays] : centers)
    {
        dt::calendar_registry::register_calendar(name,
            dt::util::make_ptr_const<dt::calendar_single>(
                dt::weekend_enum::SATURDAY_SUNDAY, holidays));
    }
}

// One roll convention: the dates that `function` gives for each row of an operation.
template <class F>
auto roll_dates(const std::vector<std::pair<dt::date, dt::tenor>>& rows, F function)
{
    return [&rows, function]
    {
        std::vector<dt::date> dates;
        dates.reserve(rows.size());
        for (const auto& [date, step] : rows)
        {
            dates.push_back(function(date, step));
        }
        return std::move(dates) | std::views::transform(pack);
    };
}

void run_rolls(xbench::runner& bench)
{
    register_centers();
    using rows = std::vector<std::pair<dt::date, dt::tenor>>;
    std::map<std::string_view, std::map<roll_operation_enum, rows>>              cases;
    std::map<std::string_view, dt::business_day_convention_from_convention> rules;
    for (const auto& row : kRollRows)
    {
        rules.try_emplace(row.name_, row.convention_);
        const bool step = row.operation_ != roll_operation_enum::ADJUST;
        cases[row.name_][row.operation_].emplace_back(
            unpack(row.input_), step ? dt::tenor(row.frequency_) : dt::tenor());
    }
    for (const auto& [name, operations] : cases)
    {
        const auto&       rule   = rules.at(name);
        const std::string suffix = "/" + std::string(name);
        bench.run("roll_adjust" + suffix,
            roll_dates(operations.at(roll_operation_enum::ADJUST),
                [&rule](const dt::date& date, const dt::tenor&) { return rule.adjust(date); }));
        bench.run("roll_next" + suffix,
            roll_dates(operations.at(roll_operation_enum::NEXT),
                [&rule](const dt::date& date, const dt::tenor& step)
                { return rule.next(date, step); }));
        bench.run("roll_previous" + suffix,
            roll_dates(operations.at(roll_operation_enum::PREVIOUS),
                [&rule](const dt::date& date, const dt::tenor& step)
                { return rule.previous(date, step); }));
    }
}

// Business days of a calendar: `shift_` days from `start_`, or those in [start_, end_).
struct business_day_count_row
{
    std::string_view name_;
    calendar_id_enum      calendar_;
    int              start_;
    int              shift_;
    int              end_;
};

constexpr business_day_count_row kShiftRows[] = {
#define INPUT_SHIFT(calendar, start, days) {#calendar, calendar_id_enum::calendar, start, days, 0},
#define INPUT_COUNT(...)
#include "Testing/Reference/xbench/inputs/business_day_counts.inc"
#undef INPUT_COUNT
#undef INPUT_SHIFT
};

constexpr business_day_count_row kCountRows[] = {
#define INPUT_SHIFT(...)
#define INPUT_COUNT(calendar, start, end) {#calendar, calendar_id_enum::calendar, start, 0, end},
#include "Testing/Reference/xbench/inputs/business_day_counts.inc"
#undef INPUT_COUNT
#undef INPUT_SHIFT
};

void run_calendars(xbench::runner& bench)
{
    std::map<std::string_view, calendar_id_enum>                                calendars;
    std::map<std::string_view, std::vector<std::pair<dt::date, int>>>      shifts;
    std::map<std::string_view, std::vector<std::pair<dt::date, dt::date>>> counts;
    for (const auto& row : kShiftRows)
    {
        calendars.try_emplace(row.name_, row.calendar_);
        shifts[row.name_].emplace_back(unpack(row.start_), row.shift_);
    }
    for (const auto& row : kCountRows)
    {
        counts[row.name_].emplace_back(unpack(row.start_), unpack(row.end_));
    }
    for (const auto& [name, id] : calendars)
    {
        const dt::calendar& calendar = *reference_calendar(id);
        bench.run("business_day_shift/" + std::string(name),
            [&calendar, &rows = shifts.at(name)]
            {
                std::vector<dt::date> dates;
                dates.reserve(rows.size());
                for (const auto& [date, days] : rows)
                {
                    dates.push_back(calendar.add_business_days(date, days));
                }
                return std::move(dates) | std::views::transform(pack);
            });
        bench.run("business_day_count/" + std::string(name),
            [&calendar, &rows = counts.at(name)]
            {
                std::vector<int> result;
                result.reserve(rows.size());
                for (const auto& [start, end] : rows)
                {
                    result.push_back(calendar.number_of_business_days(start, end));
                }
                return result;
            });
    }
}

// Named columns of a schedule: dates as yyyymmdd, 0 for a date it does not have. Dates and
// indices are far below 2^53, so a double holds them exactly.
using columns = std::vector<std::pair<std::string, std::vector<double>>>;

double number(const dt::date& value)
{
    return pack(value);
}

double number(const std::optional<dt::date>& value)
{
    return value ? pack(*value) : 0;
}

template <class T> double number(const T& value)
{
    return static_cast<double>(value);
}

// An index: 0 is one, so -1 says that there is none.
double number(const std::optional<std::size_t>& value)
{
    return value ? static_cast<double>(*value) : -1;
}

template <class Rows, class Field>
void add_column(columns& result, const char* name, const Rows& rows, Field field)
{
    auto& [label, values] = result.emplace_back(name, std::vector<double>{});
    for (const auto& row : rows)
    {
        values.push_back(number(std::invoke(field, row)));
    }
}

std::optional<dt::date> first_reset(const dt::calculation_period& period)
{
    return period.reset_periods_.empty() ? std::nullopt
                                         : std::optional(period.reset_periods_.front().reset_date_);
}

std::optional<dt::date> first_fixing(const dt::calculation_period& period)
{
    return period.reset_periods_.empty()
               ? std::nullopt
               : std::optional(period.reset_periods_.front().fixing_date_);
}

columns swap_columns(const dt::schedule& value, const dt::testing::schedule_terms& /*parameters*/)
{
    using period = dt::calculation_period;
    columns     result;
    const auto& periods = value.periods();
    add_column(result, "unadjusted_start", periods, &period::unadjusted_start_date_);
    add_column(result, "unadjusted_end", periods, &period::unadjusted_end_date_);
    add_column(result, "adjusted_start", periods, &period::adjusted_start_date_);
    add_column(result, "adjusted_end", periods, &period::adjusted_end_date_);
    add_column(result, "reset", periods, first_reset);
    add_column(result, "fixing", periods, first_fixing);
    add_column(result, "payment_index", periods, &period::payment_index_);
    add_column(result, "year_fraction", periods, &period::year_fraction_);
    add_column(result, "payment", value.payments(), &dt::payment_calculation_period::payment_date_);
    return result;
}

columns fx_columns(const dt::schedule& value, const dt::testing::schedule_terms& parameters)
{
    using period   = dt::calculation_period;
    using payment  = dt::payment_calculation_period;
    using exchange = dt::principal_exchange;
    columns     result;
    const auto& periods   = value.periods();
    const auto& payments  = value.payments();
    const auto& exchanges = value.principal_exchanges();
    // The accrual boundary that the FX fixing is offset from: the schedule keeps the fixing only.
    const auto fx_anchor = [&](const payment& paid) -> std::optional<dt::date>
    {
        if (!paid.fx_fixing_date_)
        {
            return std::nullopt;
        }
        return parameters.fx_resets_->fixing_relative_to_ ==
                       dt::pay_relative_to_enum::CALCULATION_PERIOD_START_DATE
                   ? periods[paid.first_period_].adjusted_start_date_
                   : periods[paid.first_period_ + paid.period_count_ - 1].adjusted_end_date_;
    };
    add_column(result, "accrual_start", periods, &period::adjusted_start_date_);
    add_column(result, "accrual_end", periods, &period::adjusted_end_date_);
    add_column(result, "accrual_fixing", periods, first_fixing);
    add_column(result, "accrual_payment_index", periods, &period::payment_index_);
    add_column(result, "payment_first_period", payments, &payment::first_period_);
    add_column(result, "payment_period_count", payments, &payment::period_count_);
    add_column(result, "payment", payments, &payment::payment_date_);
    add_column(result, "payment_fx_reset", payments, fx_anchor);
    add_column(result, "payment_fx_fixing", payments, &payment::fx_fixing_date_);
    add_column(result, "exchange_payment_index", exchanges, &exchange::payment_index_);
    add_column(result, "exchange_type", exchanges, &exchange::type_);
    add_column(result, "exchange", exchanges, &exchange::payment_date_);
    add_column(result, "exchange_fx_fixing", exchanges, &exchange::fx_fixing_date_);
    return result;
}

// A schedule that xbench records as its columns. They are made when it is written, so that the
// timing covers the schedule alone.
class recorded_schedule
{
public:
    using writer = columns (*)(const dt::schedule&, const dt::testing::schedule_terms&);

    // parameters must outlive the record.
    recorded_schedule(const dt::testing::schedule_terms& parameters, writer to_columns)
        : value_(dt::testing::make_schedule(parameters)), parameters_(&parameters),
          to_columns_(to_columns)
    {
    }

    auto begin() const
    {
        columns_ = to_columns_(value_, *parameters_);
        return columns_.cbegin();
    }

    auto end() const { return columns_.cend(); }

private:
    dt::schedule                       value_;
    const dt::testing::schedule_terms* parameters_;
    writer                             to_columns_;
    mutable columns                    columns_;
};

dt::ptr_const<dt::business_day_convention> shift(
    int days, const dt::ptr_const<dt::calendar>& calendar)
{
    return dt::util::make_ptr_const<dt::business_day_convention_offset>(
        dt::tenor(days, dt::tenor_unit_enum::BUSINESS_DAY), calendar);
}

dt::ptr_const<dt::business_day_convention> adjust(
    dt::business_day_convention_enum convention, const dt::ptr_const<dt::calendar>& calendar)
{
    return dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        convention, calendar);
}

dt::ptr_const<dt::business_day_convention> roll(const std::string& name)
{
    if (name == "NONE")
    {
        return nullptr;
    }
    // Weekdays and days of the month are written in parentheses, "(MON)" and "(15)".
    const bool month_rule = name == "EOM" || name.starts_with("IMM");
    return dt::business_day_convention::from_string(month_rule ? name : "(" + name + ")");
}

void run_swap_schedule(xbench::runner& bench,
    const std::string&                 name,
    int                                start,
    int                                end,
    const std::string&                 frequency,
    const std::string&                 roll_name,
    dt::stub_period_type_enum          stub,
    int                                first_regular,
    int                                last_regular,
    dt::business_day_convention_enum   adjustment)
{
    static const auto           weekends = make_calendar(dt::weekend_enum::SATURDAY_SUNDAY);
    dt::testing::schedule_terms p;
    p.effective_date_   = unpack(start);
    p.termination_date_ = unpack(end);
    if (frequency != "T")
    {
        p.calculation_period_frequency_ = dt::tenor(frequency);
    }
    p.roll_convention_  = roll(roll_name);
    p.stub_period_type_ = stub;
    if (first_regular != 0)
    {
        p.first_regular_period_start_date_ = unpack(first_regular);
    }
    if (last_regular != 0)
    {
        p.last_regular_period_end_date_ = unpack(last_regular);
    }
    p.calculation_period_dates_roll_convention_ = adjust(adjustment, weekends);
    p.day_count_fraction_ =
        dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ACT_360);
    p.payments_.emplace().payment_dates_roll_convention_ = shift(2, weekends);
    p.resets_.emplace().fixing_roll_convention_          = shift(-2, weekends);
    bench.run("swap_schedule/" + name, [&p] { return recorded_schedule(p, swap_columns); });
}

void run_fx_schedule(xbench::runner& bench,
    const std::string&               name,
    int                              start,
    int                              end,
    const std::string&               accrual,
    const std::string&               payment,
    dt::stub_period_type_enum        stub,
    bool                             end_fixing,
    int                              lag,
    bool                             business_days,
    bool                             known,
    unsigned                         flags,
    bool                             pay_at_start,
    bool                             fx)
{
    using enum dt::pay_relative_to_enum;
    using enum dt::weekend_enum;
    constexpr auto              kFollowing  = dt::business_day_convention_enum::FOLLOWING;
    static const auto           accrual_cal = make_calendar(SATURDAY_SUNDAY, {20240401});
    static const auto           payment_cal = make_calendar(SATURDAY_SUNDAY, {20240502, 20240702});
    static const auto           fx_cal      = make_calendar(FRIDAY_SATURDAY, {20240129, 20240429});
    static const auto           all_days    = make_calendar(NONE);
    dt::testing::schedule_terms p;
    p.effective_date_                           = unpack(start);
    p.termination_date_                         = unpack(end);
    p.calculation_period_frequency_             = dt::tenor(accrual);
    p.roll_convention_                          = roll("EOM");
    p.stub_period_type_                         = stub;
    p.calculation_period_dates_roll_convention_ = adjust(kFollowing, accrual_cal);

    auto& payments = p.payments_.emplace();
    if (payment == "T")
    {
        payments.payment_term_ = true;
    }
    else
    {
        payments.payment_frequency_ = dt::tenor(payment);
    }
    payments.pay_relative_to_ =
        pay_at_start ? CALCULATION_PERIOD_START_DATE : CALCULATION_PERIOD_END_DATE;
    payments.payment_dates_roll_convention_     = shift(2, payment_cal);
    p.resets_.emplace().fixing_roll_convention_ = shift(-1, accrual_cal);
    if (fx)
    {
        auto& resets = p.fx_resets_.emplace();
        resets.fixing_relative_to_ =
            end_fixing ? CALCULATION_PERIOD_END_DATE : CALCULATION_PERIOD_START_DATE;
        resets.fixing_roll_convention_ = dt::business_day_convention_sequence::compose(
            shift(lag, business_days ? fx_cal : all_days), adjust(kFollowing, fx_cal));
        p.initial_notional_known_ = known;
    }
    auto& exchanges                  = p.principal_exchanges_.emplace();
    exchanges.initial_exchange_      = (flags & 1U) != 0;
    exchanges.intermediate_exchange_ = (flags & 2U) != 0;
    exchanges.final_exchange_        = (flags & 4U) != 0;
    bench.run("fx_schedule/" + name, [&p] { return recorded_schedule(p, fx_columns); });
}

void run_schedules(xbench::runner& bench)
{
#define INPUT_SCHEDULE(name, start, end, frequency, roll, stub, first, last, adjustment)           \
    run_swap_schedule(bench,                                                                       \
        #name,                                                                                     \
        start,                                                                                     \
        end,                                                                                       \
        frequency,                                                                                 \
        roll,                                                                                      \
        dt::stub_period_type_enum::stub,                                                           \
        first,                                                                                     \
        last,                                                                                      \
        dt::business_day_convention_enum::adjustment);
#include "Testing/Reference/xbench/inputs/schedules.inc"
#undef INPUT_SCHEDULE

#define INPUT_FX_SCHEDULE(name, start, end, accrual, payment, stub, ...)                           \
    run_fx_schedule(                                                                               \
        bench, #name, start, end, accrual, payment, dt::stub_period_type_enum::stub, __VA_ARGS__);
#include "Testing/Reference/xbench/inputs/fx_schedules.inc"
#undef INPUT_FX_SCHEDULE
}
}  // namespace

// An exception ends the program with an error, which `xbench run` reports.
// NOLINTNEXTLINE(bugprone-exception-escape)
int main()
{
    xbench::runner bench("datetime", "cpp");
    run_day_counts(bench);
    run_business_days(bench);
    run_rolls(bench);
    run_calendars(bench);
    run_schedules(bench);
    bench.write();
}
