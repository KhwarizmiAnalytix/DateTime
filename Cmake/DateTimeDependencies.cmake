include(FetchContent)
function(datetime_setup_dependencies)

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
    FetchContent_Declare(
      googletest
      GIT_REPOSITORY https://github.com/google/googletest.git
      GIT_TAG v1.17.0
      GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(googletest)
  endif()
endfunction()
