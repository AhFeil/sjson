cmake_minimum_required(VERSION 3.20)

project(
    sjson
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SJSON_BUILD_SJSON "Build sjson library" ON)
option(SJSON_BUILD_BJSON "Build bjson library" ON)
option(SJSON_BUILD_EXAMPLES "Build examples" ON)
option(SJSON_BUILD_TESTS "Build tests" ON)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(SJSON_BUILD_MEMORY_BENCH_DEFAULT ON)
else()
  set(SJSON_BUILD_MEMORY_BENCH_DEFAULT OFF)
endif()
option(SJSON_BUILD_MEMORY_BENCH "Build memory benchmark" ${SJSON_BUILD_MEMORY_BENCH_DEFAULT})

if(SJSON_BUILD_SJSON OR SJSON_BUILD_BJSON)
  add_library(
      sjson_common
      src/json.cpp
      src/scanner.cpp
      src/arena.cpp  # TODO 以后需要去掉
      src/parser.cpp
      src/serializer.cpp
      src/unicode.cpp
  )

  target_include_directories(
      sjson_common
      PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
             $<INSTALL_INTERFACE:include>
  )

  target_compile_features(sjson_common PUBLIC cxx_std_20)
endif()

if(SJSON_BUILD_SJSON)
  add_library(sjson INTERFACE)
  target_link_libraries(sjson INTERFACE sjson_common)
  add_library(sjson::sjson ALIAS sjson)
endif()

if(SJSON_BUILD_BJSON)
  add_library(bjson STATIC
      src/bjson.cpp
      src/retriever.cpp
  )
  target_link_libraries(bjson PUBLIC sjson_common)
  add_library(sjson::bjson ALIAS bjson)
endif()

if(SJSON_BUILD_EXAMPLES)
  if(SJSON_BUILD_SJSON)
    add_executable(sjson_example examples/basic.cpp)

    target_link_libraries(sjson_example PRIVATE sjson::sjson)
    target_compile_definitions(
        sjson_example PRIVATE SJSON_EXAMPLE_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/examples/config.json"
    )
  endif()

  if(SJSON_BUILD_BJSON)
    add_executable(bjson_example examples/bjson_basic.cpp)

    target_link_libraries(bjson_example PRIVATE sjson::bjson)
    target_compile_definitions(
        bjson_example PRIVATE BJSON_EXAMPLE_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/examples/config.json"
    )
  endif()
endif()

if(SJSON_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(SJSON_BUILD_MEMORY_BENCH AND SJSON_BUILD_SJSON AND SJSON_BUILD_BJSON)
  add_executable(memory_bench benchmarks/memory_bench.cpp)
  target_link_libraries(memory_bench PRIVATE sjson::sjson sjson::bjson)

  set(SJSON_BENCH_VENDOR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/yyjson_benchmark/vendor")
  if(EXISTS "${SJSON_BENCH_VENDOR_DIR}/yyjson/src/yyjson.c")
    enable_language(C)
    add_library(yyjson_mem STATIC "${SJSON_BENCH_VENDOR_DIR}/yyjson/src/yyjson.c")
    target_include_directories(yyjson_mem PUBLIC "${SJSON_BENCH_VENDOR_DIR}/yyjson/src")
    target_link_libraries(memory_bench PRIVATE yyjson_mem)
    target_compile_definitions(memory_bench PRIVATE MEMORY_BENCH_HAS_YYJSON=1)
  endif()
  if(EXISTS "${SJSON_BENCH_VENDOR_DIR}/rapidjson/include/rapidjson/document.h")
    target_include_directories(memory_bench PRIVATE "${SJSON_BENCH_VENDOR_DIR}/rapidjson/include")
    target_compile_definitions(memory_bench PRIVATE MEMORY_BENCH_HAS_RAPIDJSON=1)
  endif()
endif()
