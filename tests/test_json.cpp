#include "test_helpers.hpp"

#include <cassert>
#include <initializer_list>
#include <string>

using namespace sjson;
using namespace sjson_test;

// 使用 assert，记得用 Debug 模式运行测试。
int main() {
    // Null
    {
        Json json;
        assert(json.is_null());
    }

    // Boolean
    {
        Json json(true);
        assert(json.is<bool>());
        assert(json.get<bool>());
    }

    // Number int
    {
        Json json(42);
        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Number double
    {
        Json json(42.0);
        assert(json.is<double>());
        assert(json.get<double>() == 42.0);
    }

    // String
    {
        Json json("hello");
        assert(json.is<std::string>());
        assert(json.get<std::string>() == "hello");
    }

    // Array
    {
        Json::array_t arr;
        arr.emplace_back(1);
        arr.emplace_back(2);

        Json json(std::move(arr));

        assert(json.is<Json::array_t>());
        assert(json.get<Json::array_t>().size() == 2);
    }

    // Object
    {
        Json::object_t obj;
        obj["name"] = "Alice";

        Json json(std::move(obj));

        assert(json.is<Json::object_t>());
        assert(json.get<Json::object_t>().contains("name"));
    }

    // Initializer list: empty list is null
    {
        std::initializer_list<Json> empty;
        Json json(empty);

        assert(json.is_null());
    }

    // Initializer list: single non-pair value is unwrapped
    {
        Json json{42};

        assert(json.is<int>());
        assert(json.get<int>() == 42);
    }

    // Initializer list: plain list becomes an array
    {
        Json json{1, 2, 3};

        assert(json.is<Json::array_t>());
        const auto& arr = json.get<Json::array_t>();
        assert(arr.size() == 3);
        assert(arr.at(0).get<int>() == 1);
        assert(arr.at(1).get<int>() == 2);
        assert(arr.at(2).get<int>() == 3);
    }

    // Initializer list: array with mixed value types (copy-list-initialization)
    {
        Json json = {1, 2.5, true, "hello", nullptr};

        assert(json.is<Json::array_t>());
        const auto& arr = json.get<Json::array_t>();
        assert(arr.size() == 5);
        assert(arr.at(0).get<int>() == 1);
        assert(arr.at(1).get<double>() == 2.5);
        assert(arr.at(2).get<bool>());
        assert(arr.at(3).get<std::string>() == "hello");
        assert(arr.at(4).is_null());
    }

    // Initializer list: [key, value] pairs become an object
    {
        Json json{
            {"name", "Alice"},
            {"age", 30},
            {"active", true},
        };

        assert(json.is<Json::object_t>());
        const auto& obj = json.get<Json::object_t>();
        assert(obj.size() == 3);
        assert(obj.at("name").get<std::string>() == "Alice");
        assert(obj.at("age").get<int>() == 30);
        assert(obj.at("active").get<bool>());
    }

    // Initializer list: a single pair is still an object
    {
        Json json{{"only", 1}};

        assert(json.is<Json::object_t>());
        assert(json.get<Json::object_t>().size() == 1);
        assert(json.get<Json::object_t>().at("only").get<int>() == 1);
    }

    // Initializer list: nested arrays and objects
    {
        Json json{
            {"name", "Alice"},
            {"scores", {90, 85}},
            {"address", {{"city", "Beijing"}, {"zip", 100000}}},
        };

        assert(json.is<Json::object_t>());
        const auto& obj = json.get<Json::object_t>();

        assert(obj.at("scores").is<Json::array_t>());
        assert(obj.at("scores").get<Json::array_t>().size() == 2);
        assert(obj.at("scores").get<Json::array_t>().at(1).get<int>() == 85);

        assert(obj.at("address").is<Json::object_t>());
        assert(obj.at("address").get<Json::object_t>().at("city").get<std::string>() == "Beijing");
    }

    // Initializer list: lists whose elements are not [key, value] pairs stay arrays
    {
        Json json{{1, 2}, {3, 4}};

        assert(json.is<Json::array_t>());
        const auto& arr = json.get<Json::array_t>();
        assert(arr.size() == 2);
        assert(arr.at(0).get<Json::array_t>().at(0).get<int>() == 1);
        assert(arr.at(1).get<Json::array_t>().at(1).get<int>() == 4);
    }

    // Initializer list: a single non-pair array is unwrapped to that array
    {
        Json json{{1, 2}};

        assert(json.is<Json::array_t>());
        assert(json.get<Json::array_t>().size() == 2);
        assert(json.get<Json::array_t>().at(1).get<int>() == 2);
    }

    // Initializer list: serialized output
    {
        Json json{{"a", 1}, {"b", {true, nullptr}}};

        assert(json.dump(SerializeOptions{}) == R"({"a":1,"b":[true,null]})");
    }

    // === 实际使用：构造嵌套对象并读取字段 ===
    {
        Json user = {
            {"id", 1001},
            {"name", "Alice"},
            {"email", "alice@example.com"},
            {"active", true},
            {"balance", 12.5},
            {"tags", {"admin", "beta"}},
            {"address", {{"city", "Beijing"}, {"zip", "100000"}}},
        };

        assert(user.is<Json::object_t>());
        const auto& obj = user.get<Json::object_t>();
        assert(obj.at("id").get<int>() == 1001);
        assert(obj.at("name").get<std::string>() == "Alice");
        assert(obj.at("balance").get<double>() == 12.5);
        assert(obj.at("tags").get<Json::array_t>().at(1).get<std::string>() == "beta");
        assert(obj.at("address").get<Json::object_t>().at("city").get<std::string>() == "Beijing");

        assert(
            dump(user) ==
            R"({"active":true,"address":{"city":"Beijing","zip":"100000"},"balance":12.5,"email":"alice@example.com","id":1001,"name":"Alice","tags":["admin","beta"]})");
    }

    // === 实际使用：先构建 map 再修改（类似读取配置后调整） ===
    {
        Json::object_t config;
        config["host"] = "localhost";
        config["port"] = 8080;
        config["debug"] = false;

        Json json(std::move(config));
        auto& obj = json.get<Json::object_t>();
        obj["port"] = 9090;
        obj.erase("debug");

        assert(json.get<Json::object_t>().at("port").get<int>() == 9090);
        assert(dump(json) == R"({"host":"localhost","port":9090})");
    }

    // === 实际使用：对象数组与遍历 ===
    {
        Json users = make_array({
            make_object({{"name", "Alice"}, {"age", 30}}),
            make_object({{"name", "Bob"}, {"age", 25}}),
        });

        const auto& arr = users.get<Json::array_t>();
        assert(arr.size() == 2);
        assert(arr.front().get<Json::object_t>().at("name").get<std::string>() == "Alice");
        assert(arr.back().get<Json::object_t>().at("age").get<int>() == 25);
    }

    // === 实际使用：按不同选项输出 ===
    {
        Json user = make_object({{"name", "小明"}, {"age", 30}});

        assert(dump(user, ascii_only()) == R"({"age":30,"name":"\u5c0f\u660e"})");
        assert(dump(user, indented(2)) == "{\n  \"age\": 30,\n  \"name\": \"小明\"\n}");
    }

    // === 往返：dump 后再 parse 应还原同样的数据 ===
    {
        Json original = make_object({
            {"id", 7},
            {"name", "Charlie"},
            {"scores", make_array({Json(90), Json(85), Json(77)})},
            {"ratio", 0.75},
            {"active", true},
            {"note", "line1\nline2\t\"quoted\""},
            {"unicode", "你好，世界"},
        });

        const std::string text = dump(original);
        const Json parsed = parse_json(text);

        assert(parsed.is<Json::object_t>());
        assert(parsed == original);
        assert(dump(parsed) == text);
    }

    // === 往返：带缩进的文本解析后再输出，内容保持一致 ===
    {
        const std::string text = R"({
  "name": "Alice",
  "tags": ["a", "b"],
  "count": 2
})";

        const Json parsed = parse_json(text);
        assert(dump(parsed, indented(2)) == "{\n  \"count\": 2,\n  \"name\": \"Alice\",\n  "
                                            "\"tags\": [\n    \"a\",\n    \"b\"\n  ]\n}");
    }

    // === 往返：转义字符与非 ASCII 文本 ===
    {
        const std::string text = R"({"msg":"\u4f60\u597d\n\ud83d\ude00"})";

        const Json parsed = parse_json(text);
        const auto& msg = parsed.get<Json::object_t>().at("msg").get<std::string>();
        assert(msg == "你好\n😀");

        // 默认输出原始 UTF-8；ensure_ascii 再转回 \uXXXX
        assert(dump(parsed) == "{\"msg\":\"你好\\n😀\"}");
        assert(dump(parsed, ascii_only()) == text);
    }

    // === 往返：文本 -> Json -> 文本 保持规范化结果 ===
    {
        const std::string text = R"({"a":[1,{"b":null}],"c":true,"d":1e+20})";
        assert(dump(parse_json(text)) == text);
    }
}
