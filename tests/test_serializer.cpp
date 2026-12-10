#include "serializer.hpp"
#include "sjson/json.hpp"

#include <cstdio>
#include <exception>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace sjson;

/*
 * 2. ensure_ascii 完全没生效

 default 分支完全不看 m_option.ensure_ascii，所有 ≥ 0x80 的字节都被 m_ss.put(c) 原样写出。所以
 ensure_ascii = true 时中文、é、emoji 都不会被转义；而且代码按字节处理，没有码点概念，天然无法生成
 UTF-16 代理对。

 解决：把「按字节遍历」改成「先解码出码点」。可以抽两个小函数：

 - decode_utf8(...)：从当前位置解出一个 char32_t，返回下一位置；
 - put_escape(char32_t cp)：输出 \uXXXX，若 cp > 0xFFFF 则拆成高代理 0xD800 + ((cp-0x10000) >> 10)
 和低代理 0xDC00 + ((cp-0x10000) & 0x3FF)。

 put_string 的逻辑变成：控制字符（< 0x20）无论哪种模式都走 put_escape；其余按 ensure_ascii
 决定是原样输出字节还是 put_escape。对象键复用 put_string，改一处两边都生效。这样 😀 才会输出
 "\ud83d\ude00"。

 3. 不做 UTF-8 校验，非法序列被静默透传

 现在是 for (unsigned char c : value) 原样拷贝，孤立续字节 \x80、截断序列、过长编码、ED A0
 80（编码的代理项）、> U+10FFFF 都会直接写入输出，而测试期望抛 SJsonSerializeError（该类已定义在
 include/sjson/exception.hpp:23）。

 解决：和上面的解码合并——解码时校验首字节/续字节范围，拒绝 overlong、拒绝 surrogate 区间、拒绝超出
 0x10FFFF，失败即 throw SJsonSerializeError(...)。注意 ensure_ascii = false 也必须校验，不能只在
 ASCII 模式下走解码。
 *
 */

// 序列化测试：全部通过 Json 类型直接构造，不使用 Parser。
//
// 期望的输出遵循 JSON 标准（RFC 8259）以及本项目的序列化约定：
// - 紧凑模式不输出多余空白；
// - 对象键按 std::map 的顺序（字节序）输出；
// - 字符串必须转义 '"'、'\\' 和 U+0000..U+001F 控制字符；
// - ensure_ascii 为 true 时，非 ASCII 字符输出为 \uXXXX（小写十六进制），
//   辅助平面字符输出为 UTF-16 代理对；
// - double 输出能精确往返的最短形式；
// - 无法表示的值（NaN、Infinity）和非法 UTF-8 必须抛出 std::exception。
//
// 当前 Serializer 尚未完全实现上述行为，因此部分用例会失败；
// 测试不会在第一个失败处中止，而是打印全部失败项并在最后返回非零退出码。

namespace {

int g_total = 0;
int g_failed = 0;

std::string quote(std::string_view text) {
    std::string out = "\"";
    for (unsigned char ch : text) {
        switch (ch) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (ch < 0x20 || ch >= 0x7f) {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\x%02x", ch);
                out += buffer;
            } else {
                out += static_cast<char>(ch);
            }
        }
    }
    out += '"';
    return out;
}

void report_failure(const char* file, int line, const std::string& message) {
    ++g_failed;
    std::fprintf(stderr, "%s:%d: FAILED: %s\n", file, line, message.c_str());
}

void check_equal(const char* file, int line, std::string_view actual, std::string_view expected,
                 const char* expression) {
    ++g_total;
    if (actual == expected) return;

    report_failure(file, line,
                   "expected " + quote(expected) + ", actual " + quote(actual) +
                       " (expr: " + expression + ")");
}

#define CHECK_EQ(actual, expected) check_equal(__FILE__, __LINE__, (actual), (expected), #actual)

