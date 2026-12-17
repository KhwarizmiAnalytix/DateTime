// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/policy_meeting.h"
#include "common/datetime_macros.h"
#include "policy_banks.h"

namespace datetime
{
date policy_meeting::resolve(
    const date& reference, int schedule_bank, const calendar_dates& decisions) const
{
    DATETIME_CHECK_VALUE(bank_ >= 1 && bank_ <= static_cast<int>(tenor_detail::banks.size()) &&
                             schedule_bank == bank_,
        "Incorrect meeting schedule");
    return decisions.nth_event(reference, count_);
}
}  // namespace datetime
