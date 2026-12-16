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

add_library(
    sjson
    src/json.cpp
    src/scanner.cpp
    src/arena.cpp  # TODO 以后需要去掉
    src/parser.cpp
    src/serializer.cpp
    src/unicode.cpp
)
add_library(sjson::sjson ALIAS sjson)

target_include_directories(
    sjson
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<INSTALL_INTERFACE:include>
)

target_compile_features(sjson PUBLIC cxx_std_20)

add_executable(sjson_example examples/basic.cpp)

target_link_libraries(sjson_example PRIVATE sjson::sjson)
target_compile_definitions(
    sjson_example PRIVATE SJSON_EXAMPLE_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/examples/config.json"
)


project(
    bjson
    VERSION 0.1.0
    LANGUAGES CXX
)

add_library(
    bjson
    src/bjson.cpp
    src/retriever.cpp
    src/arena.cpp
    src/scanner.cpp
    src/json.cpp
    src/parser.cpp
    src/serializer.cpp
    src/unicode.cpp
)
add_library(sjson::bjson ALIAS bjson)

target_include_directories(
    bjson
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<INSTALL_INTERFACE:include>
)

target_compile_features(bjson PUBLIC cxx_std_20)

add_executable(bjson_example examples/bjson_basic.cpp)

target_link_libraries(bjson_example PRIVATE sjson::bjson)
target_compile_definitions(
    bjson_example PRIVATE BJSON_EXAMPLE_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/examples/config.json"
)


option(SJSON_BUILD_TESTS "Build tests" ON)

if(SJSON_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
