# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/cache.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/lto.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sanitize.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/coverage.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/clang_tidy.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/iwyu.cmake")

function(datetime_apply_options target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /Zc:__cplusplus)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  datetime_target_apply_cache(${target})
  datetime_target_apply_sanitizer(${target})
  datetime_target_apply_coverage(${target})
  datetime_target_apply_lto(${target})
  datetime_target_apply_clang_tidy(${target})
  datetime_target_apply_iwyu(${target})
endfunction()
