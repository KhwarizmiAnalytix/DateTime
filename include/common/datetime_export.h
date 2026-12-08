// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_COMMON_DATETIME_EXPORT_H
#define DATETIME_COMMON_DATETIME_EXPORT_H

/*
 * DateTime library — DLL export/import (same pattern as Logging).
 */

#define DATETIME_VISIBILITY_ENUM

#if defined(DATETIME_STATIC_DEFINE)
#define DATETIME_API
#define DATETIME_VISIBILITY
#define DATETIME_IMPORT
#define DATETIME_HIDDEN

#elif defined(DATETIME_SHARED_DEFINE)
#if defined(_WIN32) || defined(__CYGWIN__)
#ifdef DATETIME_BUILDING_DLL
#define DATETIME_API __declspec(dllexport)
#else
#define DATETIME_API __declspec(dllimport)
#endif
#define DATETIME_VISIBILITY
#define DATETIME_IMPORT __declspec(dllimport)
#define DATETIME_HIDDEN
#elif defined(__GNUC__) && __GNUC__ >= 4
#define DATETIME_API __attribute__((visibility("default")))
#define DATETIME_VISIBILITY __attribute__((visibility("default")))
#define DATETIME_IMPORT __attribute__((visibility("default")))
#define DATETIME_HIDDEN __attribute__((visibility("hidden")))
#else
#define DATETIME_API
#define DATETIME_VISIBILITY
#define DATETIME_IMPORT
#define DATETIME_HIDDEN
#endif

#else
#define DATETIME_API
#define DATETIME_VISIBILITY
#define DATETIME_IMPORT
#define DATETIME_HIDDEN
#endif
#ifndef DATETIME_EXPORT
#define DATETIME_EXPORT DATETIME_VISIBILITY
#endif

/*
 * Language-binding annotations, read by XsigmaBind (see XsigmaBind/docs/annotations.md).
 *
 * __XSIGMA_WRAP__ is defined only while XsigmaBind parses the headers with libclang;
 * the macros then attach "xsigma:" annotate attributes to declarations. In every other
 * build they expand to nothing, so they cost nothing on MSVC, GCC or Clang. The
 * __clang__ check keeps the attributes away from compilers without `annotate`.
 */
#if defined(__XSIGMA_WRAP__) && defined(__clang__)
#define DATETIME_EXPOSE __attribute__((annotate("xsigma:expose")))
#define DATETIME_HIDE __attribute__((annotate("xsigma:hide")))
#define DATETIME_NAME(n) __attribute__((annotate("xsigma:name=" n)))
#define DATETIME_EXCEL(n) __attribute__((annotate("xsigma:excel=" n)))
#define DATETIME_ONLY(langs) __attribute__((annotate("xsigma:only=" langs)))
#define DATETIME_PROPERTY __attribute__((annotate("xsigma:property")))
#define DATETIME_THREADSAFE __attribute__((annotate("xsigma:threadsafe")))
#define DATETIME_VALUE(kind) __attribute__((annotate("xsigma:value=" #kind)))
#define DATETIME_EXTENSIBLE __attribute__((annotate("xsigma:extensible")))
#else
#define DATETIME_EXPOSE
#define DATETIME_HIDE
#define DATETIME_NAME(n)
#define DATETIME_EXCEL(n)
#define DATETIME_ONLY(langs)
#define DATETIME_PROPERTY
#define DATETIME_THREADSAFE
#define DATETIME_VALUE(kind)
#define DATETIME_EXTENSIBLE
#endif

#endif  // DATETIME_COMMON_DATETIME_EXPORT_H
