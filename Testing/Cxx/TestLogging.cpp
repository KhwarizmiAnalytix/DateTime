// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"

#include <gtest/gtest.h>

#include <exception>
#include <string>

TEST(DateTimeLogging, PreservesPublicExceptionAndUsesConfiguredBackend)
{
    try
    {
        DATETIME_CHECK_VALUE(false, "bad value {}", 42);
        FAIL() << "Expected validation to fail";
    }
    catch (const std::invalid_argument& error)
    {
        EXPECT_NE(std::string(error.what()).find("bad value 42"), std::string::npos);
#if defined(DATETIME_HAS_LOGGING)
        EXPECT_THROW(std::rethrow_if_nested(error), logging::exception);
#else
        EXPECT_NO_THROW(std::rethrow_if_nested(error));
#endif
    }
}

#if defined(DATETIME_HAS_LOGGING)
TEST(DateTimeLogging, ForwardsStreamArgumentsToLogging)
{
    std::string received;
    logging::logger::add_callback("datetime-test",
        [](void* data, const logging::logger::Message& event)
        {
            *static_cast<std::string*>(data) = event.message;
        },
        &received,
        logging::logger_verbosity_enum::VERBOSITY_INFO);
    DATETIME_LOG_WARNING("value {", 42, "}");
    logging::logger::flush();
    logging::logger::remove_callback("datetime-test");
    EXPECT_NE(received.find("value {42}"), std::string::npos);
}
#endif
