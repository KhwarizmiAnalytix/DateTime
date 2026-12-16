# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

include_guard(GLOBAL)

function(datetime_target_apply_clang_tidy target)
  if(NOT DATETIME_ENABLE_CLANGTIDY)
    return()
  endif()
  find_program(DATETIME_CLANG_TIDY NAMES clang-tidy REQUIRED)
  set(first_party "include|src|Testing|Tests|examples|Examples")
  set(command "${DATETIME_CLANG_TIDY}" "--warnings-as-errors=*"
              "--header-filter=^${PROJECT_SOURCE_DIR}/(${first_party})/.*"
  )
  execute_process(
    COMMAND "${DATETIME_CLANG_TIDY}" --version OUTPUT_VARIABLE tidy_version
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if(tidy_version MATCHES "version ([0-9]+)" AND CMAKE_MATCH_1 GREATER_EQUAL 19)
    set(external "ThirdParty|third_party|3rdparty|third-party")
    list(APPEND command "--exclude-header-filter=.*/(${external})/.*")
  endif()
  if(DATETIME_ENABLE_FIX)
    list(APPEND command --fix --fix-errors)
  endif()
  set_target_properties(
    ${target} PROPERTIES CXX_CLANG_TIDY "${command}" OBJCXX_CLANG_TIDY
                                                     "${command}"
  )
endfunction()
