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

#include <cstring>
#include <exception>
#include <format>
#include <iostream>
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>

// Export macros: common/datetime_export.h (DATETIME_API, DATETIME_VISIBILITY, etc.).

// ============================================================================
// Minimum compiler version (DateTime targets C++20+)
// ============================================================================
#if defined(_MSC_VER) && _MSC_VER < 1910
#error DATETIME requires MSVC++ 15.0 (Visual Studio 2017) or newer for C++17 support
#endif

#if !defined(__clang__) && defined(__GNUC__) &&                                                    \
    (__GNUC__ < 7 || (__GNUC__ == 7 && __GNUC_MINOR__ < 1))
#error DATETIME requires GCC 7.1 or newer for C++17 support
#endif

#if defined(__clang__) && (__clang_major__ < 5)
#error DATETIME requires Clang 5.0 or newer for C++17 support
#endif

// ============================================================================
// Alignment
// ============================================================================
#ifdef DATETIME_MOBILE
inline constexpr size_t DATETIME_ALIGNMENT = 16;
#else
inline constexpr size_t DATETIME_ALIGNMENT = 64;
#endif

//------------------------------------------------------------------------
#if defined(_MSC_VER)
#if (_MSC_VER < 1900)
// Visual studio until 2015 is not supporting standard 'alignas' keyword
#ifdef alignas
// This check can be removed when verified that for all other versions alignas
// works as requested
#error "XSIGMA error: alignas already defined"
#else
#define alignas(alignment) __declspec(align(alignment))
#endif
#endif

#ifdef alignas
#define DATETIME_ALIGN(alignment) alignas(alignment)
#else
#define DATETIME_ALIGN(alignment) __declspec(align(alignment))
#endif
#elif defined(__GNUC__)
#define DATETIME_ALIGN(alignment) __attribute__((aligned(alignment)))
#elif defined(__ICC) || defined(__INTEL_COMPILER)
#endif

//------------------------------------------------------------------------
#if defined(_MSC_VER)
#define DATETIME_RESTRICT __restrict
#elif defined(__cplusplus)
// C++ doesn't have standard restrict, use compiler extensions
#if defined(__GNUC__) || defined(__clang__)
#define DATETIME_RESTRICT __restrict__
#else
#define DATETIME_RESTRICT
#endif
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
// C99 and later
#define DATETIME_RESTRICT restrict
#else
// Fallback for older compilers
#define DATETIME_RESTRICT
#endif

//------------------------------------------------------------------------
inline constexpr int DATETIME_COMPILE_TIME_MAX_GPUS = 16;

//------------------------------------------------------------------------
/* Various compiler-specific performance hints. keep compiler order! */
#ifdef __DATETIME_WRAP__
#define DATETIME_VECTORCALL
#define DATETIME_FORCE_INLINE inline

#elif defined(_MSC_VER)
#define DATETIME_VECTORCALL __vectorcall
#define DATETIME_FORCE_INLINE __forceinline

#elif defined(__INTEL_COMPILER)
#define DATETIME_VECTORCALL
#define DATETIME_FORCE_INLINE inline __attribute__((always_inline))

#elif defined(__clang__)
#define DATETIME_VECTORCALL
#define DATETIME_FORCE_INLINE inline __attribute__((always_inline))

#elif defined(__GNUC__)
#define DATETIME_VECTORCALL
#define DATETIME_FORCE_INLINE inline __attribute__((always_inline))

#else
#define DATETIME_VECTORCALL
#define DATETIME_FORCE_INLINE inline
#endif

//------------------------------------------------------------------------
#ifdef NDEBUG
#define DATETIME_SIMD_RETURN_TYPE DATETIME_FORCE_INLINE static void DATETIME_VECTORCALL
#else
#define DATETIME_SIMD_RETURN_TYPE static void
#endif

//------------------------------------------------------------------------
// set function attribute for CUDA
#if defined(__CUDACC__) || defined(__HIPCC__)
#define DATETIME_CUDA_DEVICE __device__
#define DATETIME_CUDA_HOST __host__
#define DATETIME_CUDA_FUNCTION_TYPE __host__ __device__
#else
#define DATETIME_CUDA_DEVICE
#define DATETIME_CUDA_HOST
#define DATETIME_CUDA_FUNCTION_TYPE
#endif

