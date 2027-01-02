# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

cmake_minimum_required(VERSION 3.20)
# Standalone and add_subdirectory consumers share the same exported target.
set(DATETIME_VERSION 1.0.0)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(
    DateTime
    VERSION ${DATETIME_VERSION}
    DESCRIPTION "Date and calendar utilities"
    LANGUAGES CXX
  )
  set(DATETIME_STANDALONE ON)
  include(CTest)
else()
  set(DATETIME_STANDALONE OFF)
endif()
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/Cmake")
# A CMAKE_CXX_FLAGS given by the user replaces CMake's MSVC defaults, /EHsc
# among them. Without it a throw skips the destructors, so a lock is never
# released.
if(MSVC AND NOT CMAKE_CXX_FLAGS MATCHES "[/-]EH")
  string(APPEND CMAKE_CXX_FLAGS " /EHsc")
endif()
if(DATETIME_STANDALONE)
  option(BUILD_SHARED_LIBS "Build shared libraries" ON)
  set(datetime_testing_default "${BUILD_TESTING}")
else()
  set(datetime_testing_default OFF)
endif()
option(DATETIME_ENABLE_TESTING "Build DateTime tests"
       ${datetime_testing_default}
)
option(DATETIME_ENABLE_CXX_TESTS "Include native C++ tests" ON)
option(DATETIME_ENABLE_EXAMPLES "Build DateTime examples" OFF)
option(DATETIME_ENABLE_BINDINGS "Generate language bindings with XBind" OFF)
set(DATETIME_BINDINGS_LANGUAGES ""
    CACHE STRING "Languages to build (defaults to bindings/xbind.toml)"
)
option(DATETIME_ENABLE_FPML "Build the FpML conventions component" ON)
option(DATETIME_ENABLE_SANITIZER "Enable runtime sanitizers" OFF)
option(DATETIME_ENABLE_COVERAGE "Enable coverage instrumentation" OFF)
option(DATETIME_ENABLE_CLANGTIDY "Enable clang-tidy" OFF)
option(DATETIME_ENABLE_FIX "Apply clang-tidy fixes (explicit opt-in)" OFF)
option(DATETIME_ENABLE_IWYU "Enable include-what-you-use" OFF)
option(DATETIME_ENABLE_CACHE "Enable compiler caching" ON)
option(DATETIME_ENABLE_ICECC "Enable Icecream distributed compiler" OFF)
option(DATETIME_ENABLE_LTO "Enable interprocedural optimization" OFF)
set(DATETIME_CACHE_BACKEND "auto"
    CACHE STRING
          "Compiler cache backend: none, auto, ccache, sccache, buildcache"
)
set_property(
  CACHE DATETIME_CACHE_BACKEND PROPERTY STRINGS none auto ccache sccache
                                        buildcache
)
if(DATETIME_ENABLE_LTO)
  set(datetime_lto_default auto)
else()
  set(datetime_lto_default off)
endif()
set(DATETIME_LTO_MODE "${datetime_lto_default}"
    CACHE STRING "LTO mode: off, thin, full, ipo, auto"
)
set_property(CACHE DATETIME_LTO_MODE PROPERTY STRINGS off thin full ipo auto)
mark_as_advanced(
  DATETIME_ENABLE_CACHE DATETIME_CACHE_BACKEND DATETIME_ENABLE_ICECC
  DATETIME_ENABLE_CLANGTIDY DATETIME_ENABLE_FIX DATETIME_ENABLE_IWYU
)
set(DATETIME_CXX_STANDARD 20 CACHE STRING "C++ standard: 20 or 23")
set_property(CACHE DATETIME_CXX_STANDARD PROPERTY STRINGS 20 23)
if(NOT DATETIME_CXX_STANDARD MATCHES "^(20|23)$")
  message(
    FATAL_ERROR
      "DATETIME_CXX_STANDARD must be 20 or 23 (std::chrono calendar types)"
  )
endif()
set(DATETIME_SANITIZER_TYPE "address,undefined"
    CACHE STRING "Clang/GCC sanitizer list"
)
include("${CMAKE_CURRENT_SOURCE_DIR}/Cmake/OptionalLogging.cmake")
khwarizmi_find_logging()
include(DateTimeDependencies)
datetime_setup_dependencies()
file(GLOB_RECURSE datetime_sources CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
)
list(FILTER datetime_sources EXCLUDE REGEX "/src/fpml/")
file(GLOB_RECURSE datetime_headers CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
)
add_library(DateTime ${datetime_sources} ${datetime_headers})
add_library(DateTime::DateTime ALIAS DateTime)
option(KHWARIZMI_ENABLE_PROFILER "Trace financial calculations with Profiler"
       OFF
)
if(KHWARIZMI_ENABLE_PROFILER)
  if(NOT TARGET Profiler::Profiler)
    find_package(Profiler CONFIG REQUIRED)
  endif()
  target_link_libraries(DateTime PRIVATE Profiler::Profiler)
  target_compile_definitions(DateTime PRIVATE KHWARIZMI_ENABLE_PROFILER=1)
endif()
set(DATETIME_HAS_LOGGING OFF)
if(KHWARIZMI_ENABLE_LOGGING AND TARGET Logging::Logging)
  target_link_libraries(DateTime PUBLIC Logging::Logging)
  target_compile_definitions(DateTime PUBLIC DATETIME_HAS_LOGGING=1)
  set(DATETIME_HAS_LOGGING ON)
