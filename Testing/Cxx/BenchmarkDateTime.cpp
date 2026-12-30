// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Standalone release benchmark. See docs/performance-review.md for build and run commands.
// An argument runs one part: "calendars", "portfolio" or "core"; none runs all.
#include "business_day_convention/business_day_convention_from_convention.h"
#include "calendar/calendar_bounded.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/schedule.h"
#include "schedule_terms.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif
using namespace datetime;
using timer = std::chrono::steady_clock;

// Replacing the global operator new also counts the library's allocations, except on
// Windows, where a DLL keeps its own.
namespace
{
std::atomic<std::size_t> allocation_count{0};
std::atomic<std::size_t> allocation_bytes{0};
}  // namespace
void* operator new(std::size_t size)
{
    allocation_count.fetch_add(1, std::memory_order_relaxed);
    allocation_bytes.fetch_add(size, std::memory_order_relaxed);
    if (void* p = std::malloc(size == 0 ? 1 : size))
    {
        return p;
    }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept
{
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept
{
    std::free(p);
}

template <class F> void measure(const std::string& label, F f)
{
    std::vector<double> samples;
    samples.reserve(7);
    size_t sum = 0;
    auto   run = [&](int n)
    {
        auto t = timer::now();
        for (int i = 0; i < n; ++i)
        {
            sum += size_t(f(i));
        }
        return std::chrono::duration<double, std::nano>(timer::now() - t).count();
    };
    int n = 1;
    while (run(n) < 6000000)
    {
        n *= 2;
    }
    for (int j = 0; j < 7; ++j)
    {
        samples.push_back(run(n) / n);
    }
    std::sort(samples.begin(), samples.end());
    std::cout << label << " " << samples[3] << " ns [" << samples.front() << "," << samples.back()
              << "] n=" << n << " sum=" << sum << '\n';
}
namespace
{
// Calls and bytes that one call of @p f allocates.
template <class F> void allocations(const std::string& label, const F& f, std::size_t rows = 0)
{
    const auto count = allocation_count.load();
    const auto bytes = allocation_bytes.load();
    const auto start = timer::now();
    const auto sum   = static_cast<std::size_t>(f(0));
    const auto ns    = std::chrono::duration<double, std::nano>(timer::now() - start).count();
    std::cout << label << " allocations " << allocation_count.load() - count << " bytes "
              << allocation_bytes.load() - bytes << " once_ns " << ns;
    if (rows != 0)
    {
        std::cout << " rows " << rows << " ns_per_row " << ns / static_cast<double>(rows);
    }
    std::cout << " sum=" << sum << '\n';
}

using calendar_ptr = ptr_const<calendar>;

// Holidays on one day of every month from 1925 to 2180: more than 100 years on either
// side of the dates the matrix asks about.
calendar_ptr monthly_calendar(weekend_enum weekend, int day)
{
    std::vector<date> holidays;
    for (int y = 1925; y <= 2180; ++y)
    {
        for (int m = 1; m <= 12; ++m)
        {
            holidays.emplace_back(y, m, day);
        }
    }
    return std::make_shared<calendar_single>(weekend, holidays);
}

calendar_ptr covered(const calendar_ptr& c)
{
    return std::make_shared<calendar_bounded>(c, date(1925, 1, 1), date(2180, 12, 31));
}

calendar_ptr all_of(std::vector<calendar_ptr> members)
{
    return std::make_shared<calendar_sequence>(std::move(members));
}

calendar_ptr any_of(std::vector<calendar_ptr> members)
{
    return std::make_shared<calendar_union>(std::move(members));
}

int calendar_matrix()
{
    const auto a = monthly_calendar(weekend_enum::SATURDAY_SUNDAY, 1);
    const auto b = monthly_calendar(weekend_enum::SATURDAY_SUNDAY, 15);
    const auto c = monthly_calendar(weekend_enum::FRIDAY_SATURDAY, 9);
    const auto A = covered(a), B = covered(b), C = covered(c);

    struct shape
    {
        std::string  name_;
        calendar_ptr plain_;
        calendar_ptr bounded_;
    };
    const std::vector<shape> shapes{
        {"single", a, A},
        {"sequence2", all_of({a, b}), all_of({A, B})},
        {"union2", any_of({a, b}), any_of({A, B})},
        {"sequence2 mixed weekends", all_of({a, c}), all_of({A, C})},
        {"union2 mixed weekends", any_of({a, c}), any_of({A, C})},
        {"sequence3", all_of({a, b, c}), all_of({A, B, C})},
        {"bounded sequence2", all_of({a, b}), covered(all_of({a, b}))},
        {"nested", all_of({any_of({a, b}), c}), all_of({any_of({A, B}), C})},
        {"union of sequence", any_of({all_of({a, b}), c}), any_of({all_of({A, B}), C})},
    };
    const date start(2026, 1, 2);
    for (const auto& s : shapes)
    {
        for (const auto& [label, days] : {std::pair<const char*, int>{"1d", 1},
                 {"1m", 31},
                 {"1y", 365},
                 {"10y", 3653},
                 {"30y", 10957},
                 {"100y", 36525}})
        {
            for (int i = 0; i < 31; ++i)
            {
                const date from = start + i, to = from + days;
                if (s.plain_->number_of_business_days(from, to) !=
                    s.bounded_->number_of_business_days(from, to))
                {
                    return 6;
                }
            }
            for (const auto& [kind, cal] :
                {std::pair{" plain", s.plain_}, std::pair{" bounded", s.bounded_}})
            {
                measure(s.name_ + kind + " count " + label,
                    [&, cal = cal](int i)
                    {
                        return cal->number_of_business_days(start + i % 31, start + i % 31 + days);
                    });
            }
        }
        for (int n : {1, -1, 2, -2, 5, 20, 250, -250, 7500, 25000})
        {
            for (int i = 0; i < 31; ++i)
            {
                if (s.plain_->add_business_days(start + i, n) !=
                    s.bounded_->add_business_days(start + i, n))
                {
                    return 7;
                }
            }
            for (const auto& [kind, cal] :
                {std::pair{" plain", s.plain_}, std::pair{" bounded", s.bounded_}})
            {
                measure(s.name_ + kind + " shift " + std::to_string(n),
                    [&, cal = cal](int i)
                    { return cal->add_business_days(start + i % 31, n).day(); });
            }
        }
        for (const auto& [kind, cal] :
            {std::pair{" plain", s.plain_}, std::pair{" bounded", s.bounded_}})
        {
            allocations(s.name_ + kind + " count 30y",
                [&, cal = cal](int) { return cal->number_of_business_days(start, start + 10957); });
        }
    }
    return 0;
}

testing::schedule_terms quarterly_terms(const date& start, int years)
{
    testing::schedule_terms p;
    p.effective_date_               = start;
    p.termination_date_             = start.add_years(years);
    p.calculation_period_frequency_ = tenor(3, tenor_unit_enum::MONTH);
    return p;
}

void make_daily(testing::schedule_terms& p, const calendar_ptr& cal)
{
    p.resets_.emplace();
    p.resets_->reset_roll_convention_ = std::make_shared<business_day_convention_from_convention>(
        business_day_convention_enum::PRECEDING, cal);
    p.resets_->reset_frequency_ = tenor(1, tenor_unit_enum::DAY);
}

// Schedule rows generated: accrual periods and their resets.
std::size_t rows_of(const schedule& s)
{
    std::size_t rows = 0;
    for (const auto& period : s.periods())
    {
        rows += period.reset_periods_.size();
    }
    return rows;
}

void portfolio_matrix()
{
    const auto sample = testing::make_schedule(quarterly_terms(date(2026, 1, 2), 1));
    std::cout << "sizeof date " << sizeof(date) << " calendar_single " << sizeof(calendar_single)
              << " calendar_sequence " << sizeof(calendar_sequence) << " calendar_union "
              << sizeof(calendar_union) << " calendar_bounded " << sizeof(calendar_bounded)
              << " calculation_period " << sizeof(sample.periods()[0]) << " rate_period "
              << sizeof(sample.periods()[0].reset_periods_[0]) << " schedule " << sizeof(schedule)
              << " short_vector " << sizeof(sample.periods()[0].reset_periods_) << '\n';
    const auto a       = monthly_calendar(weekend_enum::SATURDAY_SUNDAY, 1);
    const auto b       = monthly_calendar(weekend_enum::SATURDAY_SUNDAY, 15);
    const auto plain   = all_of({a, b});
    const auto bounded = all_of({covered(a), covered(b)});
    const date start(2026, 1, 2);
    for (const auto& [kind, cal] : {std::pair{"plain", plain}, std::pair{"bounded", bounded}})
    {
        for (int years : {1, 10, 30, 60})
        {
            auto p = quarterly_terms(start, years);
            make_daily(p, cal);
            const auto build = [&](int) { return rows_of(testing::make_schedule(p)); };
            const auto tag =
                std::string("overnight daily ") + kind + " " + std::to_string(years) + "y";
            measure(tag, build);
            allocations(tag, build, build(0));
        }
    }
    // Thousands of instruments: quarterly swaps of 1 to 30 years, every fourth one with
    // daily resets of at most 5 years, on 250 different effective dates.
    for (const auto& [kind, cal] : {std::pair{"plain", plain}, std::pair{"bounded", bounded}})
    {
        const auto build_all = [&, cal = cal](int)
        {
            std::vector<schedule> portfolio;
            portfolio.reserve(4000);
            std::size_t rows = 0;
            for (int i = 0; i < 4000; ++i)
            {
                const bool daily = i % 4 == 0;
                auto       p     = quarterly_terms(start + i % 250, 1 + i % (daily ? 5 : 30));
                p.day_count_fraction_ =
                    std::make_shared<day_count_fraction>(day_count_fraction_enum::BUS_252, cal);
                if (daily)
                {
                    make_daily(p, cal);
                }
                portfolio.push_back(testing::make_schedule(p));
                rows += rows_of(portfolio.back());
            }
            return rows;
        };
        allocations(std::string("portfolio 4000 ") + kind, build_all, build_all(0));
    }
#if defined(__unix__) || defined(__APPLE__)
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    std::cout << "peak rss " << usage.ru_maxrss << '\n';  // bytes on macOS, KiB on Linux
#endif
}

int run(int argc, char** argv)
{
    const std::string_view section = argc > 1 ? argv[1] : "all";
    if (section == "calendars")
    {
        return calendar_matrix();
    }
    if (section == "portfolio")
    {
        portfolio_matrix();
        return 0;
    }
    const std::string iso = "2026-12-18", stamp = "2026-12-18T13:24:05";
    for (const auto& s : {iso, stamp})
    {
        auto d = date::from_string(s);
        if (d.to_string() != s || !date::is_date(s))
        {
            return 1;
        }
        measure("validate " + s, [&](int) { return date::is_date(s); });
        measure("parse " + s, [&](int) { return date::from_string(s).day(); });
        measure("format " + s, [&](int) { return d.to_string().size(); });
    }
    std::vector<std::string> batch;
    batch.reserve(4096);
    for (int i = 0; i < 4096; ++i)
    {
        batch.push_back((date(2020, 1, 1, i % 24, i % 60, i % 59) + i).to_string());
    }
    measure("4096 timestamp round trips",
        [&](int)
        {
            size_t matched = 0;
            for (const auto& input : batch)
            {
                matched += date::is_date(input) && date::from_string(input).to_string() == input;
            }
            if (matched != batch.size())
            {
                throw std::runtime_error("ISO round trip failed");
            }
            return matched;
        });
    date              start(2026, 1, 2);
    std::vector<date> a, b, all, both;
    for (int y = 2025; y <= 2057; ++y)
    {
        for (int m = 1; m <= 12; ++m)
        {
            a.emplace_back(y, m, 1);
            b.emplace_back(y, m, m % 3 == 0 ? 1 : 15);
            all.push_back(a.back());
            all.push_back(b.back());
            if (a.back() == b.back())
            {
                both.push_back(a.back());
            }
        }
    }
    const auto w = weekend_enum::SATURDAY_SUNDAY;
    auto x = std::make_shared<calendar_single>(w, a), y = std::make_shared<calendar_single>(w, b);
    std::vector<ptr_const<calendar>> members{x, y};
    auto                             seq   = std::make_shared<calendar_sequence>(members);
    auto                             uni   = std::make_shared<calendar_union>(members);
    auto                             joint = std::make_shared<calendar_single>(w, all),
         either                            = std::make_shared<calendar_single>(w, both);
    for (int i = 0; i < 31; ++i)
    {
        date d = start + i;
        for (int n : {0, 2, 250, 7500, -2, -250, -7500})
        {
            if (seq->add_business_days(d, n) != joint->add_business_days(d, n) ||
                uni->add_business_days(d, n) != either->add_business_days(d, n))
            {
                return 2;
            }
        }
        for (int yrs : {1, 10, 30})
        {
            auto e = d.add_years(yrs);
            if (seq->number_of_business_days(d, e) != joint->number_of_business_days(d, e) ||
                uni->number_of_business_days(d, e) != either->number_of_business_days(d, e))
            {
                return 3;
            }
        }
    }
    auto run_calendar = [&](const std::string& name, ptr_const<calendar> c)
    {
        day_count_fraction dc(day_count_fraction_enum::BUS_252, c);
        measure(name + " hash", [&](int) { return dc.hash(); });
        measure(name + " isbiz", [&](int i) { return c->is_business_day(start + i % 365); });
        for (int yrs : {1, 10, 30})
        {
            auto end = start.add_years(yrs);
            measure(name + " count " + std::to_string(yrs),
                [&](int i) { return c->number_of_business_days(start + i % 31, end + i % 31); });
        }
        for (int n : {2, 250, 7500})
        {
            measure(name + " shift " + std::to_string(n),
                [&](int i) { return c->add_business_days(start + i % 31, n).day(); });
        }
    };
    run_calendar("sequence", seq);
    run_calendar("merged", joint);
    run_calendar("union", uni);

    calendar_registry::register_calendar("A", x);
    calendar_registry::register_calendar("B", y);
    measure("lookup+isbiz",
        [&](int i)
        { return calendar_registry::from_string("A+B")->is_business_day(start + i % 365); });
    measure("lookup single",
        [&](int i)
        { return calendar_registry::from_string("A")->is_business_day(start + i % 365); });
    for (int yrs : {1, 10, 30})
    {
        testing::schedule_terms p;
        p.effective_date_               = start;
        p.termination_date_             = start.add_years(yrs);
        p.calculation_period_frequency_ = tenor(3, tenor_unit_enum::MONTH);
        auto build                      = [&](int)
        {
            const auto s = testing::make_schedule(p);
            return s.periods().size() + s.periods().back().reset_periods_.size();
        };
        std::string tag = "schedule " + std::to_string(yrs);
        measure(tag + " base", build);
        p.day_count_fraction_ =
            std::make_shared<day_count_fraction>(day_count_fraction_enum::BUS_252, seq);
        measure(tag + " seq BUS", build);
        p.day_count_fraction_ =
            std::make_shared<day_count_fraction>(day_count_fraction_enum::BUS_252, joint);
        measure(tag + " merged BUS", build);
        p.day_count_fraction_.reset();
        p.resets_.emplace();
        p.resets_->reset_roll_convention_ =
            std::make_shared<business_day_convention_from_convention>(
                business_day_convention_enum::PRECEDING, joint);
        p.resets_->reset_frequency_ = tenor(1, tenor_unit_enum::DAY);
        measure(tag + " daily", build);
    }
    measure("setup merged", [&](int) { return calendar_single(w, all).dates().size(); });
    for (int yrs : {1, 10, 30, 60})
    {
        testing::schedule_terms p;
        p.effective_date_               = start;
        p.termination_date_             = start.add_years(yrs);
        p.calculation_period_frequency_ = tenor(3, tenor_unit_enum::MONTH);
        auto build                      = [&](int)
        {
            const auto s = testing::make_schedule(p);
            return s.periods().size() + s.periods().back().reset_periods_.size();
        };
        std::string tag = "schedule " + std::to_string(yrs);
        p.day_count_fraction_ =
            std::make_shared<day_count_fraction>(day_count_fraction_enum::ACT_ACT_ICMA);
        measure(tag + " auto ICMA", build);
        const auto automatic = testing::make_schedule(p);
        p.day_count_context_.emplace();
        for (const auto& item : automatic.periods())
        {
            p.day_count_context_->reference_periods_.emplace_back(
                item.adjusted_start_date_, item.adjusted_end_date_);
        }
        const auto supplied = testing::make_schedule(p);
        for (int j = 0; j < yrs * 4; ++j)
        {
            if (automatic.periods()[j].year_fraction_ != supplied.periods()[j].year_fraction_)
            {
                return 4;
            }
        }
        measure(tag + " full ICMA", build);
        if (yrs > 30)
        {
            continue;
        }
        p.day_count_context_.reset();
        p.day_count_fraction_ =
            std::make_shared<day_count_fraction>(day_count_fraction_enum::BUS_252, seq);
        const auto s1 = testing::make_schedule(p);
        p.day_count_fraction_ =
            std::make_shared<day_count_fraction>(day_count_fraction_enum::BUS_252, joint);
        const auto s2 = testing::make_schedule(p);
        for (int j = 0; j < yrs * 4; ++j)
        {
            if (s1.periods()[j].year_fraction_ != s2.periods()[j].year_fraction_)
            {
                return 5;
            }
        }
        p.day_count_fraction_.reset();
        p.resets_.emplace();
        p.resets_->reset_roll_convention_ =
            std::make_shared<business_day_convention_from_convention>(
                business_day_convention_enum::PRECEDING, joint);
        p.resets_->reset_frequency_ = tenor(1, tenor_unit_enum::DAY);
        const auto s                = testing::make_schedule(p);
        size_t     n = 0, checksum = 0;
        for (const auto& per : s.periods())
        {
            for (const auto& r : per.reset_periods_)
            {
                ++n;
                for (auto d : {r.start_date_, r.end_date_, r.reset_date_, r.fixing_date_})
                {
                    checksum = checksum * 31 + d.to_sys_days().time_since_epoch().count();
                }
            }
        }
        std::cout << yrs << " years observations " << n << " checksum " << checksum << '\n';
    }
    if (section == "all")
    {
        portfolio_matrix();
        return calendar_matrix();
    }
    return 0;
}
}  // namespace

int main(int argc, char** argv)
{
    try
    {
        return run(argc, argv);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
