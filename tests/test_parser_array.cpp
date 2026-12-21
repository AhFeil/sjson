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

// 解析 input 并断言顶层是数组，返回数组内容
static Json::array_t parse_array(std::string_view input) {
    Parser<StandardPolicy> parser(input);
    auto json = parser.get();
    assert(json.is<Json::array_t>());
    return json.get<Json::array_t>();
}

int main() {
    // === 空数组 ===
    {
        Parser<StandardPolicy> parser("[]");
        auto json = parser.get();
        assert(json.is<Json::array_t>());
        assert(json.get<Json::array_t>().empty());
    }

    {
        auto arr = parse_array("[ ]");
        assert(arr.empty());
    }

    {
        auto arr = parse_array("[   ]");
        assert(arr.empty());
    }

    {
        auto arr = parse_array("\t\r\n[ \t\r\n ]\r\n\t");
        assert(arr.empty());
    }

    // === 单元素数组 ===
    {
        auto arr = parse_array("[null]");
        assert(arr.size() == 1);
        assert(arr[0].is_null());
    }

    {
        auto arr = parse_array("[ true ]");
        assert(arr.size() == 1);
        assert(arr[0].is<bool>());
        assert(arr[0].get<bool>());
    }

    {
        auto arr = parse_array("[false]");
        assert(arr.size() == 1);
        assert(arr[0].is<bool>());
        assert(!arr[0].get<bool>());
    }

    {
        auto arr = parse_array("[42]");
        assert(arr.size() == 1);
        assert(arr[0].is<int>());
        assert(arr[0].get<int>() == 42);
    }

    {
        auto arr = parse_array("[-7]");
        assert(arr.size() == 1);
        assert(arr[0].is<int>());
        assert(arr[0].get<int>() == -7);
    }

    {
        auto arr = parse_array("[3.5]");
        assert(arr.size() == 1);
        assert(arr[0].is<double>());
        assert(arr[0].get<double>() == 3.5);
    }

    {
        auto arr = parse_array(R"(["hello"])");
        assert(arr.size() == 1);
        assert(arr[0].is<std::string>());
        assert(arr[0].get<std::string>() == "hello");
    }

    {
        auto arr = parse_array("[[]]");
        assert(arr.size() == 1);
        assert(arr[0].is<Json::array_t>());
        assert(arr[0].get<Json::array_t>().empty());
    }

    {
        auto arr = parse_array("[ [ 1 , 2 ] ]");
        assert(arr.size() == 1);
        assert(arr[0].is<Json::array_t>());
        const auto& inner = arr[0].get<Json::array_t>();
        assert(inner.size() == 2);
        assert(inner[0].get<int>() == 1);
        assert(inner[1].get<int>() == 2);
    }

    // === 多元素数组 ===
    {
        auto arr = parse_array("[1,2,3]");
        assert(arr.size() == 3);
        assert(arr[0].is<int>() && arr[0].get<int>() == 1);
        assert(arr[1].is<int>() && arr[1].get<int>() == 2);
        assert(arr[2].is<int>() && arr[2].get<int>() == 3);
    }

    {
        auto arr = parse_array("[ 1 , 2 , 3 ]");
        assert(arr.size() == 3);
        assert(arr[0].get<int>() == 1);
        assert(arr[1].get<int>() == 2);
        assert(arr[2].get<int>() == 3);
    }

    {
        auto arr = parse_array("[\n\t1,\r\n\t2,\n\t3\n]");
        assert(arr.size() == 3);
        assert(arr[0].get<int>() == 1);
        assert(arr[1].get<int>() == 2);
        assert(arr[2].get<int>() == 3);
    }

    // 混合类型
    {
        auto arr = parse_array(R"([null,true,false,42,-7,3.5,"hi"])");
        assert(arr.size() == 7);
        assert(arr[0].is_null());
        assert(arr[1].is<bool>() && arr[1].get<bool>());
        assert(arr[2].is<bool>() && !arr[2].get<bool>());
        assert(arr[3].is<int>() && arr[3].get<int>() == 42);
        assert(arr[4].is<int>() && arr[4].get<int>() == -7);
        assert(arr[5].is<double>() && arr[5].get<double>() == 3.5);
        assert(arr[6].is<std::string>() && arr[6].get<std::string>() == "hi");
    }

    // === 数字元素的多种写法 ===
    {
        auto arr = parse_array("[0,-0,+42,0x1A,0XFF,0b1010,0B11,0o17,0O777,-0x10]");
        assert(arr.size() == 10);
        assert(arr[0].is<int>() && arr[0].get<int>() == 0);
        assert(arr[1].is<int>() && arr[1].get<int>() == 0);
        assert(arr[2].is<int>() && arr[2].get<int>() == 42);
        assert(arr[3].is<int>() && arr[3].get<int>() == 26);
        assert(arr[4].is<int>() && arr[4].get<int>() == 255);
        assert(arr[5].is<int>() && arr[5].get<int>() == 10);
        assert(arr[6].is<int>() && arr[6].get<int>() == 3);
        assert(arr[7].is<int>() && arr[7].get<int>() == 15);
        assert(arr[8].is<int>() && arr[8].get<int>() == 511);
        assert(arr[9].is<int>() && arr[9].get<int>() == -16);
    }

    {
        auto arr = parse_array("[1.5,-2.5,1e3,1E-3,1e+3,.5,-.25,5.,123.456789]");
        assert(arr.size() == 9);
        assert(arr[0].is<double>() && arr[0].get<double>() == 1.5);
        assert(arr[1].is<double>() && arr[1].get<double>() == -2.5);
        assert(arr[2].is<double>() && arr[2].get<double>() == 1000.0);
        assert(arr[3].is<double>() && arr[3].get<double>() == 0.001);
        assert(arr[4].is<double>() && arr[4].get<double>() == 1000.0);
        assert(arr[5].is<double>() && arr[5].get<double>() == 0.5);
        assert(arr[6].is<double>() && arr[6].get<double>() == -0.25);
        assert(arr[7].is<double>() && arr[7].get<double>() == 5.0);
        assert(arr[8].is<double>() && arr[8].get<double>() == 123.456789);
    }

    {
        auto arr = parse_array("[1.7976931348623157e308,-1.7976931348623157e308]");
        assert(arr.size() == 2);
        assert(arr[0].is<double>() && arr[0].get<double>() == 1.7976931348623157e308);
        assert(arr[1].is<double>() && arr[1].get<double>() == -1.7976931348623157e308);
    }

    // === 字符串元素 ===
    {
        auto arr = parse_array(R"(["", "hello", "hello world"])");
        assert(arr.size() == 3);
        assert(arr[0].get<std::string>().empty());
        assert(arr[1].get<std::string>() == "hello");
        assert(arr[2].get<std::string>() == "hello world");
    }

    // 字符串中允许出现与 JSON 语法冲突的字符
    {
        auto arr = parse_array(R"(["a,b", "[]", "[1,2]", "{}", "null", "true", "42", ":"])");
        assert(arr.size() == 8);
        assert(arr[0].get<std::string>() == "a,b");
        assert(arr[1].get<std::string>() == "[]");
        assert(arr[2].get<std::string>() == "[1,2]");
        assert(arr[3].get<std::string>() == "{}");
        assert(arr[4].get<std::string>() == "null");
        assert(arr[5].get<std::string>() == "true");
        assert(arr[6].get<std::string>() == "42");
        assert(arr[7].get<std::string>() == ":");
    }

    // 字符串中的转义
    {
        auto arr = parse_array(R"(["say \"hi\"", "a\\b", "a\/b"])");
        assert(arr.size() == 3);
        assert(arr[0].get<std::string>() == "say \"hi\"");
        assert(arr[1].get<std::string>() == "a\\b");
        assert(arr[2].get<std::string>() == "a/b");
    }

    {
        auto arr = parse_array(R"(["line1\nline2", "col1\tcol2", "a\rb", "a\bb", "a\fb"])");
        assert(arr.size() == 5);
        assert(arr[0].get<std::string>() == "line1\nline2");
        assert(arr[1].get<std::string>() == "col1\tcol2");
        assert(arr[2].get<std::string>() == "a\rb");
        assert(arr[3].get<std::string>() == "a\bb");
        assert(arr[4].get<std::string>() == "a\fb");
    }

    // 字符串中包含原始 UTF-8
    {
        auto arr = parse_array(R"(["你好", "世界"])");
        assert(arr.size() == 2);
        assert(arr[0].get<std::string>() == "你好");
        assert(arr[1].get<std::string>() == "世界");
    }

    // === 嵌套数组 ===
    {
        auto arr = parse_array("[[],[[]],[[[]]]]");
        assert(arr.size() == 3);
        assert(arr[0].get<Json::array_t>().empty());
        assert(arr[1].get<Json::array_t>().size() == 1);
        assert(arr[1].get<Json::array_t>()[0].get<Json::array_t>().empty());
        assert(arr[2].get<Json::array_t>().size() == 1);
        assert(arr[2].get<Json::array_t>()[0].get<Json::array_t>().size() == 1);
    }

    {
        auto arr = parse_array("[[1,2],[3,4]]");
        assert(arr.size() == 2);
        const auto& first = arr[0].get<Json::array_t>();
        const auto& second = arr[1].get<Json::array_t>();
        assert(first.size() == 2);
        assert(second.size() == 2);
        assert(first[0].get<int>() == 1);
        assert(first[1].get<int>() == 2);
        assert(second[0].get<int>() == 3);
        assert(second[1].get<int>() == 4);
    }

    {
        auto arr = parse_array("[1,[2,[3,[4,5]]],null]");
        assert(arr.size() == 3);
        assert(arr[0].get<int>() == 1);
        assert(arr[2].is_null());

        const auto& l1 = arr[1].get<Json::array_t>();
        assert(l1.size() == 2);
        assert(l1[0].get<int>() == 2);
        assert(l1[1].is<Json::array_t>());

        const auto& l2 = l1[1].get<Json::array_t>();
        assert(l2.size() == 2);
        assert(l2[0].get<int>() == 3);
        assert(l2[1].is<Json::array_t>());

        const auto& l3 = l2[1].get<Json::array_t>();
        assert(l3.size() == 2);
        assert(l3[0].get<int>() == 4);
        assert(l3[1].get<int>() == 5);
    }

    {
        auto arr = parse_array(R"([[true,false],[null],["a","b"]])");
        assert(arr.size() == 3);
        assert(arr[0].get<Json::array_t>().size() == 2);
        assert(arr[0].get<Json::array_t>()[0].get<bool>());
        assert(!arr[0].get<Json::array_t>()[1].get<bool>());
        assert(arr[1].get<Json::array_t>()[0].is_null());
        assert(arr[2].get<Json::array_t>()[0].get<std::string>() == "a");
        assert(arr[2].get<Json::array_t>()[1].get<std::string>() == "b");
    }

    // === 大量元素 ===
    {
        constexpr int n = 100;
        std::string input = "[";
        for (int i = 0; i < n; ++i) {
            if (i > 0) input.push_back(',');
            input += std::to_string(i);
        }
        input.push_back(']');

        auto arr = parse_array(input);
        assert(arr.size() == static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            assert(arr[static_cast<std::size_t>(i)].is<int>());
            assert(arr[static_cast<std::size_t>(i)].get<int>() == i);
        }
    }

    // 大量嵌套数组
    {
        constexpr int n = 100;
        std::string input = "[";
        for (int i = 0; i < n; ++i) {
            if (i > 0) input.push_back(',');
            input += "[]";
        }
        input.push_back(']');

        auto arr = parse_array(input);
        assert(arr.size() == static_cast<std::size_t>(n));
        for (const auto& item : arr) {
            assert(item.is<Json::array_t>());
            assert(item.get<Json::array_t>().empty());
        }
    }

    // === 失败用例 ===

    // 缺少逗号
    assert(parse_throws("[1 2]"));
    assert(parse_throws("[1 2 3]"));
    assert(parse_throws("[null true]"));
    assert(parse_throws("[true false]"));
    assert(parse_throws(R"(["a" "b"])"));
    assert(parse_throws("[[] []]"));
    assert(parse_throws("[1 2,3]"));

    // 逗号使用错误：开头逗号、连续逗号、只有逗号
    assert(parse_throws("[ , ]"));
    assert(parse_throws("[,]"));
    assert(parse_throws("[,1]"));
    assert(parse_throws("[1,,2]"));
    assert(parse_throws("[1,2,,3]"));
    assert(parse_throws("[null,,true]"));

    // 括号不匹配
    assert(parse_throws("[}"));
    assert(parse_throws("[1}"));
    assert(parse_throws("[1,2}"));
    assert(parse_throws("[[1,2])"));

    // 非法的字面量
    assert(parse_throws("[nul]"));
    assert(parse_throws("[nulll]"));
    assert(parse_throws("[nullx]"));
    assert(parse_throws("[nul1]"));
    assert(parse_throws("[nuLL]"));
    assert(parse_throws("[tru]"));
    assert(parse_throws("[truee]"));
    assert(parse_throws("[truE]"));
    assert(parse_throws("[fals]"));
    assert(parse_throws("[falsee]"));
    assert(parse_throws("[False]"));
    assert(parse_throws("[NULL]"));
    assert(parse_throws("[True]"));

    // 非法的值起始字符
    assert(parse_throws("[x]"));
    assert(parse_throws("[a]"));
    assert(parse_throws("[@]"));
    assert(parse_throws("[:]"));
    assert(parse_throws("[;]"));
    assert(parse_throws("[&]"));
    assert(parse_throws("['a']"));
    assert(parse_throws("[=]"));
    assert(parse_throws("[\\]"));

    // 字符串中的非法转义
    assert(parse_throws(R"(["\q"])"));
    assert(parse_throws(R"(["\z"])"));
    assert(parse_throws(R"(["\x41"])"));
    assert(parse_throws(R"(["a\0b"])"));
    assert(parse_throws(R"(["\ "])"));

    // 字符串中不允许出现未转义的控制字符
    assert(parse_throws("[\"a\nb\"]"));
    assert(parse_throws("[\"a\tb\"]"));
    assert(parse_throws("[\"a\rb\"]"));
    assert(parse_throws("[\"a\bb\"]"));
    assert(parse_throws("[\"a\fb\"]"));

    // === 待处理的用例（当前实现未按 JSON 标准处理，修复后取消注释）===

    // 尾随逗号不符合 JSON 标准，当前会被接受
    assert(parse_throws("[1,]"));
    assert(parse_throws("[1,2,]"));
    assert(parse_throws("[null,]"));
    assert(parse_throws("[[] , ]"));

    // 数组结束后还有多余输入：当前不检查输入是否耗尽
    assert(parse_throws("[]]"));
    assert(parse_throws("[1]]"));
    assert(parse_throws("[[1]]]"));
    assert(parse_throws("[1]x"));
    assert(parse_throws("[1] [2]"));
    assert(parse_throws("[] {}"));

    // 数组未闭合 / 结尾是未完成的值：peek()/consume() 越过末尾，属于 UB
    assert(parse_throws("["));
    assert(parse_throws("[   "));
    assert(parse_throws("[1"));
    assert(parse_throws("[1,"));
    assert(parse_throws("[1,2"));
    assert(parse_throws("[["));
    assert(parse_throws("[[1,2]"));
    assert(parse_throws("[[1],"));
    assert(parse_throws("[1,2)")); // ')' 不是数字结束符，数字会吞掉它直到输入末尾
    assert(parse_throws("[\"abc]"));
    assert(parse_throws("[\"abc\\]"));
}
