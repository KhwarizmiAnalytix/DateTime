// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RATE_SCHEDULE_H
#define DATETIME_SCHEDULE_RATE_SCHEDULE_H

#include "schedule/rate_period.h"

#include <memory>
#include <utility>
#include <vector>

namespace datetime
{
/// Immutable observations of one coupon. A detached computation can keep the
/// same rows alive after its parent schedule has gone out of scope.
class rate_schedule final
{
public:
    rate_schedule() = default;
    explicit rate_schedule(std::vector<rate_period> periods)
        : periods_(std::make_shared<const std::vector<rate_period>>(std::move(periods)))
    {
    }

    const std::vector<rate_period>& periods() const noexcept
    {
        static const std::vector<rate_period> empty;
        return periods_ ? *periods_ : empty;
    }

    bool operator==(const rate_schedule& other) const
    {
        return periods_ == other.periods_ || periods() == other.periods();
    }

private:
    std::shared_ptr<const std::vector<rate_period>> periods_;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RATE_SCHEDULE_H
