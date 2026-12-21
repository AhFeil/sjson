#include "sjson/exception.hpp"
#include "sjson/json.hpp"

#include <cassert>
#include <string>
#include <string_view>

using namespace sjson;

// 期望解析 input 时抛出 SJsonParseError
static bool parse_throws(std::string_view input) {
    try {
        (void)Json::parse(input);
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
        (void)Json::parse(input);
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
        auto json = Json::parse("null");
        assert(json.is_null());
    }

    // Null with surrounding whitespace
    {
        auto json = Json::parse("  \t\n\r null \r\n\t  ");
        assert(json.is_null());
    }

    // Boolean true literal
    {
        auto json = Json::parse("true");
        assert(json.is<bool>());
        assert(json.get<bool>());
        assert(json == Json(true));
    }

    // Boolean false literal
    {
        auto json = Json::parse("false");
        assert(json.is<bool>());
        assert(!json.get<bool>());
        assert(json == Json(false));
    }

    // Boolean with surrounding whitespace
    {
        auto json = Json::parse(" \t\r\n true \n\r\t ");
        assert(json.is<bool>());
        assert(json.get<bool>());
    }

    {
        auto json = Json::parse("\tfalse\t");
        assert(json.is<bool>());
        assert(!json.get<bool>());
    }

    // Number int
    {
        auto json = Json::parse("42");
        assert(json.is<int>());
        assert(json == Json(42));
    }

    // Number int with surrounding whitespace
    {
        auto json = Json::parse("  42  ");
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    {
        auto json = Json::parse("\t\t42\t\t");
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    {
        auto json = Json::parse("\n\r\n42\r\n\n");
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number int zero
    {
        auto json = Json::parse("0");
        assert(json.is<int>());
        assert(json.get<int>() == 0);
        assert(json == Json(0));
    }

    // Number int negative zero
    {
        auto json = Json::parse("-0");
        assert(json.is<int>());
        assert(json.get<int>() == 0);
    }

    // Number int with plus sign
    {
        auto json = Json::parse("+42");
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number int with minus sign
    {
        auto json = Json::parse("-42");
        assert(json.is<int>());
        assert(json.get<int>() == -42);
        assert(json == Json(-42));
    }

    // Number int negative with surrounding whitespace
    {
        auto json = Json::parse(" \t -123 \t ");
        assert(json.is<int>());
        assert(json.get<int>() == -123);
    }

    // Number int positive with surrounding whitespace
    {
        auto json = Json::parse("\r\n+7\r\n");
        assert(json.is<int>());
        assert(json.get<int>() == 7);
    }

    // Number int large positive (INT_MAX)
    {
        auto json = Json::parse("2147483647");
        assert(json.is<int>());
        assert(json.get<int>() == 2147483647);
    }

    // Number int large negative (INT_MIN)
    {
        auto json = Json::parse("-2147483648");
        assert(json.is<int>());
        assert(json.get<int>() == -2147483648);
    }

    // Number int hexadecimal
    {
        auto json = Json::parse("0x1A");
        assert(json.is<int>());
        assert(json.get<int>() == 26);
    }

    {
        auto json = Json::parse("0XFF");
        assert(json.is<int>());
        assert(json.get<int>() == 255);
    }

    {
        auto json = Json::parse("-0x10");
        assert(json.is<int>());
        assert(json.get<int>() == -16);
    }

    {
        auto json = Json::parse("+0x10");
        assert(json.is<int>());
        assert(json.get<int>() == 16);
    }

    {
        auto json = Json::parse("  0x7fffffff  ");
        assert(json.is<int>());
        assert(json.get<int>() == 2147483647);
    }

    // Number int binary
    {
        auto json = Json::parse("0b1010");
        assert(json.is<int>());
        assert(json.get<int>() == 10);
    }

    {
        auto json = Json::parse("0B11111111");
        assert(json.is<int>());
        assert(json.get<int>() == 255);
    }

    {
        auto json = Json::parse("-0b11");
        assert(json.is<int>());
        assert(json.get<int>() == -3);
    }

    // Number int octal
    {
        auto json = Json::parse("0o17");
        assert(json.is<int>());
        assert(json.get<int>() == 15);
    }

    {
        auto json = Json::parse("0O777");
        assert(json.is<int>());
        assert(json.get<int>() == 511);
    }

    {
        auto json = Json::parse("-0o10");
        assert(json.is<int>());
        assert(json.get<int>() == -8);
    }

    // Number double
    {
        auto json = Json::parse("42.0");
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // Number double with surrounding whitespace
    {
        auto json = Json::parse(" \t 3.14 \t ");
        assert(json.is<double>());
        assert(json.get<double>() == 3.14);
    }

    {
        auto json = Json::parse("\r\n42.0\r\n");
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // Number double with signs
    {
        auto json = Json::parse("+1.5");
        assert(json.is<double>());
        assert(json.get<double>() == 1.5);
    }

    {
        auto json = Json::parse("-1.5");
        assert(json.is<double>());
        assert(json.get<double>() == -1.5);
    }

    {
        auto json = Json::parse("-0.0");
        assert(json.is<double>());
        assert(json.get<double>() == 0.0);
    }

    // Number double with leading dot
    {
        auto json = Json::parse(".5");
        assert(json.is<double>());
        assert(json.get<double>() == 0.5);
    }

    {
        auto json = Json::parse("-.25");
        assert(json.is<double>());
        assert(json.get<double>() == -0.25);
    }

    // Number double with trailing dot
    {
        auto json = Json::parse("5.");
        assert(json.is<double>());
        assert(json.get<double>() == 5.0);
    }

    // Number double with many digits
    {
        auto json = Json::parse("123.456789");
        assert(json.is<double>());
        assert(json.get<double>() == 123.456789);
    }

    {
        auto json = Json::parse("0.000001");
        assert(json.is<double>());
        assert(json.get<double>() == 0.000001);
    }

    // Number double in scientific notation
    {
        auto json = Json::parse("1e3");
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        auto json = Json::parse("1E3");
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        auto json = Json::parse("1e+3");
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        auto json = Json::parse("1e-3");
        assert(json.is<double>());
        assert(json.get<double>() == 0.001);
    }

    {
        auto json = Json::parse("-2.5E2");
        assert(json.is<double>());
        assert(json.get<double>() == -250.0);
    }

    {
        auto json = Json::parse("1.0e2");
        assert(json.is<double>());
        assert(json.get<double>() == 100.0);
    }

    {
        auto json = Json::parse("  -1.5e-2  ");
        assert(json.is<double>());
        assert(json.get<double>() == -0.015);
    }

    // Number double extreme values
    {
        auto json = Json::parse("1.7976931348623157e308");
        assert(json.is<double>());
        assert(json.get<double>() == 1.7976931348623157e308);
    }

    {
        auto json = Json::parse("-1.7976931348623157e308");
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
        auto json = Json::parse(R"("")");
        assert(json.is<std::string>());
        assert(json.get<std::string>().empty());
        assert(json == Json(""));
    }

    {
        auto json = Json::parse(R"("hello")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello");
        assert(json == Json("hello"));
    }

    // String with surrounding whitespace
    {
        auto json = Json::parse("  \t\n \"hello\" \n\t  ");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello");
    }

    // String containing spaces
    {
        auto json = Json::parse(R"("hello world")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello world");
    }

    {
        auto json = Json::parse(R"("  leading and trailing  ")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "  leading and trailing  ");
    }

    // String with digits and punctuation
    {
        auto json = Json::parse(R"("1234-5678 abc!@#")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "1234-5678 abc!@#");
    }

    // String with escape: newline
    {
        auto json = Json::parse(R"( "line1\nline2" )");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "line1\nline2");
    }

    // String with escape: tab
    {
        auto json = Json::parse(R"("col1\tcol2")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "col1\tcol2");
    }

    // String with escape: carriage return
    {
        auto json = Json::parse(R"("a\rb")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\rb");
    }

    // String with escape: backspace
    {
        auto json = Json::parse(R"("a\bb")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\bb");
    }

    // String with escape: form feed
    {
        auto json = Json::parse(R"("a\fb")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\fb");
    }

    // String with escaped quote
    {
        auto json = Json::parse(R"("say \"hi\"")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "say \"hi\"");
    }

    // String with escaped backslash
    {
        auto json = Json::parse(R"("a\\b")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a\\b");
    }

    // String with escaped solidus
    {
        auto json = Json::parse(R"("a\/b")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "a/b");
    }

    // String with several escapes mixed together
    {
        auto json = Json::parse(R"("\t\n\r\b\f\\\/\"")");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "\t\n\r\b\f\\/\"");
    }

    // String with unicode escape
    // {
    //     auto json = Json::parse(R"("\u0041")");
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "A");
    // }

    // {
    //     auto json = Json::parse(R"("\u0048\u0069")");
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "Hi");
    // }

    // // String containing raw UTF-8
    // {
    //     auto json = Json::parse(R"("你好")");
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
