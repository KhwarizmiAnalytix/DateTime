// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_SHIFT_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_SHIFT_H

#include "business_day_convention/business_day_convention.h"

namespace datetime
{

/// Shifts a date by a fixed number of business days using an explicit holiday calendar.
/// String forms: "NB,CAL", "NBD,CAL", or "ND,CAL" (e.g. "2B,USNY", "2BD,USNY", "2D,USNY").
/// N may be negative for backward shifts. N == 0 is a no-op.
class DATETIME_VISIBILITY business_day_convention_shift final : public business_day_convention
{
public:
    DATETIME_API business_day_convention_shift(int days, ptr_const<calendar> holidays);
    DATETIME_API ~business_day_convention_shift() override;

    DATETIME_API date adjust(const date& base_date) const override;

    int days() const noexcept { return days_; }

private:
    void validate() const;
    void initialize() { validate(); }

    int days_;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_SHIFT_H
