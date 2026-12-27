// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SCHEDULE_RATE_SCHEDULE_H
#define DATETIME_SCHEDULE_RATE_SCHEDULE_H

#include "schedule/rate_period.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <span>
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
    explicit rate_schedule(std::vector<rate_period> periods) : size_(periods.size())
    {
        auto        rows  = std::make_shared<const std::vector<rate_period>>(std::move(periods));
        const auto* first = rows->data();
        first_            = std::shared_ptr<const rate_period>(std::move(rows), first);
    }
    /// One observation, as of a term rate, in a single allocation.
    explicit rate_schedule(const rate_period& period)
        : first_(std::make_shared<const rate_period>(period)), size_(1)
    {
    }

    /// The rows, which every copy of this schedule shares.
    std::span<const rate_period> periods() const noexcept
    {
        return {first_.get(), first_ ? size_ : 0};  // None once moved from.
    }

    bool operator==(const rate_schedule& other) const
    {
        const auto rows   = periods();
        const auto others = other.periods();
        return rows.size() == others.size() &&
               (rows.data() == others.data() || std::ranges::equal(rows, others));
    }

private:
    std::shared_ptr<const rate_period> first_;
    std::size_t                        size_ = 0;
};
}  // namespace datetime

#endif  // DATETIME_SCHEDULE_RATE_SCHEDULE_H
