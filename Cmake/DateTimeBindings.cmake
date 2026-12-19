# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# Keep both the standalone packages and the in-tree builds on one API.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(NOT XBind_DIR AND XsigmaBind_DIR)
  set(XBind_DIR "${XsigmaBind_DIR}")
endif()
if(NOT XBind_DIR)
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -m xbind cmake-dir
    OUTPUT_VARIABLE XBind_DIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
  )
endif()
find_package(XBind 0.1 REQUIRED)

set(_datetime_config "${CMAKE_CURRENT_SOURCE_DIR}/bindings/xbind.toml")
# Explicit language lists are strict. For defaults, keep the other bindings
# available on machines without a JDK.
if(NOT DATETIME_BINDINGS_LANGUAGES)
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -m xbind config "${_datetime_config}"
    OUTPUT_VARIABLE _datetime_settings
    COMMAND_ERROR_IS_FATAL ANY
  )
  string(JSON DATETIME_BINDINGS_LANGUAGES GET "${_datetime_settings}" languages)
  if("java" IN_LIST DATETIME_BINDINGS_LANGUAGES)
    find_package(Java 21 QUIET COMPONENTS Development)
    if(NOT Java_FOUND)
      message(WARNING "Skipping Java bindings. Set JAVA_HOME to a JDK 21 or later.")
      list(REMOVE_ITEM DATETIME_BINDINGS_LANGUAGES java)
    endif()
  endif()
endif()
if("python" IN_LIST DATETIME_BINDINGS_LANGUAGES)
  find_package(Python3 REQUIRED COMPONENTS Interpreter Development.Module)
endif()

xbind_add_bindings(
  DateTime
  CONFIG "${_datetime_config}"
  LANGUAGES ${DATETIME_BINDINGS_LANGUAGES}
)
# What the libraries built on this one import (their types are reused, not
# rebound).
set_property(GLOBAL PROPERTY DATETIME_BINDINGS_API_JSON "${DateTime_API_JSON}")
if(DateTime_JAR)
  set_property(GLOBAL PROPERTY DATETIME_BINDINGS_JAR "${DateTime_JAR}")
endif()
if(DateTime_ASSEMBLY)
  set_property(GLOBAL PROPERTY DATETIME_BINDINGS_ASSEMBLY "${DateTime_ASSEMBLY}")
endif()
# Testing/Python, Testing/Java, Testing/CSharp and Testing/Excel run under ctest with the C++
# tests, for each language built.
if(DATETIME_ENABLE_TESTING)
  xbind_add_binding_tests(DateTime)
endif()
