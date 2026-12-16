# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# This file also ships with each standalone consumer of Logging.
include_guard(GLOBAL)
option(KHWARIZMI_ENABLE_LOGGING "Use Logging when available" ON)
set(KHWARIZMI_LOGGING_SOURCE_DIR "" CACHE PATH "Explicit Logging checkout")

function(khwarizmi_find_logging)
  if(NOT KHWARIZMI_ENABLE_LOGGING OR TARGET Logging::Logging)
    return()
  endif()
  if(COMMAND xsigma_add_logging)
    xsigma_add_logging()
    return()
  endif()
  set(source "${KHWARIZMI_LOGGING_SOURCE_DIR}")
  if(NOT source)
    find_package(Logging QUIET CONFIG)
    if(TARGET Logging::Logging)
      return()
    endif()
    get_filename_component(
      source "${CMAKE_CURRENT_SOURCE_DIR}/../Logging" ABSOLUTE
    )
    if(NOT EXISTS "${source}/CMakeLists.txt")
      return()
    endif()
    # A non-recursive checkout cannot configure Logging's third-party targets.
    foreach(dep fmt magic_enum loguru glog spdlog)
      if(NOT EXISTS "${source}/ThirdParty/${dep}/CMakeLists.txt")
        message(STATUS "Skipping incomplete Logging checkout at ${source}")
        return()
      endif()
    endforeach()
  endif()
  add_subdirectory(
    "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Logging"
    "${CMAKE_CURRENT_BINARY_DIR}/_deps/logging-build"
  )
endfunction()