#ifdef NDEBUG
#define DATETIME_FUNCTION_ATTRIBUTE DATETIME_FORCE_INLINE DATETIME_CUDA_FUNCTION_TYPE
#else
#define DATETIME_FUNCTION_ATTRIBUTE DATETIME_CUDA_FUNCTION_TYPE
#endif

//----------------------------------------------------------------------------
#if defined(__GNUC__) &&                                                                           \
    (defined(__i386__) || defined(__x86_64__) || defined(__arm__) || defined(__aarch64__))
#define DATETIME_ASM_COMMENT(X) __asm__("#" X)
#else
#define DATETIME_ASM_COMMENT(X)
#endif

//----------------------------------------------------------------------------
#define DATETIME_CONCATENATE_IMPL(s1, s2) s1##s2
#define DATETIME_CONCATENATE(s1, s2) DATETIME_CONCATENATE_IMPL(s1, s2)

//----------------------------------------------------------------------------
#ifdef __COUNTER__
#define DATETIME_UID __COUNTER__
#define DATETIME_ANONYMOUS_VARIABLE(str) DATETIME_CONCATENATE(str, __COUNTER__)
#else
#define DATETIME_UID __LINE__
#define DATETIME_ANONYMOUS_VARIABLE(str) DATETIME_CONCATENATE(str, __LINE__)
#endif

//----------------------------------------------------------------------------
#ifndef DATETIME_HAS_THREE_WAY_COMPARISON
#if defined(__cpp_impl_three_way_comparison) && __cpp_impl_three_way_comparison >= 201907L &&      \
    defined(__cpp_lib_three_way_comparison) && __cpp_lib_three_way_comparison >= 201907L
#define DATETIME_HAS_THREE_WAY_COMPARISON 1
#else
#define DATETIME_HAS_THREE_WAY_COMPARISON 0
#endif
#endif

//----------------------------------------------------------------------------
#define MACRO_CORE_TYPE_ID_NAME(x) typeid(x).name()

// NOLINTBEGIN(bugprone-macro-parentheses): macro arguments here are class type names.
#define DATETIME_DELETE_CLASS(type)                                                                \
    type()                         = delete;                                                       \
    type(const type&)              = delete;                                                       \
    type& operator=(const type& a) = delete;                                                       \
    type(type&&)                   = delete;                                                       \
    type& operator=(type&&)        = delete;                                                       \
    ~type()                        = delete;

#define DATETIME_DELETE_COPY_AND_MOVE(type)                                                        \
private:                                                                                           \
    type(const type&)              = delete;                                                       \
    type& operator=(const type& a) = delete;                                                       \
    type(type&&)                   = delete;                                                       \
    type& operator=(type&&)        = delete;                                                       \
                                                                                                   \
public:

#define DATETIME_DELETE_COPY(type)                                                                 \
    type(const type&)              = delete;                                                       \
    type& operator=(const type& a) = delete;

// NOLINTEND(bugprone-macro-parentheses)

//----------------------------------------------------------------------------
// format string checking.
#if !defined(MACRO_CORE_PRINTF_FORMAT)
#if defined(__GNUC__)
#define MACRO_CORE_PRINTF_FORMAT(a, b) __attribute__((format(printf, a, b)))
#else
#define MACRO_CORE_PRINTF_FORMAT(a, b)
#endif
#endif

//----------------------------------------------------------------------------
namespace datetime
{
template <typename...> using void_t = std::void_t<>;

template <typename T> using ptr_const = std::shared_ptr<const T>;

template <typename T> using ptr_mutable = std::shared_ptr<T>;

template <typename T> using ptr_unique_const = std::unique_ptr<const T>;

namespace util
{
template <typename T, typename... Args> ptr_const<T> make_ptr_const(Args&&... args)
{
    return std::make_shared<T>(std::forward<Args>(args)...);
}

template <typename T, typename... Args> ptr_unique_const<T> make_ptr_unique_const(Args&&... args)
{
    return std::make_unique<T>(std::forward<Args>(args)...);
}

template <typename T, typename... Args> ptr_mutable<T> make_ptr_mutable(Args&&... args)
{
    return std::make_shared<T>(std::forward<Args>(args)...);
}
}  // namespace util
}  // namespace datetime