endif()
# dlopen and dladdr, for calendar/process_shared.cpp; empty where libc has them.
target_link_libraries(DateTime PRIVATE ${CMAKE_DL_LIBS})
target_compile_features(DateTime PUBLIC cxx_std_${DATETIME_CXX_STANDARD})
# Public headers use __VA_OPT__, which cl only expands with its conforming
# preprocessor, so consumers need the flag too. clang-cl always conforms.
target_compile_options(
  DateTime PUBLIC $<$<CXX_COMPILER_ID:MSVC>:/Zc:preprocessor>
)
set_target_properties(
  DateTime
  PROPERTIES CXX_EXTENSIONS OFF
             POSITION_INDEPENDENT_CODE ON
             VERSION 1.0.0
             SOVERSION 1
)
target_include_directories(
  DateTime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
         $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(BUILD_SHARED_LIBS)
  # DEFINE_SYMBOL, not a PRIVATE definition: CMake then defines it only for this
  # library's sources, so the bindings, which XBind compiles with the private
  # definitions, import the library like any other user.
  set_target_properties(DateTime PROPERTIES DEFINE_SYMBOL DATETIME_BUILDING_DLL)
  target_compile_definitions(DateTime PUBLIC DATETIME_SHARED_DEFINE)
else()
  target_compile_definitions(DateTime PUBLIC DATETIME_STATIC_DEFINE)
endif()
set_target_properties(
  DateTime
  PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin"
             LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib"
             ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/lib"
)
include(DateTimeOptions)
datetime_apply_options(DateTime)
if(DATETIME_ENABLE_FPML)
  datetime_setup_fpml_xml()
  add_library(DateTimeFpml src/fpml/conventions.cpp src/fpml/xml.cpp)
  add_library(DateTime::Fpml ALIAS DateTimeFpml)
  set_target_properties(
    DateTimeFpml
    PROPERTIES EXPORT_NAME Fpml
               CXX_EXTENSIONS OFF
               POSITION_INDEPENDENT_CODE ON
               VERSION ${DATETIME_VERSION}
               SOVERSION 1
  )
  target_link_libraries(
    DateTimeFpml PUBLIC DateTime::DateTime PRIVATE LibXml2::LibXml2
  )
  if(BUILD_SHARED_LIBS)
    set_target_properties(
      DateTimeFpml PROPERTIES DEFINE_SYMBOL DATETIME_BUILDING_DLL
    )
  endif()
  datetime_apply_options(DateTimeFpml)
  install(
    TARGETS DateTimeFpml
    EXPORT DateTimeFpmlTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  )
endif()
install(
  TARGETS DateTime
  EXPORT DateTimeTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
configure_package_config_file(
  Cmake/DateTimeConfig.cmake.in
  "${CMAKE_CURRENT_BINARY_DIR}/DateTimeConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/DateTime"
)
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/DateTimeConfigVersion.cmake"
  VERSION ${DATETIME_VERSION} COMPATIBILITY SameMajorVersion
)
install(
  EXPORT DateTimeTargets
  FILE DateTimeTargets.cmake
  NAMESPACE DateTime::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/DateTime"
)
# Exported apart from the core, so that a core-only consumer needs no LibXml2.
if(DATETIME_ENABLE_FPML)
  install(
    EXPORT DateTimeFpmlTargets
    FILE DateTimeFpmlTargets.cmake
    NAMESPACE DateTime::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/DateTime"
  )
endif()
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/DateTimeConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/DateTimeConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/DateTime"
)
if(DATETIME_ENABLE_BINDINGS)
  include(DateTimeBindings)
endif()
if(DATETIME_ENABLE_TESTING)
  enable_testing()
  if(DATETIME_ENABLE_CXX_TESTS)
    add_subdirectory(Testing/Cxx)
    include(DateTimeXBench)
  endif()
endif()
if(DATETIME_ENABLE_EXAMPLES)
  add_subdirectory(Examples/FindPackageExample)
endif()
message(STATUS "DateTime configuration")
message("  C++ standard        : ${DATETIME_CXX_STANDARD}")
message("  Shared libraries    : ${BUILD_SHARED_LIBS}")
message("  Testing             : ${DATETIME_ENABLE_TESTING}")
message("  Bindings            : ${DATETIME_ENABLE_BINDINGS}")
message("  Logging             : ${DATETIME_HAS_LOGGING}")
message("  Sanitizers          : ${DATETIME_ENABLE_SANITIZER}")
message("  Coverage            : ${DATETIME_ENABLE_COVERAGE}")
message("  Clang-tidy          : ${DATETIME_ENABLE_CLANGTIDY}")
message("  IWYU                : ${DATETIME_ENABLE_IWYU}")
message(
  "  Cache               : ${DATETIME_ENABLE_CACHE} (${DATETIME_CACHE_BACKEND})"
)
message("  Icecc               : ${DATETIME_ENABLE_ICECC}")
message("  LTO mode            : ${DATETIME_LTO_MODE}")
if(NOT DATETIME_LTO_MODE STREQUAL "off" AND (DATETIME_ENABLE_COVERAGE
                                             OR DATETIME_ENABLE_SANITIZER)
)
  message("  LTO effective       : off (coverage/sanitizer instrumentation)")
endif()

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_custom_target(
    datetime_lint
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/Scripts/lint.py"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Run DateTime lintrunner checks"
    VERBATIM
  )
endif()

install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/DateTime")
