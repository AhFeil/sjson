#ifndef SJSON_TEST_HELPERS_HPP
#define SJSON_TEST_HELPERS_HPP

#include "sjson/json.hpp"

#include <cassert>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// 使用 assert，记得用 Debug 模式运行测试。
#define CHECK_EQ(actual, expected) assert((actual) == (expected))

#define CHECK_THROWS(expression)                                                                   \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(expression);                                                                    \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        assert(caught);                                                                            \
    } while (false)

namespace sjson_test {

// ---------- 构造辅助 ----------

inline sjson::Json make_array(std::initializer_list<sjson::Json> items) {
    return sjson::Json(sjson::Json::array_t(items));
}

inline sjson::Json
make_object(std::initializer_list<std::pair<const std::string, sjson::Json>> items) {
    return sjson::Json(sjson::Json::object_t(items));
}

// ---------- 序列化选项 ----------

inline sjson::SerializeOptions compact() {
    return sjson::SerializeOptions{};
}

inline sjson::SerializeOptions indented(int width, char indent_char = ' ') {
    sjson::SerializeOptions options;
    options.indent = width;
    options.indent_char = indent_char;
    return options;
}

inline sjson::SerializeOptions ascii_only() {
    sjson::SerializeOptions options;
    options.ensure_ascii = true;
    return options;
}

inline std::string dump(const sjson::Json& json,
                        const sjson::SerializeOptions& options = compact()) {
    return json.dump(options);
}

// ---------- 解析辅助 ----------

inline sjson::Json parse_json(std::string_view input) {
    return sjson::Json::parse(input);
}

// 各种不在 UTF-8 中合法的字节序列
inline std::vector<std::string> invalid_utf8_samples() {
    return {
        std::string(1, '\x80'),             // 孤立的续字节
        std::string(1, '\xBF'),             // 孤立的续字节
        std::string(1, '\xFF'),             // 非法首字节
        std::string("\xC2", 1),             // 截断的 2 字节序列
        std::string("\xC0\xAF", 2),         // 过长编码的 '/'
        std::string("\xE0\x80\x80", 3),     // 过长编码的 U+0000
        std::string("\xE4\xBD", 2),         // 截断的 3 字节序列（"你"）
        std::string("\xE4\xBD\xFF", 3),     // 3 字节序列中的非法续字节
        std::string("\xED\xA0\x80", 3),     // UTF-8 编码的代理项 U+D800
        std::string("\xF0\x9F\x98", 3),     // 截断的 4 字节序列（"😀"）
        std::string("\xF4\x90\x80\x80", 4), // 超出 U+10FFFF 的编码
    };
}

} // namespace sjson_test

#endif
