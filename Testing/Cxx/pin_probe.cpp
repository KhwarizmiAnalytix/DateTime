// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// A loadable module that pins itself, as a module publishing the calendar registry does.
#include "src/calendar/process_shared.h"

extern "C" __attribute__((visibility("default"))) void datetime_pin_probe()
{
    datetime::detail::pin_this_module();
}
