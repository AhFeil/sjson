#include "sjson/json.hpp"

#include <cassert>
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
}
