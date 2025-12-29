# if(QUARISMA_INCLUDE_CORE) file( GLOB_RECURSE quarisma_util_protobuf_files
# LIST_DIRECTORIES false "${CMAKE_CURRENT_SOURCE_DIR}/*.proto")

# if(quarisma_util_protobuf_files)

# set(DLLEXPORT_STR "dllexport_decl=UTIL_EXPORT:")

# quarisma_protobuf_generate_cpp(quarisma_util_proto_srcs quarisma_util_proto_headers
# ${DLLEXPORT_STR} ${CMAKE_CURRENT_SOURCE_DIR}  ${quarisma_util_protobuf_files})

# add_library(UtilProto OBJECT ${quarisma_util_proto_srcs}
# ${quarisma_util_proto_headers})

# target_include_directories(UtilProto PUBLIC
# $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
# $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}> $<INSTALL_INTERFACE:include>
# $<BUILD_INTERFACE:${PROTOBUF_INCLUDE_DIRS}>)
# if (MSVC) if("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang") set(EXTRA_FLAGS
# "-Wno-implicit-function-declaration" "-Wno-undefined-inline"
# "-Wno-incompatible-pointer-types" "-Wno-dllexport-explicit-instantiation-decl"
# "-Wno-microsoft-unqualified-friend" "-Wno-absolute-value"
# "-Wno-unused-variable" "-Wno-unknown-argument" "-Wno-writable-strings"
# "-Qunused-arguments") else() set(EXTRA_FLAGS "") endif()

# if (BUILD_SHARED_LIBS) set(UTIL_EXPORT "-DUTIL_EXPORT=__declspec(dllexport)")
# else() set(UTIL_EXPORT "-DUTIL_EXPORT=") endif() else() # On non-Windows, hide
# all symbols we don't need set(UTIL_EXPORT
# "-DUTIL_EXPORT=__attribute__\(\(__visibility__\(\"default\"\)\)\)")
# set_target_properties(UtilProto PROPERTIES CXX_VISIBILITY_PRESET hidden)
# set_target_properties(UtilProto PROPERTIES VISIBILITY_INLINES_HIDDEN 1)
# endif() target_compile_options(UtilProto PUBLIC "-pthread")
# quarisma_module_find_package(PACKAGE Threads) target_link_libraries(UtilProto
# PRIVATE Threads::Threads) target_compile_definitions(UtilProto PUBLIC
# ${UTIL_EXPORT} )

# set_target_properties(UtilProto PROPERTIES FOLDER Protobuf) endif() endif()

file(
  GLOB_RECURSE sources
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/*.cc" "${CMAKE_CURRENT_SOURCE_DIR}/*.cxx")

file(
  GLOB_RECURSE headers
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.inl" "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.hxx")

  file(
  GLOB_RECURSE wrap_headers
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/date/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/common/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/term_structure/surface_term_structure.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/model/*.h")

file(
  GLOB_RECURSE private_headers
  LIST_DIRECTORIES false
  "${CMAKE_CURRENT_SOURCE_DIR}/*.hxx")

list(FILTER sources EXCLUDE REGEX "${CMAKE_CURRENT_SOURCE_DIR}/Testing")
list(FILTER headers EXCLUDE REGEX "${CMAKE_CURRENT_SOURCE_DIR}/Testing")

quarisma_module_add_module(
  QUARISMA::Util
  SOURCES         ${sources}
  HEADERS         ${headers}
  PRIVATE_HEADERS ${private_headers}
  WRAP_HEADERS    ${wrap_headers})

quarisma_module_compile_features(QUARISMA::Util PUBLIC cxx_std_${QUARISMA_CXX_STANDARD})
quarisma_module_create_filters("${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(Util PROPERTIES CXX_INCLUDE_WHAT_YOU_USE "${INCLUDE_WHAT_YOU_USE}")

# if(QUARISMA_INCLUDE_CORE) quarisma_module_link(QUARISMA::Util PUBLIC
# $<TARGET_OBJECTS:UtilProto>)

# if(${QUARISMA_LINK_LOCAL_PROTOBUF}) target_link_libraries(Util INTERFACE
# protobuf::libprotobuf) else() target_link_libraries(Util PUBLIC
# protobuf::libprotobuf) endif() endif()

# install(FILES ${QUARISMA_UTIL_PROTO_HEADERS} DESTINATION include/quarisma/proto)
if(CLANG_TIDY_FOUND)
  quarisma_module_enable_clang_tidy(Util)
endif()