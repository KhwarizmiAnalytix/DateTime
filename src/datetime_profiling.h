// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SRC_PROFILING_H
#define DATETIME_SRC_PROFILING_H

#if defined(KHWARIZMI_ENABLE_PROFILER)
#include "common/annotation.h"
#define DATETIME_SCOPE(name) PROFILER_SCOPE("DateTime." name)
#else
#define DATETIME_SCOPE(name) ((void)0)
#endif

#endif
