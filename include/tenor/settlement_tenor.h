// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_SETTLEMENT_TENOR_H
#define DATETIME_TENOR_SETTLEMENT_TENOR_H

#include "calendar/calendar.h"
#include "date.h"

namespace datetime
{
/// Short-dated FX settlement tenor: ON, TN, SN or SPOT.
///
/// This is the `SETTLEMENT` alternative of `market_tenor`. Dates depend on the trade
/// date, a joint settlement calendar for the currency pair, and the pair's spot lag
/// in business days; the caller supplies all three.
struct settlement_tenor
{
    /// Settlement code. OVERNIGHT, TOM_NEXT and SPOT_NEXT are intervals; SPOT is a date.
    enum class settlement_code_enum : int
    {
        OVERNIGHT,  ///< ON: trade date to next business day.
        TOM_NEXT,   ///< TN: one business day after trade to the following business day.
        SPOT_NEXT,  ///< SN: spot date to the following business day.
        SPOT        ///< Spot: `spot_lag` business days after trade.
    };

    /// A settlement period: `start_date_` to `end_date_`, one business day apart.
    struct settlement_interval
    {
        date start_date_;  ///< First settlement date.
        date end_date_;    ///< Next business day after `start_date_`.
    };

    settlement_code_enum code_;

    /// Spot date: `trade` plus `spot_lag` business days on `cal`.
    /// @throws std::invalid_argument if the code is not SPOT, `trade` is invalid or
    ///         `spot_lag` is negative.
    DATETIME_API date spot_date(const date& trade, const calendar& cal, int spot_lag) const;

    /// Settlement interval for ON, TN or SN. The start is `trade` plus 0 (ON), 1 (TN)
    /// or `spot_lag` (SN) business days; the end is one business day later.
    /// @throws std::invalid_argument if the code is SPOT, `trade` is invalid or
    ///         `spot_lag` is negative.
    DATETIME_API settlement_interval interval(
        const date& trade, const calendar& cal, int spot_lag) const;

    /// Equal when the settlement codes match.
    bool operator==(const settlement_tenor&) const = default;
};

using settlement_code_enum     = settlement_tenor::settlement_code_enum;
using settlement_interval = settlement_tenor::settlement_interval;
}  // namespace datetime

#endif  // DATETIME_TENOR_SETTLEMENT_TENOR_H
