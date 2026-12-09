add_executable(sjson_tests
    test_json.cpp
)

target_link_libraries(sjson_tests
    PRIVATE sjson::sjson
)

add_test(
    NAME sjson_tests
    COMMAND sjson_tests
)
