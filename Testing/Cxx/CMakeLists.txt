# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

include(DateTimeDependencies)
datetime_setup_gtest()
datetime_setup_test_xml()
file(GLOB_RECURSE test_sources CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/Test*.cpp"
)
list(APPEND test_sources ../Integration/TestHolidayGeneratorsMarket.cpp
     ../Integration/TestSchedule.cpp
)
if(NOT DATETIME_ENABLE_FPML)
  list(REMOVE_ITEM test_sources
       "${CMAKE_CURRENT_SOURCE_DIR}/TestFpmlDocument.cpp"
       "${CMAKE_CURRENT_SOURCE_DIR}/TestFpmlConventions.cpp"
  )
endif()
add_executable(
  DateTimeCxxTests ${test_sources} ../fixture_path.cpp
                   ../serialization_round_trip.cpp
)
target_include_directories(
  DateTimeCxxTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/.."
)
target_link_libraries(
  DateTimeCxxTests PRIVATE DateTime::DateTime GTest::gtest_main
                           tinyxml2::tinyxml2
)
if(DATETIME_ENABLE_FPML)
  target_link_libraries(DateTimeCxxTests PRIVATE DateTime::Fpml)
endif()
target_compile_definitions(
  DateTimeCxxTests
  PRIVATE
    DATETIME_FPML_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Reference/fpml"
)
if(MSVC)
  target_compile_options(DateTimeCxxTests PRIVATE /bigobj)
endif()
set_target_properties(DateTimeCxxTests PROPERTIES CXX_EXTENSIONS OFF)
set_target_properties(
  DateTimeCxxTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY
                              "${CMAKE_CURRENT_BINARY_DIR}/../../bin"
)
datetime_target_apply_cache(DateTimeCxxTests)
datetime_target_apply_lto(DateTimeCxxTests)
# The annotated public headers must compile with the binding annotations
# switched on (__XSIGMA_WRAP__, as when XsigmaBind parses them). Built with the
# tests; not linked.
add_library(DateTimeBindingAnnotations OBJECT binding_annotations_check.cpp)
target_link_libraries(DateTimeBindingAnnotations PRIVATE DateTime::DateTime)
target_compile_definitions(DateTimeBindingAnnotations PRIVATE __XSIGMA_WRAP__)
if(NOT MSVC)
  target_compile_options(
    DateTimeBindingAnnotations PRIVATE -Werror=ignored-attributes
  )
endif()
set_target_properties(DateTimeBindingAnnotations PROPERTIES CXX_EXTENSIONS OFF)

# On Windows the test process needs Logging and the other runtime DLLs beside
# it.
if(WIN32 AND BUILD_SHARED_LIBS AND NOT CMAKE_VERSION VERSION_LESS 3.21)
  add_custom_command(
    TARGET DateTimeCxxTests
    POST_BUILD
    COMMAND
      ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_RUNTIME_DLLS:DateTimeCxxTests>
      $<TARGET_FILE_DIR:DateTimeCxxTests>
    COMMAND_EXPAND_LISTS
  )
endif()
include(GoogleTest)
set(datetime_test_properties TIMEOUT 120)
if(DATETIME_ENABLE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/coverage")
  list(APPEND datetime_test_properties ENVIRONMENT
       "LLVM_PROFILE_FILE=${CMAKE_BINARY_DIR}/coverage/datetime-%p-%m.profraw"
  )
endif()
gtest_discover_tests(
  DateTimeCxxTests DISCOVERY_MODE PRE_TEST
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
  PROPERTIES ${datetime_test_properties}
)

# Apply list-valued labels after discovery so they cannot split the property
# pairs.
file(
  WRITE "${CMAKE_CURRENT_BINARY_DIR}/DateTimeTestLabels.cmake"
  [=[
set_tests_properties(
  ${DateTimeCxxTests_TESTS}
  PROPERTIES LABELS "DateTime;Unit"
)
]=]
)
set_property(
  DIRECTORY APPEND
  PROPERTY TEST_INCLUDE_FILES
           "${CMAKE_CURRENT_BINARY_DIR}/DateTimeTestLabels.cmake"
)