//----------------------------------------------------------------------------
#if (!defined(__INTEL_COMPILER)) & defined(_MSC_VER)
#define datetime_int __int64
#define datetime_long unsigned __int64
#else
#define datetime_int long long int
#define datetime_long unsigned long long int
#endif

//----------------------------------------------------------------------------
#if defined(__cplusplus) && defined(__has_cpp_attribute)
#define DATETIME_HAVE_CPP_ATTRIBUTE(x) __has_cpp_attribute(x)
#else
#define DATETIME_HAVE_CPP_ATTRIBUTE(x) 0
#endif

//----------------------------------------------------------------------------
#ifdef __has_attribute
#define DATETIME_HAVE_ATTRIBUTE(x) __has_attribute(x)
#else
#define DATETIME_HAVE_ATTRIBUTE(x) 0
#endif

//------------------------------------------------------------------------
#if defined(__GNUC__) || defined(__ICL) || defined(__clang__)
#define DATETIME_LIKELY(expr) (__builtin_expect(static_cast<bool>(expr), 1))
#define DATETIME_UNLIKELY(expr) (__builtin_expect(static_cast<bool>(expr), 0))
#else
// MSVC has no expression-level hint: [[likely]] applies to statements, and these
// macros are used inside an if() condition.
#define DATETIME_LIKELY(expr) (expr)
#define DATETIME_UNLIKELY(expr) (expr)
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
// Demangle
#if defined(__ANDROID__) && (defined(__i386__) || defined(__x86_64__))
#define DATETIME_HAS_CXA_DEMANGLE 0
#elif (__GNUC__ >= 4 || (__GNUC__ >= 3 && __GNUC_MINOR__ >= 4)) && !defined(__mips__)
#define DATETIME_HAS_CXA_DEMANGLE 1
#elif defined(__clang__) && !defined(_MSC_VER)
#define DATETIME_HAS_CXA_DEMANGLE 1
#else
#define DATETIME_HAS_CXA_DEMANGLE 0
#endif

//----------------------------------------------------------------------------
// Printf-style format checking
#if DATETIME_HAVE_ATTRIBUTE(format)
#define DATETIME_PRINTF_ATTRIBUTE(format_index, first_to_check)                                    \
    __attribute__((format(printf, format_index, first_to_check)))
#else
#define DATETIME_PRINTF_ATTRIBUTE(format_index, first_to_check)
#endif

//----------------------------------------------------------------------------
// Thread safety analysis disable
#if DATETIME_HAVE_ATTRIBUTE(no_thread_safety_analysis)
#define DATETIME_NO_THREAD_SAFETY_ANALYSIS __attribute__((no_thread_safety_analysis))
#else
#define DATETIME_NO_THREAD_SAFETY_ANALYSIS
#endif

//----------------------------------------------------------------------------
// Thread safety - guarded by mutex
#if DATETIME_HAVE_ATTRIBUTE(guarded_by)
#define DATETIME_GUARDED_BY(x) __attribute__((guarded_by(x)))
#else
#define DATETIME_GUARDED_BY(x)
#endif

//----------------------------------------------------------------------------
// Thread safety - exclusive locks required
#if DATETIME_HAVE_ATTRIBUTE(exclusive_locks_required)
#define DATETIME_EXCLUSIVE_LOCKS_REQUIRED(...)                                                     \
    __attribute__((exclusive_locks_required(__VA_ARGS__)))
#else
#define DATETIME_EXCLUSIVE_LOCKS_REQUIRED(...)
#endif

//----------------------------------------------------------------------------
#if DATETIME_HAVE_CPP_ATTRIBUTE(clang::lifetimebound)
#define DATETIME_ATTRIBUTE_LIFETIME_BOUND [[clang::lifetimebound]]
#elif DATETIME_HAVE_CPP_ATTRIBUTE(msvc::lifetimebound)
#define DATETIME_ATTRIBUTE_LIFETIME_BOUND [[msvc::lifetimebound]]
#elif DATETIME_HAVE_ATTRIBUTE(lifetimebound)
#define DATETIME_ATTRIBUTE_LIFETIME_BOUND __attribute__((lifetimebound))
#else
#define DATETIME_ATTRIBUTE_LIFETIME_BOUND
#endif

