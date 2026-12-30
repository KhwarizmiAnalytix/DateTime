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
// DateTime::Fpml is a library of its own. A build that links it statically next to
// a shared DateTime defines DATETIME_FPML_STATIC.
#if defined(DATETIME_FPML_STATIC)
#define DATETIME_FPML_API
#else
#define DATETIME_FPML_API DATETIME_API
#endif

#ifndef DATETIME_EXPORT
#define DATETIME_EXPORT DATETIME_VISIBILITY
#endif

#endif  // DATETIME_COMMON_DATETIME_EXPORT_H
