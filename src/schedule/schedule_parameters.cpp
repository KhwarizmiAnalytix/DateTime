// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "schedule/schedule_parameters.h"

#include <utility>

namespace datetime
{
schedule_parameters_builder schedule_parameters::builder()
{
    return schedule_parameters_builder{};
}

schedule_parameters_builder::schedule_parameters_builder(schedule_parameters parameters)
    : parameters_(std::move(parameters))
{
}

schedule_parameters schedule_parameters_builder::create() const&
{
    return parameters_;
}

schedule_parameters schedule_parameters_builder::create() &&
{
    return std::move(parameters_);
}
}  // namespace datetime