//----------------------------------------------------------------------------
#if DATETIME_HAVE_ATTRIBUTE(locks_excluded)
#define DATETIME_LOCKS_EXCLUDED(...) __attribute__((locks_excluded(__VA_ARGS__)))
#else
#define DATETIME_LOCKS_EXCLUDED(...)
#endif

//----------------------------------------------------------------------------
#if DATETIME_HAVE_CPP_ATTRIBUTE(clang::require_constant_initialization)
#define DATETIME_CONST_INIT [[clang::require_constant_initialization]]
#else
#define DATETIME_CONST_INIT
#endif

//----------------------------------------------------------------------------
// Define missing Darwin types for Homebrew Clang (simplified for C++17)
#if defined(__APPLE__) && !defined(DATETIME_DEFINED_DARWIN_TYPES)
#define DATETIME_DEFINED_DARWIN_TYPES
using __uint32_t = std::uint32_t;
using __uint64_t = std::uint64_t;
using __int32_t  = std::int32_t;
using __int64_t  = std::int64_t;
using __uint8_t  = std::uint8_t;
using __uint16_t = std::uint16_t;
using __int8_t   = std::int8_t;
using __int16_t  = std::int16_t;
#endif

// ============================================================================
// Message formatting helper (no external dependency)
// ============================================================================
namespace datetime
{
namespace detail
{
inline void concat_to(std::ostringstream&) {}

template <typename T, typename... Rest>
inline void concat_to(std::ostringstream& oss, const T& first, const Rest&... rest)
{
    oss << first;
    concat_to(oss, rest...);
}

template <typename... Args> inline std::string make_msg(const Args&... args)
{
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    concat_to(oss, args...);
    return oss.str();
}

#if defined(DATETIME_HAS_LOGGING)
// Copying a throw_with_nested wrapper into an exception_ptr can recursively
// capture itself with clang-cl and the MSVC STL. A regular copy constructor
// keeps the original Logging cause when Python captures the exception.
template <typename Error> struct logged_error final : Error, std::nested_exception
{
    explicit logged_error(const std::string& message) : Error(message) {}
};

/// Keep the existing diagnostic separator and retain Logging's original backtrace.
[[noreturn]] inline void rethrow_check(const ::logging::exception& error, std::string_view condition)
{
    auto message = error.msg();
    const auto offset = std::string_view("Check failed: ").size() + condition.size();
    if (message.size() > offset && message.compare(offset, 3, " - ") == 0)
    {
        message.replace(offset, 3, " — ");
    }
    throw logged_error<std::runtime_error>(message);
}
#else
inline std::string make_check_msg(std::string_view condition)
{
    return std::format("Check failed: {}", condition);
}

template <typename... Args>
inline std::string make_check_msg(
    std::string_view condition, std::format_string<Args...> format, Args&&... args)
{
    return std::format(
        "Check failed: {} — {}", condition, std::format(format, std::forward<Args>(args)...));
}
#endif

/// Honor Logging's failure policy and retain the public C++ exception contract.
template <typename Error> [[noreturn]] inline void raise_error(const std::string& message)
{
#if defined(DATETIME_HAS_LOGGING)
    try
    {
        LOGGING_THROW("{}", message);
    }
    catch (const ::logging::exception& error)
    {
        throw logged_error<Error>(error.msg());
    }
#else
    throw Error(message);
#endif
}

template <typename... Args>
[[noreturn]] inline void throw_value_error(std::format_string<Args...> format, Args&&... args)
{
    raise_error<std::invalid_argument>(std::format(format, std::forward<Args>(args)...));
}
}  // namespace detail
}  // namespace datetime

// ============================================================================
// DATETIME_THROW — throw std::runtime_error with concatenated message
// ============================================================================
// Names are fully qualified (::datetime::detail) so the macros also expand
// correctly inside members of class datetime::date, where an unqualified
// "datetime" names the class rather than the namespace.
#define DATETIME_THROW(...)                                                                        \
    ::datetime::detail::raise_error<::std::runtime_error>(::datetime::detail::make_msg(__VA_ARGS__))

