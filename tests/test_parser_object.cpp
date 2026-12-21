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

// 解析 input 并断言顶层是对象，返回对象内容
static Json::object_t parse_object(std::string_view input) {
    Parser<StandardPolicy> parser(input);
    auto json = parser.get();
    assert(json.is<Json::object_t>());
    return json.get<Json::object_t>();
}

int main() {
    // === 空对象 ===
    {
        Parser<StandardPolicy> parser("{}");
        auto json = parser.get();
        assert(json.is<Json::object_t>());
        assert(json.get<Json::object_t>().empty());
    }

    {
        auto obj = parse_object("{ }");
        assert(obj.empty());
    }

    {
        auto obj = parse_object("{   }");
        assert(obj.empty());
    }

    {
        auto obj = parse_object("\t\r\n{ \t\r\n }\r\n\t");
        assert(obj.empty());
    }

    // === 单个键值对 ===
    {
        auto obj = parse_object(R"({"a":null})");
        assert(obj.size() == 1);
        assert(obj.at("a").is_null());
    }

    {
        auto obj = parse_object(R"({"a":true})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<bool>());
        assert(obj.at("a").get<bool>());
    }

    {
        auto obj = parse_object(R"({"a":false})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<bool>());
        assert(!obj.at("a").get<bool>());
    }

    {
        auto obj = parse_object(R"({"a":42})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<int>());
        assert(obj.at("a").get<int>() == 42);
    }

    {
        auto obj = parse_object(R"({"a":-7})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<int>());
        assert(obj.at("a").get<int>() == -7);
    }

    {
        auto obj = parse_object(R"({"a":3.5})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<double>());
        assert(obj.at("a").get<double>() == 3.5);
    }

    {
        auto obj = parse_object(R"({"a":"hello"})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<std::string>());
        assert(obj.at("a").get<std::string>() == "hello");
    }

    {
        auto obj = parse_object(R"({"a":[]})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<Json::array_t>());
        assert(obj.at("a").get<Json::array_t>().empty());
    }

    {
        auto obj = parse_object(R"({"a":{}})");
        assert(obj.size() == 1);
        assert(obj.at("a").is<Json::object_t>());
        assert(obj.at("a").get<Json::object_t>().empty());
    }

    // 冒号两侧的空白
    {
        auto obj = parse_object("{ \"a\" : 1 }");
        assert(obj.size() == 1);
        assert(obj.at("a").get<int>() == 1);
    }

    {
        auto obj = parse_object("{\n\t\"a\"\r\n\t:\n\t1\n}");
        assert(obj.size() == 1);
        assert(obj.at("a").get<int>() == 1);
    }

    // === 多个键值对 ===
    {
        auto obj = parse_object(R"({"a":1,"b":2,"c":3})");
        assert(obj.size() == 3);
        assert(obj.at("a").get<int>() == 1);
        assert(obj.at("b").get<int>() == 2);
        assert(obj.at("c").get<int>() == 3);
    }

    {
        auto obj = parse_object(R"({ "a" : 1 , "b" : 2 , "c" : 3 })");
        assert(obj.size() == 3);
        assert(obj.at("a").get<int>() == 1);
        assert(obj.at("b").get<int>() == 2);
        assert(obj.at("c").get<int>() == 3);
    }

    {
        auto obj = parse_object("{\n\t\"a\":1,\r\n\t\"b\":2,\n\t\"c\":3\n}");
        assert(obj.size() == 3);
        assert(obj.at("a").get<int>() == 1);
        assert(obj.at("b").get<int>() == 2);
        assert(obj.at("c").get<int>() == 3);
    }

    // 混合类型
    {
        auto obj = parse_object(
            R"({"null":null,"true":true,"false":false,"int":42,"neg":-7,"dbl":3.5,"str":"hi","arr":[],"obj":{}})");
        assert(obj.size() == 9);
        assert(obj.at("null").is_null());
        assert(obj.at("true").is<bool>() && obj.at("true").get<bool>());
        assert(obj.at("false").is<bool>() && !obj.at("false").get<bool>());
        assert(obj.at("int").is<int>() && obj.at("int").get<int>() == 42);
        assert(obj.at("neg").is<int>() && obj.at("neg").get<int>() == -7);
        assert(obj.at("dbl").is<double>() && obj.at("dbl").get<double>() == 3.5);
        assert(obj.at("str").is<std::string>() && obj.at("str").get<std::string>() == "hi");
        assert(obj.at("arr").is<Json::array_t>() && obj.at("arr").get<Json::array_t>().empty());
        assert(obj.at("obj").is<Json::object_t>() && obj.at("obj").get<Json::object_t>().empty());
    }

    // === 键的多种写法 ===

    // 键可以是与 JSON 语法冲突的字符串
    {
        auto obj =
            parse_object(R"({"":1," ":2,"null":3,"true":4,"42":5,"a,b":6,"a:b":7,"[]":8,"{}":9})");
        assert(obj.size() == 9);
        assert(obj.at("").get<int>() == 1);
        assert(obj.at(" ").get<int>() == 2);
        assert(obj.at("null").get<int>() == 3);
        assert(obj.at("true").get<int>() == 4);
        assert(obj.at("42").get<int>() == 5);
        assert(obj.at("a,b").get<int>() == 6);
        assert(obj.at("a:b").get<int>() == 7);
        assert(obj.at("[]").get<int>() == 8);
        assert(obj.at("{}").get<int>() == 9);
    }

    // 键中的转义
    {
        auto obj = parse_object(R"({"say \"hi\"":1,"a\\b":2,"a\/b":3})");
        assert(obj.size() == 3);
        assert(obj.at("say \"hi\"").get<int>() == 1);
        assert(obj.at("a\\b").get<int>() == 2);
        assert(obj.at("a/b").get<int>() == 3);
    }

    {
        auto obj = parse_object(R"({"a\nb":1,"a\tb":2,"a\rb":3,"a\bb":4,"a\fb":5})");
        assert(obj.size() == 5);
        assert(obj.at("a\nb").get<int>() == 1);
        assert(obj.at("a\tb").get<int>() == 2);
        assert(obj.at("a\rb").get<int>() == 3);
        assert(obj.at("a\bb").get<int>() == 4);
        assert(obj.at("a\fb").get<int>() == 5);
    }

    // 键中包含原始 UTF-8
    {
        auto obj = parse_object(R"({"你好":1,"世界":2})");
        assert(obj.size() == 2);
        assert(obj.at("你好").get<int>() == 1);
        assert(obj.at("世界").get<int>() == 2);
    }

    // === 值的多种写法 ===

    // 数字
    {
        auto obj = parse_object(
            R"({"a":0,"b":-0,"c":+42,"d":0x1A,"e":0XFF,"f":0b1010,"g":0B11,"h":0o17,"i":0O777,"j":-0x10})");
        assert(obj.size() == 10);
        assert(obj.at("a").is<int>() && obj.at("a").get<int>() == 0);
        assert(obj.at("b").is<int>() && obj.at("b").get<int>() == 0);
        assert(obj.at("c").is<int>() && obj.at("c").get<int>() == 42);
        assert(obj.at("d").is<int>() && obj.at("d").get<int>() == 26);
        assert(obj.at("e").is<int>() && obj.at("e").get<int>() == 255);
        assert(obj.at("f").is<int>() && obj.at("f").get<int>() == 10);
        assert(obj.at("g").is<int>() && obj.at("g").get<int>() == 3);
        assert(obj.at("h").is<int>() && obj.at("h").get<int>() == 15);
        assert(obj.at("i").is<int>() && obj.at("i").get<int>() == 511);
        assert(obj.at("j").is<int>() && obj.at("j").get<int>() == -16);
    }

    {
        auto obj = parse_object(
            R"({"a":1.5,"b":-2.5,"c":1e3,"d":1E-3,"e":1e+3,"f":.5,"g":-.25,"h":5.,"i":123.456789})");
        assert(obj.size() == 9);
        assert(obj.at("a").is<double>() && obj.at("a").get<double>() == 1.5);
        assert(obj.at("b").is<double>() && obj.at("b").get<double>() == -2.5);
        assert(obj.at("c").is<double>() && obj.at("c").get<double>() == 1000.0);
        assert(obj.at("d").is<double>() && obj.at("d").get<double>() == 0.001);
        assert(obj.at("e").is<double>() && obj.at("e").get<double>() == 1000.0);
        assert(obj.at("f").is<double>() && obj.at("f").get<double>() == 0.5);
        assert(obj.at("g").is<double>() && obj.at("g").get<double>() == -0.25);
        assert(obj.at("h").is<double>() && obj.at("h").get<double>() == 5.0);
        assert(obj.at("i").is<double>() && obj.at("i").get<double>() == 123.456789);
    }

    {
        auto obj = parse_object(R"({"max":1.7976931348623157e308,"min":-1.7976931348623157e308})");
        assert(obj.size() == 2);
        assert(obj.at("max").is<double>() && obj.at("max").get<double>() == 1.7976931348623157e308);
        assert(obj.at("min").is<double>() &&
               obj.at("min").get<double>() == -1.7976931348623157e308);
    }

    // 字符串
    {
        auto obj = parse_object(R"({"empty":"","hello":"hello","space":"hello world"})");
        assert(obj.size() == 3);
        assert(obj.at("empty").get<std::string>().empty());
        assert(obj.at("hello").get<std::string>() == "hello");
        assert(obj.at("space").get<std::string>() == "hello world");
    }

    // 字符串中允许出现与 JSON 语法冲突的字符
    {
        auto obj = parse_object(
            R"({"comma":"a,b","brackets":"[]","nested":"[1,2]","braces":"{}","lit":"null","colon":":"})");
        assert(obj.size() == 6);
        assert(obj.at("comma").get<std::string>() == "a,b");
        assert(obj.at("brackets").get<std::string>() == "[]");
        assert(obj.at("nested").get<std::string>() == "[1,2]");
        assert(obj.at("braces").get<std::string>() == "{}");
        assert(obj.at("lit").get<std::string>() == "null");
        assert(obj.at("colon").get<std::string>() == ":");
    }

    // 字符串中的转义
    {
        auto obj = parse_object(R"({"esc":"say \"hi\"","back":"a\\b","slash":"a\/b"})");
        assert(obj.size() == 3);
        assert(obj.at("esc").get<std::string>() == "say \"hi\"");
        assert(obj.at("back").get<std::string>() == "a\\b");
        assert(obj.at("slash").get<std::string>() == "a/b");
    }

    {
        auto obj = parse_object(
            R"({"nl":"line1\nline2","tab":"col1\tcol2","cr":"a\rb","bs":"a\bb","ff":"a\fb"})");
        assert(obj.size() == 5);
        assert(obj.at("nl").get<std::string>() == "line1\nline2");
        assert(obj.at("tab").get<std::string>() == "col1\tcol2");
        assert(obj.at("cr").get<std::string>() == "a\rb");
        assert(obj.at("bs").get<std::string>() == "a\bb");
        assert(obj.at("ff").get<std::string>() == "a\fb");
    }

    // 字符串中包含原始 UTF-8
    {
        auto obj = parse_object(R"({"zh":"你好","world":"世界"})");
        assert(obj.size() == 2);
        assert(obj.at("zh").get<std::string>() == "你好");
        assert(obj.at("world").get<std::string>() == "世界");
    }

    // === 嵌套 ===
    {
        auto obj = parse_object(R"({"a":{"b":{"c":1}}})");
        assert(obj.size() == 1);
        const auto& a = obj.at("a").get<Json::object_t>();
        assert(a.size() == 1);
        const auto& b = a.at("b").get<Json::object_t>();
        assert(b.size() == 1);
        assert(b.at("c").get<int>() == 1);
    }

    {
        auto obj = parse_object(R"({"a":{"b":{"c":{"d":{"e":1}}}}})");
        assert(obj.size() == 1);
        const auto& v = obj.at("a")
                            .get<Json::object_t>()
                            .at("b")
                            .get<Json::object_t>()
                            .at("c")
                            .get<Json::object_t>()
                            .at("d")
                            .get<Json::object_t>()
                            .at("e");
        assert(v.is<int>() && v.get<int>() == 1);
    }

    // 对象与数组组合
    {
        auto obj = parse_object(R"({"a":[1,2],"b":{"c":[3,4]}})");
        assert(obj.size() == 2);
        const auto& a = obj.at("a").get<Json::array_t>();
        assert(a.size() == 2);
        assert(a[0].get<int>() == 1);
        assert(a[1].get<int>() == 2);
        const auto& b = obj.at("b").get<Json::object_t>();
        const auto& c = b.at("c").get<Json::array_t>();
        assert(c.size() == 2);
        assert(c[0].get<int>() == 3);
        assert(c[1].get<int>() == 4);
    }

    // 数组中的元素是对象
    {
        auto obj = parse_object(R"({"list":[{"id":1},{"id":2}]})");
        assert(obj.size() == 1);
        const auto& list = obj.at("list").get<Json::array_t>();
        assert(list.size() == 2);
        assert(list[0].get<Json::object_t>().at("id").get<int>() == 1);
        assert(list[1].get<Json::object_t>().at("id").get<int>() == 2);
    }

    {
        auto obj = parse_object(R"({"arr":[{"a":1},[2,3]],"obj":{"x":[null,true]},"empty":{}})");
        assert(obj.size() == 3);
        const auto& arr = obj.at("arr").get<Json::array_t>();
        assert(arr.size() == 2);
        assert(arr[0].get<Json::object_t>().at("a").get<int>() == 1);
        assert(arr[1].get<Json::array_t>()[0].get<int>() == 2);
        assert(arr[1].get<Json::array_t>()[1].get<int>() == 3);
        const auto& x = obj.at("obj").get<Json::object_t>().at("x").get<Json::array_t>();
        assert(x.size() == 2);
        assert(x[0].is_null());
        assert(x[1].is<bool>() && x[1].get<bool>());
        assert(obj.at("empty").get<Json::object_t>().empty());
    }

    // === 大量键值对 ===
    {
        constexpr int n = 100;
        std::string input = "{";
        for (int i = 0; i < n; ++i) {
            if (i > 0) input.push_back(',');
            input += "\"k" + std::to_string(i) + "\":" + std::to_string(i);
        }
        input.push_back('}');

        auto obj = parse_object(input);
        assert(obj.size() == static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const auto& v = obj.at("k" + std::to_string(i));
            assert(v.is<int>());
            assert(v.get<int>() == i);
        }
    }

    // 对象后允许空白
    {
        auto obj = parse_object("{\"a\":1}  \t\r\n ");
        assert(obj.size() == 1);
        assert(obj.at("a").get<int>() == 1);
    }

    // === 失败用例 ===

    // 键必须是双引号字符串
    assert(parse_throws("{a:1}"));
    assert(parse_throws("{1:2}"));
    assert(parse_throws("{true:1}"));
    assert(parse_throws("{null:1}"));
    assert(parse_throws("{[]:1}"));
    assert(parse_throws("{:1}"));
    assert(parse_throws("{'a':1}"));

    // 缺少冒号
    assert(parse_throws(R"({"a" 1})"));
    assert(parse_throws(R"({"a"})"));
    assert(parse_throws(R"({"a" "b":1})"));

    // 冒号重复
    assert(parse_throws(R"({"a"::1})"));

    // 缺少值
    assert(parse_throws(R"({"a":})"));
    assert(parse_throws(R"({"a":,})"));
    assert(parse_throws(R"({"a":,"b":1})"));
    assert(parse_throws(R"({"a":1,"b":})"));

    // 缺少逗号
    assert(parse_throws(R"({"a":1 "b":2})"));
    assert(parse_throws(R"({"a":1 {"b":2})"));
    assert(parse_throws(R"({"a":1 "b":2,"c":3})"));

    // 逗号使用错误
    assert(parse_throws("{,}"));
    assert(parse_throws(R"({,"a":1})"));
    assert(parse_throws(R"({"a":1,,})"));
    assert(parse_throws(R"({"a":1,,"b":2})"));
    assert(parse_throws(R"({"a":1, ,"b":2})"));

    // 尾随逗号
    assert(parse_throws(R"({"a":1,})"));
    assert(parse_throws(R"({"a":1,"b":2,})"));
    assert(parse_throws(R"({"a":{} , })"));

    // 重复键
    assert(parse_throws(R"({"a":1,"a":2})"));
    assert(parse_throws(R"({"a":1,"a":1})"));
    assert(parse_throws(R"({"x":{"a":1,"a":2}})"));
    assert(parse_throws(R"({"a":{},"a":{}})"));

    // 括号不匹配
    assert(parse_throws("{]"));
    assert(parse_throws(R"({"a":1])"));
    assert(parse_throws(R"({"a":{]})"));

    // 非法的字面量值
    assert(parse_throws(R"({"a":nul})"));
    assert(parse_throws(R"({"a":nulll})"));
    assert(parse_throws(R"({"a":nullx})"));
    assert(parse_throws(R"({"a":tru})"));
    assert(parse_throws(R"({"a":truee})"));
    assert(parse_throws(R"({"a":truE})"));
    assert(parse_throws(R"({"a":fals})"));
    assert(parse_throws(R"({"a":falsee})"));
    assert(parse_throws(R"({"a":False})"));
    assert(parse_throws(R"({"a":NULL})"));
    assert(parse_throws(R"({"a":True})"));

    // 非法的值起始字符
    assert(parse_throws(R"({"a":x})"));
    assert(parse_throws(R"({"a":@})"));
    assert(parse_throws(R"({"a":'a'})"));
    assert(parse_throws(R"({"a":;})"));
    assert(parse_throws(R"({"a":[})"));
    assert(parse_throws(R"({"a":{]})"));

    // 字符串中的非法转义（键和值）
    assert(parse_throws(R"({"\q":1})"));
    assert(parse_throws(R"({"a":"\q"})"));
    assert(parse_throws(R"({"a":"\x41"})"));
    assert(parse_throws(R"({"a":"\0"})"));

    // 字符串中不允许出现未转义的控制字符（键和值）
    assert(parse_throws("{\"a\nb\":1}"));
    assert(parse_throws("{\"a\tb\":1}"));
    assert(parse_throws("{\"a\":\"a\nb\"}"));
    assert(parse_throws("{\"a\":\"a\tb\"}"));

    // 最大递归深度：恰好 MAX_RECURSION_LEVEL 层允许通过，超过一层抛出异常
    {
        auto nested = [](unsigned depth) {
            std::string input;
            for (unsigned i = 0; i < depth; ++i)
                input += R"({"a":)";
            input += "null";
            for (unsigned i = 0; i < depth; ++i)
                input += "}";
            return input;
        };

        auto ok = parse_object(nested(Parser<StandardPolicy>::MAX_RECURSION_LEVEL));
        assert(ok.size() == 1);
        assert(parse_throws(nested(Parser<StandardPolicy>::MAX_RECURSION_LEVEL + 1)));
    }

    // 对象结束后还有多余输入
    assert(parse_throws("{}}"));
    assert(parse_throws(R"({"a":1}})"));
    assert(parse_throws(R"({"a":1}x)"));
    assert(parse_throws("{} {}"));
    assert(parse_throws("{}{}"));
    assert(parse_throws("{} []"));

    // === 待处理的用例（当前实现未按 JSON 标准处理，修复后取消注释）===

    // 对象未闭合 / 键值未完成：peek()/consume() 越过末尾，属于 UB
    assert(parse_throws("{"));
    assert(parse_throws("{   "));
    assert(parse_throws(R"({"a")"));
    assert(parse_throws(R"({"a":)"));
    assert(parse_throws(R"({"a":1)"));
    assert(parse_throws(R"({"a":1,)"));
    assert(parse_throws(R"({"a":{"b":1)"));
    assert(parse_throws(R"({"abc:1)"));
    assert(parse_throws(R"({"a":1)")); // ')' 不是数字结束符，数字会吞掉它直到输入末尾
    assert(parse_throws(R"({"a":1) )"));
}
