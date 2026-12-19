// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Compile the public headers as XBind sees them. The two tenor headers
// present their enums at module scope in this view. XBind validates the
// selectors and per-member options from bindings/xbind.toml during parsing.

#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar.h"
#include "calendar/weekend_enum.h"
#include "date.h"
#include "day_count_fraction/day_count_context.h"
#include "day_count_fraction/day_count_fraction.h"
#include "day_count_fraction/day_count_fraction_enum.h"
#include "tenor/market_tenor.h"
#include "tenor/tenor.h"
