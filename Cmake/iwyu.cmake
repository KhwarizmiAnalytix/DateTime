# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

include_guard(GLOBAL)

function(datetime_target_apply_iwyu target)
  if(NOT DATETIME_ENABLE_IWYU)
    return()
  endif()
  find_program(
    DATETIME_IWYU_EXECUTABLE NAMES include-what-you-use iwyu REQUIRED
  )
  set_property(
    TARGET ${target} PROPERTY CXX_INCLUDE_WHAT_YOU_USE
                              "${DATETIME_IWYU_EXECUTABLE}"
  )
endfunction()
