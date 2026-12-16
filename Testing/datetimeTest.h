// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#pragma once
#include <gtest/gtest.h>
#define DATETIMETEST(suite, name) TEST(suite, name)
#define DATETIMETEST_VOID(suite, name) void suite##_##name()
#define DATETIMETEST_CALL(suite, name) suite##_##name();
// Legacy test markers pass bare identifiers, not file paths.
#if defined(DATETIME_HAS_LOGGING)
#include "common/datetime_macros.h"
#undef START_LOG_TO_FILE
#undef END_LOG_TO_FILE
#undef START_LOG_TO_FILE_NAME
#undef END_LOG_TO_FILE_NAME
#endif
#define START_LOG_TO_FILE(name) ((void)0)
#define END_LOG_TO_FILE(name) ((void)0)
#define START_LOG_TO_FILE_NAME(name) ((void)0)
#define END_LOG_TO_FILE_NAME(name) ((void)0)
#define END_TEST() return
#if defined(DATETIME_HAS_LOGGING)
#define DATETIME_LOG(level, ...) DATETIME_LOG_##level(__VA_ARGS__)
#define DATETIME_LOGF(level, ...)                                                                  \
    ::logging::logger::log_f(                                                                      \
        ::logging::logger_verbosity_enum::VERBOSITY_##level, __FILE__, __LINE__, __VA_ARGS__)
#else
#define DATETIME_LOGF(level, fmt, ...) ((void)0)
#define DATETIME_LOG(level, ...) ((void)0)
#endif
#ifndef INFO
#define INFO 0
#endif
namespace datetime
{
struct datetimeTesting
{
    static constexpr int PASSED_ = 0;
};
}  // namespace datetime
