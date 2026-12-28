// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#if defined(KHWARIZMI_PROFILE_ALLOCATIONS)
#include <xbench/allocations.h>
#else
#include "profiler.h"
#endif
#include "schedule/schedule.h"

#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
void workload(auto&& measure)
{
    datetime::schedule_parameters terms;
    terms.effective_date_                                = datetime::date(2024, 1, 3);
    terms.termination_date_                              = datetime::date(2034, 1, 3);
    terms.calculation_period_frequency_                  = datetime::tenor("3M");
    terms.resets_.emplace().per_calculation_period_      = true;
    terms.payments_.emplace().group_calculation_periods_ = true;
    terms.payments_->payment_frequency_                  = datetime::tenor("6M");
    measure("quarterly_schedule",
        [&]
        {
            const datetime::schedule schedule(terms);
            if (schedule.periods().size() != 40 || schedule.payments().size() != 20 ||
                schedule.periods().front().reset_periods_.size() != 1)
            {
                throw std::runtime_error("Unexpected schedule");
            }
            return schedule.payments().size();
        });
}
}  // namespace

#if defined(KHWARIZMI_PROFILE_ALLOCATIONS)
// Keep allocation counting in a separate process, free of tracing overhead.
int main()
try
{
    xbench::runner bench("datetime_profile", "cpp");
    xbench::count_allocations(bench);
    workload([&](const std::string& name, auto operation) { bench.run(name, operation); });
    bench.write();
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
#else
int main(int argc, char** argv)
try
{
    const std::filesystem::path dir = argc > 1 ? argv[1] : "profiles";
    std::filesystem::create_directories(dir);
    profiler::session_options options;
    options.instrumentation = false;
    profiler::session session(options);
    if (!session.start())
    {
        throw std::runtime_error(session.last_error());
    }
    workload(
        [](const std::string& name, auto operation)
        {
            PROFILER_SCOPE(name);
            operation();
        });
    if (!session.stop())
    {
        throw std::runtime_error(session.last_error());
    }
    if (session.generate_chrome_trace_json().find("DateTime.schedule") == std::string::npos)
    {
        throw std::runtime_error("Missing DateTime scopes");
    }
    if (!session.write_chrome_trace((dir / "DateTime.json").string()) ||
        !session.generate_report()->export_csv_report((dir / "DateTime.csv").string()))
    {
        throw std::runtime_error("Cannot export profile");
    }
    std::cout << session.generate_hotspot_report()->table();
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
#endif
