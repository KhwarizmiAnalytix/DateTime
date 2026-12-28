// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Standalone release benchmark. See docs/performance-review.md for build and run commands.
#include "Testing/schedule_terms.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "fpml/document.h"
#include "schedule/schedule.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace datetime;
using timer = std::chrono::steady_clock;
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
// Apply the same two edits as TestFpmlDocument's corrected_fixture.
void benchmark_swap(const char* path)
{
    std::ifstream      file(path);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    auto xml = buffer.str();
    if (xml.empty())
    {
        throw std::runtime_error("Missing FpML 5.13 input");
    }
    fpml::read_options options;
    auto               cal = std::make_shared<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
    options.calendars_     = {{"GBLO", cal}, {"USNY", cal}};
    auto validate          = [&](int)
    { return fpml::document(xml, options).validate().diagnostics_.size(); };
    auto report = fpml::document(xml, options).validate();
    if (!report.schema_valid_ ||
        std::none_of(report.diagnostics_.begin(),
            report.diagnostics_.end(),
            [](const auto& diagnostic) { return diagnostic.rule_id_ == "ird-57"; }))
    {
        throw std::runtime_error("Unexpected FpML validation result");
    }
    measure("FpML parse and validate", validate);
    const std::string roll = "<rollConvention>NONE</rollConvention>";
    for (auto i = xml.find(roll); i != std::string::npos; i = xml.find(roll))
    {
        xml.replace(i, roll.size(), "<rollConvention>2</rollConvention>");
    }
    const std::string close = "</cashflows>";
    for (auto i = xml.find("<cashflows>"); i != std::string::npos; i = xml.find("<cashflows>"))
    {
        const auto end = xml.find(close, i);
        if (end == std::string::npos)
        {
            throw std::runtime_error("Missing cashflows end tag");
        }
        xml.erase(i, end + close.size() - i);
    }
    auto build_legs = [&](int)
    {
        const auto legs = fpml::document(xml, options).read_swap_legs();
        if (legs.size() != 2)
        {
            throw std::runtime_error("Unexpected leg count");
        }
        const auto leg_schedule = [](const fpml::swap_leg& leg)
        {
            const auto part = [](const auto& rules) { return rules ? &*rules : nullptr; };
            return schedule(leg.calculation_period_convention_,
                leg.schedule_dates_,
                leg.day_count_fraction_.get(),
                part(leg.payment_convention_),
                part(leg.reset_convention_),
                part(leg.fx_reset_convention_),
                part(leg.principal_exchange_convention_),
                leg.initial_notional_known_,
                false,
                false,
                leg.compounding_,
                std::nullopt,
                leg.max_periods_);
        };
        const auto  fixed    = leg_schedule(legs[0]);
        const auto  floating = leg_schedule(legs[1]);
        std::size_t resets   = 0;
        for (const auto& period : floating.periods())
        {
            resets += period.reset_periods_.size();
        }
        if (fixed.periods().size() != 4 || floating.periods().size() != 8 ||
            floating.payments().size() != 4 || resets != 24)
        {
            throw std::runtime_error("Unexpected swap schedule");
        }
        return resets;
    };
    measure("FpML read and build both legs", build_legs);

    // Repeat the same corrected trade with unique local IDs. Party references
    // stay shared across trades, as in a portfolio with common counterparties.
    const auto  start     = xml.find("<trade>");
    const auto  end       = xml.find("</trade>") + std::string_view("</trade>").size();
    const auto  trade     = xml.substr(start, end - start);
    std::string portfolio = xml.substr(0, start);
    for (int i = 0; i < 16; ++i)
    {
        auto copy = trade;
        for (const std::string_view key : {" id=\"", " href=\""})
        {
            std::size_t pos = 0;
            while ((pos = copy.find(key, pos)) != std::string::npos)
            {
                pos += key.size();
                if (copy.compare(pos, 5, "party") != 0)
                {
                    copy.insert(pos, "t" + std::to_string(i) + "_");
                }
            }
        }
        portfolio += copy;
    }
    portfolio += xml.substr(end);
    const fpml::document book(portfolio, options);
    const auto           checked = book.validate();
    if (!checked.schema_valid_ || !checked.diagnostics_.empty())
    {
        throw std::runtime_error("Unexpected portfolio diagnostics");
    }
    measure(
        "FpML validate 16 trades", [&](int) { return book.validate().evaluated_rule_ids_.size(); });
}

namespace
{
int run(int argc, char** argv)
{
    if (argc != 2)
    {
        throw std::runtime_error("Supply the path to ird-ex30-fpml-5-13.xml");
    }
    benchmark_swap(argv[1]);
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
