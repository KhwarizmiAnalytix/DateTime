# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

include_guard(GLOBAL)

# Like Logging, launchers belong to project targets, never dependency targets.
function(datetime_target_apply_cache target)
  if(NOT DATETIME_ENABLE_CACHE AND NOT DATETIME_ENABLE_ICECC)
    return()
  endif()
  if(NOT DATETIME_CACHE_BACKEND MATCHES
     "^(none|auto|ccache|sccache|buildcache)$"
  )
    message(
      FATAL_ERROR "Invalid DATETIME_CACHE_BACKEND: ${DATETIME_CACHE_BACKEND}"
    )
  endif()
  if(DATETIME_ENABLE_ICECC)
    if(DATETIME_ENABLE_CACHE AND NOT DATETIME_CACHE_BACKEND MATCHES
                                 "^(auto|none)$"
    )
      message(
        WARNING
          "Icecc takes precedence over ${DATETIME_CACHE_BACKEND}; verify caching in a separate build without ICECC"
      )
    endif()
    find_program(DATETIME_ICECC_EXECUTABLE NAMES icecc REQUIRED)
    set_property(
      TARGET ${target} PROPERTY CXX_COMPILER_LAUNCHER
                                "${DATETIME_ICECC_EXECUTABLE}"
    )
  elseif(NOT DATETIME_CACHE_BACKEND STREQUAL "none")
    if(DATETIME_CACHE_BACKEND STREQUAL "auto")
      find_program(
        DATETIME_AUTO_CACHE_EXECUTABLE NAMES ccache sccache buildcache
      )
      set(cache_program "${DATETIME_AUTO_CACHE_EXECUTABLE}")
    else()
      string(TOUPPER "${DATETIME_CACHE_BACKEND}" backend)
      find_program(
        DATETIME_${backend}_EXECUTABLE NAMES ${DATETIME_CACHE_BACKEND} REQUIRED
      )
      set(cache_program "${DATETIME_${backend}_EXECUTABLE}")
    endif()
    if(cache_program)
      set_property(
        TARGET ${target} PROPERTY CXX_COMPILER_LAUNCHER "${cache_program}"
      )
    endif()
  endif()
endfunction()