// DATETIME_THROW_VALUE — as DATETIME_THROW, but throws std::invalid_argument.
//                        For input the caller supplied (Python: ValueError).
#define DATETIME_THROW_VALUE(...)                                                                  \
    ::datetime::detail::raise_error<::std::invalid_argument>(::datetime::detail::make_msg(__VA_ARGS__))

// ============================================================================
// Preserve the existing stream-style arguments and Logging's lazy filtering.
// ============================================================================
#if defined(DATETIME_HAS_LOGGING)
#define DATETIME_LOG_INFO(...) LOGGING_LOG_INFO("{}", ::datetime::detail::make_msg(__VA_ARGS__))
#define DATETIME_LOG_WARNING(...) LOGGING_LOG_WARNING("{}", ::datetime::detail::make_msg(__VA_ARGS__))
#define DATETIME_LOG_ERROR(...) LOGGING_LOG_ERROR("{}", ::datetime::detail::make_msg(__VA_ARGS__))
#else
#define DATETIME_LOG_IMPL(level, ...)                                                              \
    do                                                                                             \
    {                                                                                              \
        std::cerr << "[DATETIME " level "] " << ::datetime::detail::make_msg(__VA_ARGS__) << "\n"; \
    } while (0)

#define DATETIME_LOG_INFO(...) DATETIME_LOG_IMPL("INFO", __VA_ARGS__)
#define DATETIME_LOG_WARNING(...) DATETIME_LOG_IMPL("WARNING", __VA_ARGS__)
#define DATETIME_LOG_ERROR(...) DATETIME_LOG_IMPL("ERROR", __VA_ARGS__)
#endif

// ============================================================================
// DATETIME_CHECK — throw if condition is false (mirrors LOGGING_CHECK)
// ============================================================================
#if defined(DATETIME_HAS_LOGGING)
#define DATETIME_CHECK(condition, ...)                                                             \
    do                                                                                             \
    {                                                                                              \
        try                                                                                        \
        {                                                                                          \
            LOGGING_CHECK(condition __VA_OPT__(, "{}", ::std::format(__VA_ARGS__)));               \
        }                                                                                          \
        catch (const ::logging::exception& error)                                                  \
        {                                                                                          \
            ::datetime::detail::rethrow_check(error, #condition);                                  \
        }                                                                                          \
    } while (0)
#else
#define DATETIME_CHECK(cond, ...)                                                                  \
    do                                                                                             \
    {                                                                                              \
        if (DATETIME_UNLIKELY(!(cond)))                                                            \
        {                                                                                          \
            DATETIME_THROW(::datetime::detail::make_check_msg(#cond __VA_OPT__(, __VA_ARGS__)));   \
        }                                                                                          \
    } while (0)
#endif

// ============================================================================
// DATETIME_CHECK_DEBUG — debug-only DATETIME_CHECK, no-op in release
//                        (mirrors LOGGING_CHECK_DEBUG)
// ============================================================================
#ifdef NDEBUG
#define DATETIME_CHECK_DEBUG(cond, ...)
#else
#define DATETIME_CHECK_DEBUG(cond, ...)                                                            \
    do                                                                                             \
    {                                                                                              \
        DATETIME_CHECK(cond, __VA_ARGS__);                                                         \
    } while (0)
#endif

// ============================================================================
// DATETIME_CHECK_VALUE — throw std::invalid_argument if a caller-supplied value
//                        is rejected (as TORCH_CHECK_VALUE). The message is a
//                        std::format string and is not prefixed by the condition.
// ============================================================================
#define DATETIME_CHECK_VALUE(cond, ...)                                                            \
    do                                                                                             \
    {                                                                                              \
        if (DATETIME_UNLIKELY(!(cond)))                                                            \
        {                                                                                          \
            ::datetime::detail::throw_value_error(__VA_ARGS__);                                    \
        }                                                                                          \
    } while (0)

// No-op stubs for optional serialization support
#ifndef DATETIME_SERIALIZATION_METHODES
#define DATETIME_SERIALIZATION_METHODES(type)
#endif

#ifndef DATETIME_REGISTER_DERIVED_SERIALIZATION
#define DATETIME_REGISTER_DERIVED_SERIALIZATION(type)
#endif

#endif  // DATETIME_PORTABLE_MACROS_INCLUDED_
#endif  // DATETIME_COMMON_DATETIME_MACROS_H
