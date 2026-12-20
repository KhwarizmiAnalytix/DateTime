# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
function(datetime_setup_dependencies)

endfunction()

function(datetime_setup_fpml_xml)
  if(NOT TARGET LibXml2::LibXml2)
    find_package(
      LibXml2
      2.15.4
      EXACT
      QUIET
      CONFIG
      NAMES
      LibXml2
      libxml2
    )
  endif()
  if(NOT TARGET LibXml2::LibXml2)
    enable_language(C)
    # SIMULATE_ID covers clang++, which targets MSVC without setting MSVC.
    if(WIN32 AND (MSVC OR CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"))
      # libxml2 compiles a version resource, and rc.exe reads its include path
      # from the INCLUDE variable. A shell that has not run vcvars64.bat leaves
      # it empty, so winver.h is not found: take the path from the Windows SDK
      # that rc.exe is in.
      enable_language(RC)
      if(CMAKE_RC_COMPILER)
        get_filename_component(_rc_version_dir "${CMAKE_RC_COMPILER}" DIRECTORY)
        get_filename_component(_rc_version_dir "${_rc_version_dir}" DIRECTORY)
        get_filename_component(_sdk_version "${_rc_version_dir}" NAME)
        get_filename_component(_sdk_root "${_rc_version_dir}/../.." ABSOLUTE)
        foreach(_part um shared)
          set(_sdk_include "${_sdk_root}/Include/${_sdk_version}/${_part}")
          if(IS_DIRECTORY "${_sdk_include}")
            string(APPEND CMAKE_RC_FLAGS " -I\"${_sdk_include}\"")
          endif()
        endforeach()
      endif()
    endif()
    set(LIBXML2_WITH_PROGRAMS OFF CACHE BOOL "" FORCE)
    set(LIBXML2_WITH_TESTS OFF CACHE BOOL "" FORCE)
    set(LIBXML2_WITH_PYTHON OFF CACHE BOOL "" FORCE)
    set(LIBXML2_WITH_ICONV OFF CACHE BOOL "" FORCE)
    set(LIBXML2_WITH_MODULES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
      datetime_libxml2
      URL https://download.gnome.org/sources/libxml2/2.15/libxml2-2.15.4.tar.xz
      URL_HASH
        SHA256=98087fd181d9070724f3fbc65c7377db03038eb92bd882374daff44940138821
      # download.gnome.org redirects to a mirror that can stall mid-transfer.
      # Without a timeout the download waits forever; with one, CMake's
      # download script retries (curl code 28) and may reach another mirror.
      INACTIVITY_TIMEOUT 30
      TIMEOUT 600
    )
    FetchContent_MakeAvailable(datetime_libxml2)
    set_target_properties(LibXml2 PROPERTIES POSITION_INDEPENDENT_CODE ON)
  endif()
endfunction()

# Only the FpML tests use XML; DateTime's public target has no XML dependency.
function(datetime_setup_test_xml)
  if(NOT TARGET tinyxml2::tinyxml2)
    find_package(tinyxml2 11.0.0 EXACT QUIET CONFIG)
  endif()
  if(NOT TARGET tinyxml2::tinyxml2)
    FetchContent_Declare(
      datetime_tinyxml2
      GIT_REPOSITORY https://github.com/leethomason/tinyxml2.git
      GIT_TAG 11.0.0
      GIT_SHALLOW TRUE
      SOURCE_SUBDIR datetime-source-only
    )
    # Populate the single-file parser without adding its tests or install rules.
    FetchContent_MakeAvailable(datetime_tinyxml2)
    add_library(
      datetime_test_xml STATIC "${datetime_tinyxml2_SOURCE_DIR}/tinyxml2.cpp"
    )
    target_include_directories(
      datetime_test_xml SYSTEM PUBLIC "${datetime_tinyxml2_SOURCE_DIR}"
    )
    add_library(tinyxml2::tinyxml2 ALIAS datetime_test_xml)
  endif()
endfunction()
function(datetime_setup_gtest)
  find_package(GTest 1.14 QUIET CONFIG)
  if(NOT TARGET GTest::gtest_main)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    # Shared gmock_main fails to link with Windows clang++.
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
      googletest
      GIT_REPOSITORY https://github.com/google/googletest.git
      GIT_TAG v1.17.0
      GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(googletest)
  endif()
endfunction()
