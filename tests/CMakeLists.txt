add_executable(sjson_tests test_json.cpp)
add_executable(sjson_parser_tests test_parser.cpp)

target_link_libraries(sjson_tests PRIVATE sjson::sjson)
target_link_libraries(sjson_parser_tests PRIVATE sjson::sjson)

target_include_directories(
    sjson_parser_tests
    PRIVATE ${PROJECT_SOURCE_DIR}/src
)

add_test(
    NAME sjson_tests
    COMMAND sjson_tests
)

add_test(
    NAME sjson_parser_tests
    COMMAND sjson_parser_tests
)
