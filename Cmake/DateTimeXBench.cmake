# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# The comparison with OpenGamma Strata: datetime.xbench checks the values and
# the speed of every case with XBench. Include it after DateTimeBindings, which
# defines what xbench_add_suite() needs to run the Python cases.
if(CMAKE_VERSION VERSION_LESS 3.22)
  message(WARNING "DateTime: the XBench comparison needs CMake 3.22: skipped")
  return()
endif()
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
if(NOT XBench_DIR)
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -m xbench cmake-dir
    OUTPUT_VARIABLE _datetime_xbench_dir OUTPUT_STRIP_TRAILING_WHITESPACE
                                         ERROR_QUIET
  )
  if(_datetime_xbench_dir)
    set(XBench_DIR "${_datetime_xbench_dir}")
  endif()
endif()
find_package(XBench QUIET CONFIG)
if(NOT XBench_FOUND)
  message(
    WARNING "DateTime: XBench not found: results are NOT compared with Strata. "
            "Install it for ${Python3_EXECUTABLE}: "
            "pip install git+https://github.com/KhwarizmiAnalytix/XBench.git"
  )
  return()
endif()

add_executable(DateTimeRegression Testing/Cxx/RegressionDateTime.cpp)
target_include_directories(
  DateTimeRegression PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(
  DateTimeRegression PRIVATE DateTime::DateTime XBench::XBench
)
set_target_properties(
  DateTimeRegression PROPERTIES CXX_EXTENSIONS OFF RUNTIME_OUTPUT_DIRECTORY
                                                   "${CMAKE_BINARY_DIR}/bin"
)
if(MSVC)
  target_compile_options(DateTimeRegression PRIVATE /bigobj)
endif()
datetime_target_apply_cache(DateTimeRegression)
datetime_target_apply_lto(DateTimeRegression)

# The cases take microseconds, so 20 ms holds thousands of calls. The speeds in
# the JSON are those of the default build: a shared library, no instrumentation.
set(_datetime_xbench_args --min-time-ms 20)
if(KHWARIZMI_ENABLE_PROFILER
   OR DATETIME_ENABLE_COVERAGE
   OR DATETIME_ENABLE_SANITIZER
   OR NOT BUILD_SHARED_LIBS
   OR NOT DATETIME_LTO_MODE STREQUAL "off"
)
  set(_datetime_xbench_args --values-only)
endif()
xbench_add_suite(
  datetime
  REFERENCE
  Testing/Reference/xbench
  CPP
  DateTimeRegression
  BINDINGS
  DateTime
  PYTHON
  Testing/Python/regression_datetime.py
  ARGS
  ${_datetime_xbench_args}
)

# Run this diagnostic separately from the checked Strata references.
if(NOT KHWARIZMI_ENABLE_PROFILER)
  add_executable(
    ProfileDateTimeAllocations EXCLUDE_FROM_ALL Testing/Cxx/ProfileDateTime.cpp
  )
  target_compile_definitions(
    ProfileDateTimeAllocations PRIVATE KHWARIZMI_PROFILE_ALLOCATIONS=1
  )
  target_link_libraries(
    ProfileDateTimeAllocations PRIVATE DateTime::DateTime XBench::XBench
  )
  set_target_properties(
    ProfileDateTimeAllocations
    PROPERTIES CXX_EXTENSIONS OFF RUNTIME_OUTPUT_DIRECTORY
                                  "${CMAKE_BINARY_DIR}/bin"
  )
endif()
