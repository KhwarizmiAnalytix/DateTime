// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/datetime_macros.h"

#include <gtest/gtest.h>

#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
// The message; with Logging, what() goes on with the source location and backtrace.
template <typename Throw> std::string message_of(Throw&& thrower)
{
    try
    {
        thrower();
    }
    catch (const std::exception& error)
    {
        const std::string_view what = error.what();
        return std::string(what.substr(0, what.find('\n')));
    }
    ADD_FAILURE() << "Expected a throw";
    return {};
}

void throw_unit()
{
    DATETIME_THROW("unit {} of {}", 3, "D");
}

void throw_bad_value()
{
    DATETIME_THROW_VALUE("bad value {}", 42);
}

void check_bad_value()
{
    DATETIME_CHECK_VALUE(1 > 2, "bad value {}", 42);
}

void check_without_message()
{
    DATETIME_CHECK(1 > 2);
}

void check_with_message()
{
    DATETIME_CHECK(1 > 2, "got {}", 1);
}
}  // namespace

TEST(DateTimeLogging, ThrowsTheStandardExceptionsInEveryBuild)
{
    EXPECT_THROW(DATETIME_THROW("x"), std::runtime_error);
    EXPECT_THROW(DATETIME_CHECK(false), std::runtime_error);
    EXPECT_THROW(DATETIME_THROW_VALUE("x"), std::invalid_argument);
    EXPECT_THROW(DATETIME_CHECK_VALUE(false, "x"), std::invalid_argument);
    EXPECT_THROW(DATETIME_THROW_INDEX("x"), std::out_of_range);
    EXPECT_THROW(DATETIME_THROW_LOGIC("x"), std::logic_error);
    EXPECT_NO_THROW(DATETIME_CHECK(2 > 1, "unused"));
    EXPECT_NO_THROW(DATETIME_CHECK_VALUE(2 > 1, "unused"));
}

TEST(DateTimeLogging, MessagesAreFormatStrings)
{
    EXPECT_EQ(message_of(throw_unit), "unit 3 of D");
    EXPECT_EQ(message_of(throw_bad_value), "bad value 42");
    EXPECT_EQ(message_of(check_bad_value), "bad value 42");
    EXPECT_EQ(message_of(check_without_message), "Check failed: 1 > 2");
    EXPECT_EQ(message_of(check_with_message), "Check failed: 1 > 2 - got 1");
}

#if defined(DATETIME_HAS_LOGGING)
TEST(DateTimeLogging, ErrorsAreAlsoLoggingExceptions)
{
    try
    {
        DATETIME_CHECK_VALUE(false, "bad value {}", 42);
        FAIL() << "Expected validation to fail";
    }
    catch (const logging::exception& error)
    {
        EXPECT_EQ(error.category(), logging::exception_category::VALUE_ERROR);
        EXPECT_EQ(error.msg(), "bad value 42");
    }
    try
    {
        DATETIME_THROW_INDEX("index {}", 3);
        FAIL() << "Expected an index error";
    }
    catch (const logging::exception& error)
    {
        EXPECT_EQ(error.category(), logging::exception_category::INDEX_ERROR);
    }
}

TEST(DateTimeLogging, LogsThroughLogging)
{
    std::string received;
    logging::logger::add_callback(
        "datetime-test",
        [](void* data, const logging::logger::Message& event)
        { *static_cast<std::string*>(data) = event.message; },
        &received,
        logging::logger_verbosity_enum::VERBOSITY_INFO);
    DATETIME_LOG_WARNING("value {{{}}}", 42);
    logging::logger::flush();
    logging::logger::remove_callback("datetime-test");
    EXPECT_NE(received.find("value {42}"), std::string::npos);
}
#endif
