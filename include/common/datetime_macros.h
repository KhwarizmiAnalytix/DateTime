// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/*
 * DateTime library — portable compiler macros (same pattern as Logging).
 *
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#ifndef DATETIME_COMMON_DATETIME_MACROS_H
#define DATETIME_COMMON_DATETIME_MACROS_H

#ifndef DATETIME_PORTABLE_MACROS_INCLUDED_
#define DATETIME_PORTABLE_MACROS_INCLUDED_

#if defined(DATETIME_HAS_LOGGING)
#include "include/logging.h"
#endif

#include <memory>
#include <string>
#include <string_view>
#include <type_traits>

// Export macros: common/datetime_export.h (DATETIME_API, DATETIME_VISIBILITY, etc.).

// ============================================================================
// Minimum compiler version (DateTime targets C++20+)
// ============================================================================
#if defined(_MSC_VER) && _MSC_VER < 1929
#error DATETIME requires MSVC++ 16.10 (Visual Studio 2019) or newer for C++20 support
#endif

#if !defined(__clang__) && defined(__GNUC__) &&                                                    \
    (__GNUC__ < 7 || (__GNUC__ == 7 && __GNUC_MINOR__ < 1))
#error DATETIME requires GCC 7.1 or newer for C++20 support
#endif

#if defined(__clang__) && (__clang_major__ < 5)
#error DATETIME requires Clang 5.0 or newer for C++20 support
#endif

//----------------------------------------------------------------------------
#if __cplusplus >= 202002L
#define DATETIME_FUNCTION_CONSTEXPR constexpr
#define DATETIME_NODISCARD [[nodiscard]]
#else
#define DATETIME_FUNCTION_CONSTEXPR
#define DATETIME_NODISCARD
#endif

//----------------------------------------------------------------------------
#if __cplusplus >= 201703L
#define DATETIME_UNUSED [[maybe_unused]]
#elif defined(__GNUC__) || defined(__clang__)
// For GCC or Clang: use __attribute__
#define DATETIME_UNUSED __attribute__((unused))
#elif defined(_MSC_VER)
// For MSVC
#define DATETIME_UNUSED __pragma(warning(suppress : 4100))
#else
// Fallback for other compilers
#define DATETIME_UNUSED
#endif

//----------------------------------------------------------------------------
#if (!defined(__INTEL_COMPILER)) & defined(_MSC_VER)
#define datetime_int __int64
#else
#define datetime_int long long int
#endif

//----------------------------------------------------------------------------
namespace datetime
{
template <typename T> using ptr_const = std::shared_ptr<const T>;

template <typename T> using ptr_mutable = std::shared_ptr<T>;

namespace util
{
template <typename T, typename... Args> ptr_const<T> make_ptr_const(Args&&... args)
{
    return std::make_shared<T>(std::forward<Args>(args)...);
}

template <typename T, typename... Args> ptr_mutable<T> make_ptr_mutable(Args&&... args)
{
    return std::make_shared<T>(std::forward<Args>(args)...);
}
}  // namespace util
}  // namespace datetime

// ============================================================================
// Errors, checks and logging
// ============================================================================
// Messages are format strings with {} placeholders in both builds.
//
// With Logging (DATETIME_HAS_LOGGING) every macro below is Logging's own: it
// honours Logging's exception mode and throws a logging::exception that is also
// the standard exception below. Without Logging, DateTime's fallback throws the
// standard exception itself and logs to std::cerr. Either way, callers and
// language bindings catch the standard types.
//
//   macro                 Logging macro          exception
//   DATETIME_THROW        LOGGING_THROW          std::runtime_error
//   DATETIME_THROW_VALUE  LOGGING_THROW_VALUE    std::invalid_argument
//   DATETIME_THROW_INDEX  LOGGING_THROW_INDEX    std::out_of_range
//   DATETIME_THROW_LOGIC  LOGGING_THROW_LOGIC    std::logic_error
//   DATETIME_CHECK        LOGGING_CHECK          std::runtime_error
//   DATETIME_CHECK_VALUE  LOGGING_CHECK_VALUE    std::invalid_argument
//
// DATETIME_CHECK_DEBUG is DATETIME_CHECK in debug builds and nothing under NDEBUG.
#if defined(DATETIME_HAS_LOGGING)

#define DATETIME_LOG_INFO(...) LOGGING_LOG_INFO(__VA_ARGS__)
#define DATETIME_LOG_WARNING(...) LOGGING_LOG_WARNING(__VA_ARGS__)
#define DATETIME_LOG_ERROR(...) LOGGING_LOG_ERROR(__VA_ARGS__)

#define DATETIME_THROW(...) LOGGING_THROW(__VA_ARGS__)
#define DATETIME_THROW_VALUE(...) LOGGING_THROW_VALUE(__VA_ARGS__)
#define DATETIME_THROW_INDEX(...) LOGGING_THROW_INDEX(__VA_ARGS__)
#define DATETIME_THROW_LOGIC(...) LOGGING_THROW_LOGIC(__VA_ARGS__)

