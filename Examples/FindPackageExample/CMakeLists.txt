# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

cmake_minimum_required(VERSION 3.20)
project(DateTimeConsumer LANGUAGES CXX)
if(NOT TARGET DateTime::DateTime)
  find_package(DateTime 1.0 CONFIG REQUIRED)
endif()
add_executable(datetime_example main.cpp)
target_link_libraries(datetime_example PRIVATE DateTime::DateTime)
if(TARGET DateTime::Fpml)
  target_link_libraries(datetime_example PRIVATE DateTime::Fpml)
  target_compile_definitions(datetime_example PRIVATE DATETIME_EXAMPLE_FPML)
endif()
enable_testing()
add_test(NAME DateTimeConsumer COMMAND datetime_example)