#define CHECK_THROWS(expression)                                                                   \
    do {                                                                                           \
        ++g_total;                                                                                 \
        bool caught_std = false;                                                                   \
        bool caught_other = false;                                                                 \
        try {                                                                                      \
            (void)(expression);                                                                    \
        } catch (const std::exception&) {                                                          \
            caught_std = true;                                                                     \
        } catch (...) {                                                                            \
            caught_other = true;                                                                   \
        }                                                                                          \
        if (!caught_std) {                                                                         \
            report_failure(                                                                        \
                __FILE__, __LINE__,                                                                \
                std::string(caught_other ? "threw a non-std::exception" : "did not throw") +       \
                    " from: " #expression);                                                        \
        }                                                                                          \
    } while (false)

// ---------- 构造辅助 ----------

Json make_array(std::initializer_list<Json> items) {
    return Json(Json::array_t(items));
}

Json make_object(std::initializer_list<std::pair<const std::string, Json>> items) {
    return Json(Json::object_t(items));
}

SerializeOptions compact() {
    return SerializeOptions{};
}

SerializeOptions indented(int width, char indent_char = ' ') {
    SerializeOptions options;
    options.indent = width;
    options.indent_char = indent_char;
    return options;
}

SerializeOptions ascii_only() {
    SerializeOptions options;
    options.ensure_ascii = true;
    return options;
}

std::string dump(const Json& json, const SerializeOptions& options = compact()) {
    Serializer serializer(options);
    return serializer.get(json);
}

// 各种不在 UTF-8 中合法的字节序列
std::vector<std::string> invalid_utf8_samples() {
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

// ---------- 基础类型 ----------

void test_scalars() {
    CHECK_EQ(dump(Json()), "null");
    CHECK_EQ(dump(Json(nullptr)), "null");

    CHECK_EQ(dump(Json(true)), "true");
    CHECK_EQ(dump(Json(false)), "false");

    CHECK_EQ(dump(Json(0)), "0");
    CHECK_EQ(dump(Json(42)), "42");
    CHECK_EQ(dump(Json(-42)), "-42");
    CHECK_EQ(dump(Json(std::numeric_limits<int>::max())), "2147483647");
    CHECK_EQ(dump(Json(std::numeric_limits<int>::min())), "-2147483648");

    CHECK_EQ(dump(Json("")), R"("")");
    CHECK_EQ(dump(Json(std::string())), R"("")");
    CHECK_EQ(dump(Json("hello")), R"("hello")");
    CHECK_EQ(dump(Json(std::string("hello"))), R"("hello")");

    // 顶层标量不应受缩进选项影响
    CHECK_EQ(dump(Json(42), indented(2)), "42");
    CHECK_EQ(dump(Json("hi"), indented(2)), R"("hi")");
    CHECK_EQ(dump(Json(), indented(2)), "null");
}

// ---------- 数字 ----------

void test_numbers() {
    // double 输出能精确往返的最短形式
    CHECK_EQ(dump(Json(0.0)), "0");
    CHECK_EQ(dump(Json(1.0)), "1");
    CHECK_EQ(dump(Json(-1.0)), "-1");
    CHECK_EQ(dump(Json(42.0)), "42");
    CHECK_EQ(dump(Json(-7.0)), "-7");

    CHECK_EQ(dump(Json(0.5)), "0.5");
    CHECK_EQ(dump(Json(-0.25)), "-0.25");
    CHECK_EQ(dump(Json(3.14)), "3.14");
    CHECK_EQ(dump(Json(123.456789)), "123.456789");
    CHECK_EQ(dump(Json(3.141592653589793)), "3.141592653589793");
    CHECK_EQ(dump(Json(0.1)), "0.1");

    // 指数形式（最短表示）
    CHECK_EQ(dump(Json(1e6)), "1e+06");
    CHECK_EQ(dump(Json(1e-6)), "1e-06");
    CHECK_EQ(dump(Json(1e20)), "1e+20");
    CHECK_EQ(dump(Json(1e-20)), "1e-20");
    CHECK_EQ(dump(Json(1e100)), "1e+100");
    CHECK_EQ(dump(Json(1e-100)), "1e-100");

    // 浮点边界
    CHECK_EQ(dump(Json(std::numeric_limits<double>::max())), "1.7976931348623157e+308");
    CHECK_EQ(dump(Json(std::numeric_limits<double>::lowest())), "-1.7976931348623157e+308");
    CHECK_EQ(dump(Json(std::numeric_limits<double>::min())), "2.2250738585072014e-308");
    CHECK_EQ(dump(Json(std::numeric_limits<double>::denorm_min())), "5e-324");

    // 整型边界不应被格式化成科学计数法
    CHECK_EQ(dump(Json(-2147483647 - 1)), "-2147483648");
    CHECK_EQ(dump(Json(2147483647)), "2147483647");
}

// ---------- 字符串转义 ----------

void test_strings() {
    CHECK_EQ(dump(Json("hello \"world\"")), R"("hello \"world\"")");
    CHECK_EQ(dump(Json("C:\\Users\\Alice")), R"("C:\\Users\\Alice")");
    CHECK_EQ(dump(Json("a/b")), R"("a/b")");
    CHECK_EQ(dump(Json("\\\\")), R"("\\\\")");
    CHECK_EQ(dump(Json("\"\"")), R"("\"\"")");

    // 短转义
    CHECK_EQ(dump(Json("\b\f\n\r\t")), R"("\b\f\n\r\t")");
    CHECK_EQ(dump(Json("\n")), R"("\n")");
    CHECK_EQ(dump(Json("\t")), R"("\t")");

    // 其他控制字符使用 \u00XX
    CHECK_EQ(dump(Json(std::string(1, '\x00'))), R"("\u0000")");
    CHECK_EQ(dump(Json(std::string(1, '\x01'))), R"("\u0001")");
    CHECK_EQ(dump(Json(std::string(1, '\x0b'))), R"("\u000b")");
    CHECK_EQ(dump(Json(std::string(1, '\x1f'))), R"("\u001f")");

    // 字符串内部的 NUL 不能被截断
    CHECK_EQ(dump(Json(std::string("a\0b", 3))), R"("a\u0000b")");
    CHECK_EQ(dump(Json(std::string("\0\0", 2))), R"("\u0000\u0000")");

    // U+0000..U+001F 全部控制字符
    {
        std::string raw;
        std::string expected = "\"";
        for (int c = 0; c < 0x20; ++c)
            raw.push_back(static_cast<char>(c));
        for (int c = 0; c < 0x20; ++c) {
            switch (c) {
            case '\b':
                expected += "\\b";
                break;
            case '\f':
                expected += "\\f";
                break;
            case '\n':
                expected += "\\n";
                break;
            case '\r':
                expected += "\\r";
                break;
            case '\t':
                expected += "\\t";
                break;
            default: {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                expected += buffer;
            }
            }
        }
        expected += '"';
        CHECK_EQ(dump(Json(raw)), expected);
    }

    // 可打印 ASCII 原样输出（双引号和反斜杠除外）
    {
        std::string raw;
        std::string expected = "\"";
        for (int c = 0x20; c <= 0x7e; ++c)
            raw.push_back(static_cast<char>(c));
        for (char c : raw) {
            if (c == '"' || c == '\\') expected += '\\';
            expected += c;
        }
        expected += '"';
        CHECK_EQ(dump(Json(raw)), expected);
    }

    // 对象键同样需要转义
    CHECK_EQ(dump(make_object({{"a\"b", Json(1)}})), R"({"a\"b":1})");
    CHECK_EQ(dump(make_object({{"a\\b", Json(1)}})), R"({"a\\b":1})");
    CHECK_EQ(dump(make_object({{"a\nb", Json(1)}})), R"({"a\nb":1})");
    CHECK_EQ(dump(make_object({{std::string(1, '\x01'), Json(1)}})), R"({"\u0001":1})");
}

// ---------- Unicode ----------

void test_unicode() {
    // 默认（ensure_ascii = false）：输出原始 UTF-8
    CHECK_EQ(dump(Json("你好，世界")), R"("你好，世界")");
    CHECK_EQ(dump(Json("😀")), R"("😀")");
    CHECK_EQ(dump(Json("café")), R"("café")");
    CHECK_EQ(dump(Json("€")), R"("€")");
    CHECK_EQ(dump(Json("e\u0301")), "\"e\u0301\""); // 组合字符原样输出
    CHECK_EQ(dump(make_object({{"你好", Json("世界")}})), R"({"你好":"世界"})");

    // ensure_ascii = true：非 ASCII 输出为 \uXXXX（小写十六进制）
    CHECK_EQ(dump(Json("abc"), ascii_only()), R"("abc")");
    CHECK_EQ(dump(Json("café"), ascii_only()), R"("caf\u00e9")");
    CHECK_EQ(dump(Json("€"), ascii_only()), R"("\u20ac")");
    CHECK_EQ(dump(Json("你好"), ascii_only()), R"("\u4f60\u597d")");
    CHECK_EQ(dump(Json("你好，世界"), ascii_only()), R"("\u4f60\u597d\uff0c\u4e16\u754c")");

    // 辅助平面字符 -> UTF-16 代理对
    CHECK_EQ(dump(Json("😀"), ascii_only()), R"("\ud83d\ude00")");
    CHECK_EQ(dump(Json("😀😀"), ascii_only()), R"("\ud83d\ude00\ud83d\ude00")");

    // 混合内容
    CHECK_EQ(dump(Json("aé😀"), ascii_only()), R"("a\u00e9\ud83d\ude00")");

    // 控制字符在 ensure_ascii 模式下仍使用短转义
    CHECK_EQ(dump(Json("\n\t"), ascii_only()), R"("\n\t")");
    CHECK_EQ(dump(Json(std::string(1, '\x01')), ascii_only()), R"("\u0001")");

    // U+2028 / U+2029
    CHECK_EQ(dump(Json("\xE2\x80\xA8"), ascii_only()), R"("\u2028")");
    CHECK_EQ(dump(Json("\xE2\x80\xA9"), ascii_only()), R"("\u2029")");

    // ensure_ascii 模式下的对象键
    CHECK_EQ(dump(make_object({{"你好", Json(1)}}), ascii_only()), R"({"\u4f60\u597d":1})");
    CHECK_EQ(dump(make_object({{"😀", Json(1)}}), ascii_only()), R"({"\ud83d\ude00":1})");
}

// ---------- 数组 ----------

void test_arrays() {
    CHECK_EQ(dump(make_array({})), "[]");
    CHECK_EQ(dump(make_array({Json(1)})), "[1]");
    CHECK_EQ(dump(make_array({Json(1), Json(2), Json(3)})), "[1,2,3]");

    // 保持顺序，不做排序
    CHECK_EQ(dump(make_array({Json(3), Json(1), Json(2)})), "[3,1,2]");

    // 混合类型
    CHECK_EQ(dump(make_array({Json(nullptr), Json(true), Json(false), Json(42), Json(-7), Json(3.5),
                              Json("hi")})),
             R"([null,true,false,42,-7,3.5,"hi"])");

    // 空值元素
    CHECK_EQ(dump(make_array({Json(""), make_object({}), make_array({})})), R"(["",{},[]])");

    // 嵌套数组
    CHECK_EQ(dump(make_array({Json(1), make_array({Json(2), Json(3)}), make_array({})})),
             "[1,[2,3],[]]");
    CHECK_EQ(dump(make_array({make_array({make_array({Json(1)})})})), "[[[1]]]");
    CHECK_EQ(dump(make_array({make_object({{"a", Json(1)}}), make_object({{"b", Json(2)}})})),
             R"([{"a":1},{"b":2}])");

    // 大量元素
    {
        constexpr int n = 100;
        Json::array_t values;
        std::string expected = "[";
        for (int i = 0; i < n; ++i) {
            if (i > 0) expected += ',';
            values.emplace_back(i);
            expected += std::to_string(i);
        }
        expected += ']';

        CHECK_EQ(dump(Json(std::move(values))), expected);
    }
}

// ---------- 对象 ----------

void test_objects() {
    CHECK_EQ(dump(make_object({})), "{}");
    CHECK_EQ(dump(make_object({{"a", Json(1)}})), R"({"a":1})");

    // std::map 按 key 排序，与插入顺序无关
    CHECK_EQ(dump(make_object({{"b", Json(2)}, {"a", Json(1)}, {"c", Json(3)}})),
             R"({"a":1,"b":2,"c":3})");

    // 字节序：大写字母在小写字母之前
    CHECK_EQ(dump(make_object({{"a", Json(1)}, {"Z", Json(2)}})), R"({"Z":2,"a":1})");

    // 按字符串比较，而不是按数字比较
    CHECK_EQ(dump(make_object({{"2", Json(2)}, {"10", Json(10)}})), R"({"10":10,"2":2})");

    // 空键
    CHECK_EQ(dump(make_object({{"", Json(1)}})), R"({"":1})");

    // 嵌套对象与数组
    CHECK_EQ(dump(make_object({{"user", make_object({{"name", Json("Alice")}})},
                               {"scores", make_array({Json(90), Json(95)})}})),
             R"({"scores":[90,95],"user":{"name":"Alice"}})");

    // 对象包含所有 JSON 类型
    CHECK_EQ(
        dump(make_object({{"null", Json()},
                          {"bool", Json(false)},
                          {"int", Json(7)},
                          {"double", Json(1.5)},
                          {"string", Json("s")},
                          {"array", make_array({Json(1)})},
                          {"object", make_object({{"k", Json("v")}})}})),
        R"({"array":[1],"bool":false,"double":1.5,"int":7,"null":null,"object":{"k":"v"},"string":"s"})");

    // 深嵌套
    CHECK_EQ(dump(make_object({{"a", make_object({{"b", make_object({{"c", Json(1)}})}})}})),
             R"({"a":{"b":{"c":1}}})");
}

// ---------- 缩进输出 ----------

void test_pretty_print() {
    // 空容器始终是紧凑的
    CHECK_EQ(dump(make_array({}), indented(2)), "[]");
    CHECK_EQ(dump(make_object({}), indented(2)), "{}");

    // 数组
    CHECK_EQ(dump(make_array({Json(1), Json(2)}), indented(2)), "[\n  1,\n  2\n]");
    CHECK_EQ(dump(make_array({Json(1), Json(2)}), indented(4)), "[\n    1,\n    2\n]");

    // 对象：冒号后有一个空格
    CHECK_EQ(dump(make_object({{"a", Json(1)}, {"b", Json(2)}}), indented(2)),
             "{\n  \"a\": 1,\n  \"b\": 2\n}");

    // 多级嵌套的缩进层级
    {
        Json nested = make_object({
            {"a", Json(1)},
            {"b", make_array({Json(2), make_array({Json(3), Json(4)})})},
        });

        const char* expected = "{\n"
                               "  \"a\": 1,\n"
                               "  \"b\": [\n"
                               "    2,\n"
                               "    [\n"
                               "      3,\n"
                               "      4\n"
                               "    ]\n"
                               "  ]\n"
                               "}";
        CHECK_EQ(dump(nested, indented(2)), expected);
    }

    // 四空格缩进的嵌套对象
    {
        Json nested = make_object({{"a", make_object({{"b", Json(1)}})}});

        const char* expected = "{\n"
                               "    \"a\": {\n"
                               "        \"b\": 1\n"
                               "    }\n"
                               "}";
        CHECK_EQ(dump(nested, indented(4)), expected);
    }

    // 自定义缩进字符：制表符
    CHECK_EQ(dump(make_object({{"a", Json(1)}}), indented(1, '\t')), "{\n\t\"a\": 1\n}");
    CHECK_EQ(dump(make_array({Json(1), make_array({Json(2)})}), indented(1, '\t')),
             "[\n\t1,\n\t[\n\t\t2\n\t]\n]");

    // indent = 0：只换行，不缩进
    CHECK_EQ(dump(make_object({{"a", Json(1)}}), indented(0)), "{\n\"a\": 1\n}");
    CHECK_EQ(dump(make_array({Json(1), Json(2)}), indented(0)), "[\n1,\n2\n]");

    // 深层嵌套数组
    {
        Json nested = make_array({Json(1), make_array({Json(2), make_array({Json(3)})})});

        const char* expected = "[\n"
                               "  1,\n"
                               "  [\n"
                               "    2,\n"
                               "    [\n"
                               "      3\n"
                               "    ]\n"
                               "  ]\n"
                               "]";
        CHECK_EQ(dump(nested, indented(2)), expected);
    }

    // 嵌套空容器
    CHECK_EQ(dump(make_object({{"a", make_array({})}, {"b", make_object({})}}), indented(2)),
             "{\n  \"a\": [],\n  \"b\": {}\n}");

    // 空键
    CHECK_EQ(dump(make_object({{"", Json(1)}}), indented(2)), "{\n  \"\": 1\n}");
}

// ---------- 选项组合 ----------

void test_options_combined() {
    SerializeOptions options = indented(2);
    options.ensure_ascii = true;

    Json json = make_object({
        {"名字", Json("小明")},
        {"tags", make_array({Json("é"), Json("😀")})},
        {"num", Json(3.5)},
    });

    // 键按字节序排序：num < tags < 名字；非 ASCII 全部转义
    const char* expected = "{\n"
                           "  \"num\": 3.5,\n"
                           "  \"tags\": [\n"
                           "    \"\\u00e9\",\n"
                           "    \"\\ud83d\\ude00\"\n"
                           "  ],\n"
                           "  \"\\u540d\\u5b57\": \"\\u5c0f\\u660e\"\n"
                           "}";
    CHECK_EQ(dump(json, options), expected);

    // 紧凑 + ensure_ascii
    CHECK_EQ(dump(json, ascii_only()),
             R"({"num":3.5,"tags":["\u00e9","\ud83d\ude00"],"\u540d\u5b57":"\u5c0f\u660e"})");
}

// ---------- 异常用例 ----------

void test_exceptions() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    // JSON 无法表示 NaN / Infinity
    CHECK_THROWS(dump(Json(nan)));
    CHECK_THROWS(dump(Json(inf)));
    CHECK_THROWS(dump(Json(-inf)));
    CHECK_THROWS(dump(Json(nan), indented(2)));
    CHECK_THROWS(dump(Json(inf), ascii_only()));
    CHECK_THROWS(dump(make_array({Json(nan)})));
    CHECK_THROWS(dump(make_object({{"x", Json(inf)}})));

    // 非法 UTF-8 必须被拒绝（值和键、两种 ascii 模式）
    for (const std::string& bad : invalid_utf8_samples()) {
        Json value(bad);
        CHECK_THROWS(dump(value));
        CHECK_THROWS(dump(value, ascii_only()));

        Json object = make_object({{bad, Json(1)}});
        CHECK_THROWS(dump(object));
        CHECK_THROWS(dump(object, ascii_only()));
    }
}

