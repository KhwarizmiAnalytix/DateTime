// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/*
 * Build-time check for the language-binding annotations (XsigmaBind).
 *
 * The build compiles this file with __XSIGMA_WRAP__ defined, so on Clang the
 * DATETIME_EXPOSE / DATETIME_VALUE / DATETIME_EXTENSIBLE ... macros expand to
 * `annotate` attributes exactly as when XsigmaBind parses the headers. A macro placed
 * where Clang cannot attach it to the declaration fails this compile
 * (-Werror=ignored-attributes). Nothing is linked from it.
 *
 * Add every header that carries binding annotations here.
 */

#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar.h"
#include "calendar/calendar_dates.h"
#include "calendar/calendar_generator.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_sequence.h"
#include "calendar/calendar_single.h"
#include "calendar/calendar_union.h"
#include "date.h"
#include "day_count_fraction/day_count_context.h"
#include "day_count_fraction/day_count_fraction.h"
#include "day_count_fraction/day_count_fraction_enum.h"
#include "tenor/market_tenor.h"
#include "tenor/tenor.h"
