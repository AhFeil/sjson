#include "parser.hpp"

#include <cassert>
#include <string>

using namespace sjson;

int main() {
    // Null literal
    {
        Parser parser("null");
        auto json = parser.get();
        assert(json.is_null());
    }

    // Null with surrounding whitespace
    {
        Parser parser("  \t\n\r null \r\n\t  ");
        auto json = parser.get();
        assert(json.is_null());
    }

    // Boolean true literal
    {
        Parser parser("true");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(json.get<bool>());
        assert(json == Json(true));
    }

    // Boolean false literal
    {
        Parser parser("false");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(!json.get<bool>());
        assert(json == Json(false));
    }

    // Boolean with surrounding whitespace
    {
        Parser parser(" \t\r\n true \n\r\t ");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(json.get<bool>());
    }

    {
        Parser parser("\tfalse\t");
        auto json = parser.get();
        assert(json.is<bool>());
        assert(!json.get<bool>());
    }

    // Number int
    {
        Parser parser("42");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json == Json(42));
    }

    // Number int with surrounding whitespace
    {
        Parser parser("  42  ");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    {
        Parser parser("\t\t42\t\t");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    {
        Parser parser("\n\r\n42\r\n\n");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number int zero
    {
        Parser parser("0");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 0);
        assert(json == Json(0));
    }

    // Number int negative zero
    {
        Parser parser("-0");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 0);
    }

    // Number int with plus sign
    {
        Parser parser("+42");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number int with minus sign
    {
        Parser parser("-42");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -42);
        assert(json == Json(-42));
    }

    // Number int negative with surrounding whitespace
    {
        Parser parser(" \t -123 \t ");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -123);
    }

    // Number int positive with surrounding whitespace
    {
        Parser parser("\r\n+7\r\n");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 7);
    }

    // Number int large positive (INT_MAX)
    {
        Parser parser("2147483647");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 2147483647);
    }

    // Number int large negative (INT_MIN)
    {
        Parser parser("-2147483648");
        auto json = parser.get();
        // assert(json.is<int>());
        // assert(json.get<int>() == -2147483648);  // TODO
    }

    // Number int hexadecimal
    {
        Parser parser("0x1A");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 26);
    }

    {
        Parser parser("0XFF");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 255);
    }

    {
        Parser parser("-0x10");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -16);
    }

    {
        Parser parser("+0x10");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 16);
    }

    {
        Parser parser("  0x7fffffff  ");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 2147483647);
    }

    // Number int binary
    {
        Parser parser("0b1010");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 10);
    }

    {
        Parser parser("0B11111111");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 255);
    }

    {
        Parser parser("-0b11");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -3);
    }

    // Number int octal
    {
        Parser parser("0o17");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 15);
    }

    {
        Parser parser("0O777");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == 511);
    }

    {
        Parser parser("-0o10");
        auto json = parser.get();
        assert(json.is<int>());
        assert(json.get<int>() == -8);
    }

    // Number double
    {
        Parser parser("42.0");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // Number double with surrounding whitespace
    {
        Parser parser(" \t 3.14 \t ");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 3.14);
    }

    {
        Parser parser("\r\n42.0\r\n");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // Number double with signs
    {
        Parser parser("+1.5");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1.5);
    }

    {
        Parser parser("-1.5");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -1.5);
    }

    {
        Parser parser("-0.0");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.0);
    }

    // Number double with leading dot
    {
        Parser parser(".5");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.5);
    }

    {
        Parser parser("-.25");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -0.25);
    }

    // Number double with trailing dot
    {
        Parser parser("5.");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 5.0);
    }

    // Number double with many digits
    {
        Parser parser("123.456789");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 123.456789);
    }

    {
        Parser parser("0.000001");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.000001);
    }

    // Number double in scientific notation
    {
        Parser parser("1e3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        Parser parser("1E3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        Parser parser("1e+3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1000.0);
    }

    {
        Parser parser("1e-3");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 0.001);
    }

    {
        Parser parser("-2.5E2");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -250.0);
    }

    {
        Parser parser("1.0e2");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 100.0);
    }

    {
        Parser parser("  -1.5e-2  ");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -0.015);
    }

    // Number double extreme values
    {
        Parser parser("1.7976931348623157e308");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == 1.7976931348623157e308);
    }

    {
        Parser parser("-1.7976931348623157e308");
        auto json = parser.get();
        assert(json.is<double>());
        assert(json.get<double>() == -1.7976931348623157e308);
    }

    // // String
    // {
    //     Parser parser("\"\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>().empty());
    //     assert(json == Json(""));
    // }

    // {
    //     Parser parser("\"hello\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "hello");
    //     assert(json == Json("hello"));
    // }

    // // String with surrounding whitespace
    // {
    //     Parser parser("  \t\n \"hello\" \n\t  ");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "hello");
    // }

    // // String containing spaces
    // {
    //     Parser parser("\"hello world\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "hello world");
    // }

    // {
    //     Parser parser("\"  leading and trailing  \"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "  leading and trailing  ");
    // }

    // // String with digits and punctuation
    // {
    //     Parser parser("\"1234-5678 abc!@#\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "1234-5678 abc!@#");
    // }

    // // String with escape: newline
    // {
    //     Parser parser("\"line1\\nline2\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "line1\nline2");
    // }

    // // String with escape: tab
    // {
    //     Parser parser("\"col1\\tcol2\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "col1\tcol2");
    // }

    // // String with escape: carriage return
    // {
    //     Parser parser("\"a\\rb\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "a\rb");
    // }

    // // String with escape: backspace
    // {
    //     Parser parser("\"a\\bb\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "a\bb");
    // }

    // // String with escape: form feed
    // {
    //     Parser parser("\"a\\fb\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "a\fb");
    // }

    // // String with escaped quote
    // {
    //     Parser parser("\"say \\\"hi\\\"\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "say \"hi\"");
    // }

    // // String with escaped backslash
    // {
    //     Parser parser("\"a\\\\b\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "a\\b");
    // }

    // // String with escaped solidus
    // {
    //     Parser parser("\"a\\/b\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "a/b");
    // }

    // // String with several escapes mixed together
    // {
    //     Parser parser("\"\\t\\n\\r\\b\\f\\\\\\/\\\"\"");
    //     auto json = parser.get();
    //     assert(json.is<std::string>());
    //     assert(json.get<std::string>() == "\t\n\r\b\f\\/\"");
    // }

    // // String with unicode escape
    // // {
    // //     Parser parser("\"\\u0041\"");
    // //     auto json = parser.get();
    // //     assert(json.is<std::string>());
    // //     assert(json.get<std::string>() == "A");
    // // }

    // // {
    // //     Parser parser("\"\\u0048\\u0069\"");
    // //     auto json = parser.get();
    // //     assert(json.is<std::string>());
    // //     assert(json.get<std::string>() == "Hi");
    // // }

    // // // String containing raw UTF-8
    // // {
    // //     Parser parser("\"\xE4\xBD\xA0\xE5\xA5\xBD\"");
    // //     auto json = parser.get();
    // //     assert(json.is<std::string>());
    // //     assert(json.get<std::string>() == "\xE4\xBD\xA0\xE5\xA5\xBD");
    // // }
}
