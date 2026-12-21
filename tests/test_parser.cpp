#include "parser.hpp"
#include "sjson/exception.hpp"

#include <cassert>
#include <string>
#include <string_view>

using namespace sjson;

// 期望解析 input 时抛出 SJsonParseError
static bool parse_throws(std::string_view input) {
    try {
        Parser<StandardPolicy> parser(input);
        (void)parser.get();
    } catch (const SJsonParseError&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

// 期望解析 input 时抛出 SJsonParseError，且行号、列号与预期一致（均从 1 开始）
static bool parse_throws_at(std::string_view input, unsigned row, unsigned column) {
    try {
        Parser<StandardPolicy> parser(input);
        (void)parser.get();
    } catch (const SJsonParseError& e) {
        return e.row == row && e.column == column;
    } catch (...) {
        return false;
    }
    return false;
}

int main() {
    // Null literal
    {
        Parser<StandardPolicy> parser("null");
        auto json = parser.get();
        assert(json.is_null());
    }

    // Null with surrounding whitespace
    {
        Parser<StandardPolicy> parser("  \t\n\r null \r\n\t  ");
        auto json = parser.get();
        assert(json.is_null());
    }

    // Boolean true literal
    {
        Parser<StandardPolicy> parser("true");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(json.get<bool>());
        assert(json == Json(true));
    }

    // Boolean false literal
    {
        Parser<StandardPolicy> parser("false");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(!json.get<bool>());
        assert(json == Json(false));
    }

    // Boolean with surrounding whitespace
    {
        Parser<StandardPolicy> parser(" \t\r\n true \n\r\t ");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(json.get<bool>());
    }

    {
        Parser<StandardPolicy> parser("\tfalse\t");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(!json.get<bool>());
    }

    // Number int
    {
        Parser<StandardPolicy> parser("42");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json == Json(42));
    }

    // Number int with surrounding whitespace
    {
        Parser<StandardPolicy> parser("  42  ");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    {
        Parser<StandardPolicy> parser("\t\t42\t\t");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    {
        Parser<StandardPolicy> parser("\n\r\n42\r\n\n");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number int zero
    {
        Parser<StandardPolicy> parser("0");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 0);
        assert(json == Json(0));
    }

    // Number int negative zero
    {
        Parser<StandardPolicy> parser("-0");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 0);
    }

    // Number int with plus sign
    {
        Parser<StandardPolicy> parser("+42");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number int with minus sign
    {
        Parser<StandardPolicy> parser("-42");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -42);
        assert(json == Json(-42));
    }

    // Number int negative with surrounding whitespace
    {
        Parser<StandardPolicy> parser(" \t -123 \t ");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -123);
    }

    // Number int positive with surrounding whitespace
    {
        Parser<StandardPolicy> parser("\r\n+7\r\n");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 7);
    }

    // Number int large positive (INT_MAX)
    {
        Parser<StandardPolicy> parser("2147483647");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 2147483647);
    }

    // Number int large negative (INT_MIN)
    {
        Parser<StandardPolicy> parser("-2147483648");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -2147483648);
    }

    // Number int hexadecimal
    {
        Parser<StandardPolicy> parser("0x1A");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 26);
    }

    {
        Parser<StandardPolicy> parser("0XFF");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 255);
    }

    {
        Parser<StandardPolicy> parser("-0x10");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -16);
    }

    {
        Parser<StandardPolicy> parser("+0x10");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 16);
    }

    {
        Parser<StandardPolicy> parser("  0x7fffffff  ");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 2147483647);
    }

    // Number int binary
    {
        Parser<StandardPolicy> parser("0b1010");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 10);
    }

    {
        Parser<StandardPolicy> parser("0B11111111");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 255);
    }

    {
        Parser<StandardPolicy> parser("-0b11");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -3);
    }

    // Number int octal
    {
        Parser<StandardPolicy> parser("0o17");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 15);
    }

    {
        Parser<StandardPolicy> parser("0O777");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 511);
    }

    {
        Parser<StandardPolicy> parser("-0o10");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -8);
    }

    // Number double
    {
        Parser<StandardPolicy> parser("42.0");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // Number double with surrounding whitespace
    {
        Parser<StandardPolicy> parser(" \t 3.14 \t ");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 3.14);
    }

    {
        Parser<StandardPolicy> parser("\r\n42.0\r\n");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // Number double with signs
    {
        Parser<StandardPolicy> parser("+1.5");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1.5);
    }

    {
        Parser<StandardPolicy> parser("-1.5");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -1.5);
    }

    {
        Parser<StandardPolicy> parser("-0.0");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.0);
    }

    // Number double with leading dot
    {
        Parser<StandardPolicy> parser(".5");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.5);
    }

    {
        Parser<StandardPolicy> parser("-.25");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -0.25);
    }

    // Number double with trailing dot
    {
        Parser<StandardPolicy> parser("5.");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 5.0);
    }

    // Number double with many digits
    {
        Parser<StandardPolicy> parser("123.456789");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 123.456789);
    }

    {
        Parser<StandardPolicy> parser("0.000001");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.000001);
    }

    // Number double in scientific notation
    {
        Parser<StandardPolicy> parser("1e3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        Parser<StandardPolicy> parser("1E3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        Parser<StandardPolicy> parser("1e+3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        Parser<StandardPolicy> parser("1e-3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.001);
    }

    {
        Parser<StandardPolicy> parser("-2.5E2");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -250.0);
    }

    {
        Parser<StandardPolicy> parser("1.0e2");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 100.0);
    }

    {
        Parser<StandardPolicy> parser("  -1.5e-2  ");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -0.015);
    }

    // Number double extreme values
    {
        Parser<StandardPolicy> parser("1.7976931348623157e308");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1.7976931348623157e308);
    }

    {
        Parser<StandardPolicy> parser("-1.7976931348623157e308");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -1.7976931348623157e308);
    }

    // 非法的数字：from_chars 返回值被忽略，或使用未初始化的值
    assert(parse_throws("[12abc]"));
    assert(parse_throws("[1.2.3]"));
    assert(parse_throws("[1-2]"));
    assert(parse_throws("[1e]"));
    assert(parse_throws("[1e+]"));
    assert(parse_throws("[1e999999]"));
    assert(parse_throws("[-]"));
    assert(parse_throws("[+]"));
    assert(parse_throws("[.]"));
    assert(parse_throws("[-.]"));
    assert(parse_throws("[- 1]"));
    assert(parse_throws("[-+1]"));
    assert(parse_throws("[--1]"));
    assert(parse_throws("[+-1]"));

    // 进制前缀后没有合法数字
    assert(parse_throws("[0x]"));
    assert(parse_throws("[0b]"));
    assert(parse_throws("[0o]"));
    assert(parse_throws("[0xGG]"));
    assert(parse_throws("[0b102]"));
    assert(parse_throws("[0o8]"));

    // String
    {
        Parser<StandardPolicy> parser(R"("")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>().empty());
        assert(json == Json(""));
    }

    {
        Parser<StandardPolicy> parser(R"("hello")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello");
        assert(json == Json("hello"));
    }

    // String with surrounding whitespace
    {
        Parser<StandardPolicy> parser("  \t\n \"hello\" \n\t  ");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello");
    }

    // String containing spaces
    {
        Parser<StandardPolicy> parser(R"("hello world")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello world");
    }

    {
        Parser<StandardPolicy> parser(R"("  leading and trailing  ")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "  leading and trailing  ");
    }

    // String with digits and punctuation
    {
        Parser<StandardPolicy> parser(R"("1234-5678 abc!@#")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "1234-5678 abc!@#");
    }

    // String with escape: newline
    {
        Parser<StandardPolicy> parser(R"( "line1\nline2" )");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "line1\nline2");
    }

    // String with escape: tab
    {
        Parser<StandardPolicy> parser(R"("col1\tcol2")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "col1\tcol2");
    }

    // String with escape: carriage return
    {
        Parser<StandardPolicy> parser(R"("a\rb")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\rb");
    }

    // String with escape: backspace
    {
        Parser<StandardPolicy> parser(R"("a\bb")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\bb");
    }

    // String with escape: form feed
    {
        Parser<StandardPolicy> parser(R"("a\fb")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\fb");
    }

    // String with escaped quote
    {
        Parser<StandardPolicy> parser(R"("say \"hi\"")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "say \"hi\"");
    }

    // String with escaped backslash
    {
        Parser<StandardPolicy> parser(R"("a\\b")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\\b");
    }

    // String with escaped solidus
    {
        Parser<StandardPolicy> parser(R"("a\/b")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a/b");
    }

    // String with several escapes mixed together
    {
        Parser<StandardPolicy> parser(R"("\t\n\r\b\f\\\/\"")");
        auto json = parser.get();
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "\t\n\r\b\f\\/\"");
    }

    // String with unicode escape
    // {
    //     Parser<StandardPolicy> parser(R"("\u0041")");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "A");
    // }

    // {
    //     Parser<StandardPolicy> parser(R"("\u0048\u0069")");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "Hi");
    // }

    // // String containing raw UTF-8
    // {
    //     Parser<StandardPolicy> parser(R"("你好")");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == R"(你好)");
    // }

    // === 失败用例 ===

    // 非法的 null 字面量
    assert(parse_throws("n"));
    assert(parse_throws("nu"));
    assert(parse_throws("nul"));
    assert(parse_throws("nulll"));
    assert(parse_throws("nul1"));
    assert(parse_throws("nuLL"));

    // 非法的布尔字面量
    assert(parse_throws("t"));
    assert(parse_throws("tru"));
    assert(parse_throws("truee"));
    assert(parse_throws("truE"));
    assert(parse_throws("f"));
    assert(parse_throws("fals"));
    assert(parse_throws("falsee"));
    assert(parse_throws("False"));

    // 非法的值起始字符
    assert(parse_throws("x"));
    assert(parse_throws("a"));
    assert(parse_throws("N"));
    assert(parse_throws("@"));
    assert(parse_throws(":"));
    assert(parse_throws(","));
    assert(parse_throws("]"));
    assert(parse_throws("}"));

    // 非法的字符串转义序列
    assert(parse_throws(R"("\q")"));
    assert(parse_throws(R"("\z")"));
    assert(parse_throws(R"("\x")"));
    assert(parse_throws(R"("\ ")"));
    assert(parse_throws(R"("\0")"));

    // 字符串中不允许出现未转义的控制字符
    assert(parse_throws("\"a\nb\""));
    assert(parse_throws("\"a\tb\""));
    assert(parse_throws("\"a\rb\""));
    assert(parse_throws("\"a\bb\""));
    assert(parse_throws("\"a\fb\""));

    // === 待处理的异常用例（当前实现未正确抛出，修复后取消注释）===

    // 空输入 / 只有空白：peek() 越界，属于 UB
    assert(parse_throws(""));
    assert(parse_throws("   \t\n"));

    // 字符串未闭合 / 结尾是未完成的转义：consume() 越过末尾，属于 UB
    assert(parse_throws(R"("abc)"));
    assert(parse_throws(R"("abc\)"));

    // 数字缺少有效数字：parse_double 使用了未初始化的 v
    assert(parse_throws("-"));
    assert(parse_throws("+"));
    assert(parse_throws("."));
    assert(parse_throws("-."));

    // 数字尾部存在非法字符：from_chars 的返回值被忽略
    assert(parse_throws("12abc"));
    assert(parse_throws("1.2.3"));
    assert(parse_throws("1-2"));
    assert(parse_throws("1e"));
    assert(parse_throws("1e+"));
    assert(parse_throws("1e999999"));

    // 进制前缀后没有数字
    assert(parse_throws("0x"));
    assert(parse_throws("0b"));
    assert(parse_throws("0o"));
    assert(parse_throws("0xGG"));
    assert(parse_throws("0b102"));
    assert(parse_throws("0o8"));

    // 连续符号：consume_pm_sign() 只消费一次
    assert(parse_throws("--1"));
    assert(parse_throws("+-1"));
    assert(parse_throws("-+1"));

    // 前导零不符合 JSON 标准，当前会被接受
    assert(parse_throws("01"));

    // 不完整的 \u 转义：当前直接把 'u' 当普通字符返回
    // assert(parse_throws(R"("\u")"));
    // assert(parse_throws(R"("\u12")"));
    // assert(parse_throws(R"("\uZZZZ")"));
    // assert(parse_throws(R"("\uD800")")); // 孤立的 UTF-16 代理项

    // 值后面还有多余内容：当前不检查输入是否耗尽
    assert(parse_throws("null x"));
    assert(parse_throws("true x"));
    assert(parse_throws("42 43"));

    // ===== 行号与列号 =====

    // 单行：行列均从 1 开始，指向出错的字符
    assert(parse_throws_at("x", 1, 1));
    assert(parse_throws_at("  x", 1, 3));
    assert(parse_throws_at("\t x", 1, 3));
    assert(parse_throws_at("null x", 1, 6));
    assert(parse_throws_at("true x", 1, 6));
    assert(parse_throws_at("42 43", 1, 4));
    assert(parse_throws_at("[1, x]", 1, 5));
    assert(parse_throws_at(R"({"a" xyz})", 1, 6));

    // 多行：跳过换行后行号递增，列号从新行的 1 重新开始
    assert(parse_throws_at("\nx", 2, 1));
    assert(parse_throws_at("\n  x", 2, 3));
    assert(parse_throws_at("\r\nx", 2, 1));
    assert(parse_throws_at("\n\n\nx", 4, 1));
    assert(parse_throws_at("  \n\tx", 2, 2));

    // 嵌套结构中的多行位置
    assert(parse_throws_at("[\n  1,\n  x\n]", 3, 3));
    assert(parse_throws_at("{\n  \"a\" xyz\n}", 2, 7));

    // 字符串中的非法控制字符与非法转义：位置指向该字符本身
    assert(parse_throws_at("\"a\nb\"", 1, 3));
    assert(parse_throws_at("\"a\tb\"", 1, 3));
    assert(parse_throws_at(R"("\q")", 1, 3));
}