// ---------- Serializer / Json::dump 接口 ----------

void test_serializer_api() {
    // Json::dump
    {
        const SerializeOptions options = compact();
        CHECK_EQ(Json(42).dump(options), "42");
        CHECK_EQ(make_array({Json(1), Json(2)}).dump(options), "[1,2]");
        CHECK_EQ(make_object({{"a", Json(1)}}).dump(indented(2)), "{\n  \"a\": 1\n}");
        CHECK_EQ(Json("你好").dump(ascii_only()), R"("\u4f60\u597d")");
    }

    // 同一个 Serializer 多次调用 get 应该得到相同结果（不应累积输出）
    {
        Serializer serializer(compact());
        const Json json(42);

        CHECK_EQ(serializer.get(json), "42");
        CHECK_EQ(serializer.get(json), "42");
    }

    {
        Serializer serializer(indented(2));
        const Json json = make_array({Json(1), Json(2)});
        const std::string first = serializer.get(json);

        CHECK_EQ(first, "[\n  1,\n  2\n]");
        CHECK_EQ(serializer.get(json), first);
    }
}

} // namespace

int main() {
    test_scalars();
    test_numbers();
    test_strings();
    test_unicode();
    test_arrays();
    test_objects();
    test_pretty_print();
    test_options_combined();
    test_exceptions();
    test_serializer_api();

    std::printf("serializer tests: %d/%d checks passed\n", g_total - g_failed, g_total);
    if (g_failed != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
    }
    return g_failed == 0 ? 0 : 1;
}