#define DATETIME_CHECK(...) LOGGING_CHECK(__VA_ARGS__)
#define DATETIME_CHECK_DEBUG(...) LOGGING_CHECK_DEBUG(__VA_ARGS__)
#define DATETIME_CHECK_VALUE(...) LOGGING_CHECK_VALUE(__VA_ARGS__)

#else  // !DATETIME_HAS_LOGGING

#include <exception>
#include <format>
#include <iostream>
#include <stdexcept>

#if defined(__GNUC__) || defined(__ICL) || defined(__clang__)
#define DATETIME_UNLIKELY(expr) (__builtin_expect(static_cast<bool>(expr), 0))
#else
// MSVC has no expression-level hint: [[unlikely]] applies to statements, and this
// macro is used inside an if() condition.
#define DATETIME_UNLIKELY(expr) (expr)
#endif

namespace datetime
{
namespace detail
{
template <typename Error, typename... Args>
[[noreturn]] inline void raise_error(std::format_string<Args...> format, Args&&... args)
{
    throw Error(std::format(format, std::forward<Args>(args)...));
}

// Same text as Logging's check failures, so messages match in both builds.
inline std::string check_message(std::string_view condition)
{
    return std::format("Check failed: {}", condition);
}

template <typename... Args>
inline std::string check_message(
    std::string_view condition, std::format_string<Args...> format, Args&&... args)
{
    return std::format(
        "Check failed: {} - {}", condition, std::format(format, std::forward<Args>(args)...));
}
}  // namespace detail
}  // namespace datetime

#define DATETIME_LOG_IMPL(level, message_format, ...)                                              \
    do                                                                                             \
    {                                                                                              \
        std::cerr << "[DATETIME " level "] "                                                       \
                  << ::std::format(message_format __VA_OPT__(, ) __VA_ARGS__) << '\n';             \
    } while (0)

#define DATETIME_LOG_INFO(...) DATETIME_LOG_IMPL("INFO", __VA_ARGS__)
#define DATETIME_LOG_WARNING(...) DATETIME_LOG_IMPL("WARNING", __VA_ARGS__)
#define DATETIME_LOG_ERROR(...) DATETIME_LOG_IMPL("ERROR", __VA_ARGS__)

// Names are fully qualified (::datetime::detail) so the macros also expand
// correctly inside members of class datetime::date, where an unqualified
// "datetime" names the class rather than the namespace.
#define DATETIME_THROW(...) ::datetime::detail::raise_error<::std::runtime_error>(__VA_ARGS__)
#define DATETIME_THROW_VALUE(...)                                                                  \
    ::datetime::detail::raise_error<::std::invalid_argument>(__VA_ARGS__)
#define DATETIME_THROW_INDEX(...) ::datetime::detail::raise_error<::std::out_of_range>(__VA_ARGS__)
#define DATETIME_THROW_LOGIC(...) ::datetime::detail::raise_error<::std::logic_error>(__VA_ARGS__)

#define DATETIME_CHECK(cond, ...)                                                                  \
    do                                                                                             \
    {                                                                                              \
        if (DATETIME_UNLIKELY(!(cond)))                                                            \
        {                                                                                          \
            DATETIME_THROW(                                                                        \
                "{}", ::datetime::detail::check_message(#cond __VA_OPT__(, ) __VA_ARGS__));        \
        }                                                                                          \
    } while (0)

#ifdef NDEBUG
#define DATETIME_CHECK_DEBUG(cond, ...)
#else
#define DATETIME_CHECK_DEBUG(cond, ...)                                                            \
    do                                                                                             \
    {                                                                                              \
        DATETIME_CHECK(cond __VA_OPT__(, ) __VA_ARGS__);                                           \
    } while (0)
#endif

#define DATETIME_CHECK_VALUE(cond, ...)                                                            \
    do                                                                                             \
    {                                                                                              \
        if (DATETIME_UNLIKELY(!(cond)))                                                            \
        {                                                                                          \
            DATETIME_THROW_VALUE(__VA_ARGS__);                                                     \
        }                                                                                          \
    } while (0)

#endif  // DATETIME_HAS_LOGGING

// No-op stubs for optional serialization support
#ifndef DATETIME_SERIALIZATION_METHODES
#define DATETIME_SERIALIZATION_METHODES(type)
#endif

#ifndef DATETIME_REGISTER_DERIVED_SERIALIZATION
#define DATETIME_REGISTER_DERIVED_SERIALIZATION(type)
#endif

#endif  // DATETIME_PORTABLE_MACROS_INCLUDED_
#endif  // DATETIME_COMMON_DATETIME_MACROS_H
