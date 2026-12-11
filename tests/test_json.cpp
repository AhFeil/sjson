#include "sjson/json.hpp"

#include <cassert>
#include <initializer_list>
#include <string>

using namespace sjson;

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
}
