// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/settlement_tenor.h"
#include "common/datetime_macros.h"

namespace datetime
{
date settlement_tenor::spot_date(const date& trade, const calendar& cal, int spot_lag) const
{
    DATETIME_CHECK_VALUE(code_ == settlement_code_enum::SPOT && !trade.invalid() && spot_lag >= 0,
        "Expected SPOT, a valid trade date and a nonnegative lag");
    return cal.add_business_days(trade, spot_lag);
}

settlement_tenor::settlement_interval settlement_tenor::interval(
    const date& trade, const calendar& cal, int spot_lag) const
{
    DATETIME_CHECK_VALUE(code_ >= settlement_code_enum::OVERNIGHT && code_ <= settlement_code_enum::SPOT_NEXT,
        "Expected ON, TN or SN");
    DATETIME_CHECK_VALUE(!trade.invalid() && spot_lag >= 0, "Invalid settlement inputs");
    const int  lag   = code_ == settlement_code_enum::SPOT_NEXT
                           ? spot_lag
                           : (code_ == settlement_code_enum::TOM_NEXT ? 1 : 0);
    const date start = cal.add_business_days(trade, lag);
    return {start, cal.add_business_days(start, 1)};
}
}  // namespace datetime
