file(
  GLOB_RECURSE sources
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/*.cxx")

file(
  GLOB_RECURSE headers
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.inl" "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

file(
  GLOB_RECURSE templates
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.hxx")
file(
  GLOB_RECURSE wrap_headers
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

list(FILTER sources EXCLUDE REGEX "${CMAKE_CURRENT_SOURCE_DIR}/Testing")
list(FILTER headers EXCLUDE REGEX "${CMAKE_CURRENT_SOURCE_DIR}/Testing")

quarisma_module_add_module(
  QUARISMA::Date
  SOURCES ${sources}
  HEADERS ${headers}
  TEMPLATES ${templates}
  WRAP_HEADERS ${wrap_headers})

quarisma_module_compile_features(QUARISMA::Date PUBLIC cxx_std_${QUARISMA_CXX_STANDARD})
quarisma_module_create_filters("${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(Date PROPERTIES CXX_INCLUDE_WHAT_YOU_USE "${INCLUDE_WHAT_YOU_USE}")
if(CLANG_TIDY_FOUND)
  quarisma_module_enable_clang_tidy(Date)
endif()
