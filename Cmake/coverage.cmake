include_guard(GLOBAL)

function(datetime_target_apply_coverage target)
  if(NOT DATETIME_ENABLE_COVERAGE)
    return()
  endif()
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
    target_compile_options(
      ${target} PUBLIC -fprofile-instr-generate -fcoverage-mapping
    )
    target_link_options(${target} PUBLIC -fprofile-instr-generate)
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(${target} PUBLIC --coverage)
    target_link_options(${target} PUBLIC --coverage)
  else()
    message(FATAL_ERROR "Coverage requires GCC or Clang's GNU-style driver")
  endif()
endfunction()
