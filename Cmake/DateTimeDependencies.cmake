include(FetchContent)
function(datetime_setup_dependencies)
  find_package(nlohmann_json 3.11 QUIET CONFIG)
  if(NOT TARGET nlohmann_json::nlohmann_json)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    set(JSON_Install ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
      nlohmann_json
      GIT_REPOSITORY https://github.com/nlohmann/json.git
      GIT_TAG v3.12.0
      GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
  endif()
  find_package(magic_enum 0.9 QUIET CONFIG)
  if(NOT TARGET magic_enum::magic_enum)
    set(MAGIC_ENUM_OPT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(MAGIC_ENUM_OPT_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
      magic_enum
      GIT_REPOSITORY https://github.com/Neargye/magic_enum.git
      GIT_TAG v0.9.8
      GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(magic_enum)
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
