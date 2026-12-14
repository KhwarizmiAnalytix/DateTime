# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# Isolate Logging's module search path and C feature probes from the C++ host.
enable_language(C)
# Logging includes helpers such as lto.cmake by their unqualified names.
list(PREPEND CMAKE_MODULE_PATH "${source}/Cmake")
set(LOGGING_ENABLE_TESTING OFF)
set(LOGGING_ENABLE_BENCHMARK OFF)
set(LOGGING_ENABLE_GTEST OFF)
set(LOGGING_ENABLE_EXAMPLES OFF)
set(LOGGING_ENABLE_CACHE OFF)
# Logging's vendored projects force these cache entries off. Preserve the host.
foreach(key BUILD_TESTING BUILD_EXAMPLES BUILD_BENCHMARKS)
  if(DEFINED CACHE{${key}})
    set(saved_${key} "$CACHE{${key}}")
  endif()
endforeach()
add_subdirectory("${source}" "${CMAKE_CURRENT_BINARY_DIR}/build")
foreach(key BUILD_TESTING BUILD_EXAMPLES BUILD_BENCHMARKS)
  if(DEFINED saved_${key})
    set_property(CACHE ${key} PROPERTY VALUE "${saved_${key}}")
  else()
    unset(${key} CACHE)
  endif()
endforeach()
