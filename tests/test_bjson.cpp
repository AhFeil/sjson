#include "test_helpers.hpp"

#include "sjson/bjson.hpp"
#include <string_view>

using namespace bjson;
using namespace std::string_view_literals;

int main() {
    // Null
    {
        auto doc = JsonDocument::parse("null");
        auto rtv = doc.rtv();
        assert(rtv.is_null());
        assert(!rtv.is_bool());
        assert(!rtv.is_number());
        assert(!rtv.is_integer());
        assert(!rtv.is_float());
        assert(!rtv.is_string());
        assert(!rtv.is_array());
        assert(!rtv.is_object());
        CHECK_THROWS(rtv.as_bool());
        CHECK_THROWS(rtv.as_integer());
        CHECK_THROWS(rtv.as_float());
        CHECK_THROWS(rtv.as_string());
        CHECK_THROWS(rtv.size());
        CHECK_THROWS(rtv[0]);
        CHECK_THROWS(rtv["key"sv]);
    }

    // Bool
    {
        auto doc = JsonDocument::parse("[true, false]");
        auto arr = doc.rtv();
        assert(arr.is_array());
        assert(arr.size() == 2);
        assert(arr[0].is_bool());
        assert(arr[0].as_bool() == true);
        assert(!arr[0].is_null());
        assert(!arr[0].is_number());
        assert(arr[1].is_bool());
        assert(arr[1].as_bool() == false);
        CHECK_THROWS(arr[0].as_integer());
        CHECK_THROWS(arr[0].as_string());
    }

    // Integer
    {
        auto doc = JsonDocument::parse("42");
        auto rtv = doc.rtv();
        assert(rtv.is_number());
        assert(rtv.is_integer());
        assert(!rtv.is_float());
        assert(!rtv.is_string());
        assert(rtv.as_integer() == 42);
        CHECK_THROWS(rtv.as_float());
        CHECK_THROWS(rtv.as_bool());
        CHECK_THROWS(rtv.as_string());
    }

    // Float
    {
        auto doc = JsonDocument::parse("3.5");
        auto rtv = doc.rtv();
        assert(rtv.is_number());
        assert(rtv.is_float());
        assert(!rtv.is_integer());
        assert(rtv.as_float() == 3.5);
        CHECK_THROWS(rtv.as_integer());
    }

    // 短字符串（内联，JsonType::Chars）
    {
        auto doc = JsonDocument::parse(R"("hello")");
        auto rtv = doc.rtv();
        assert(rtv.is_string());
        assert(!rtv.is_number());
        assert(rtv.as_string() == "hello");
        assert(rtv.size() == 5);
        CHECK_THROWS(rtv.as_integer());
        CHECK_THROWS(rtv.as_bool());
    }

    // 恰好 15 字节的边界字符串（仍然内联）
    {
        auto doc = JsonDocument::parse(R"("123456789012345")");
        auto rtv = doc.rtv();
        assert(rtv.is_string());
        assert(rtv.as_string() == "123456789012345");
        assert(rtv.size() == 15);
    }

    // 长字符串（JsonType::String）
    {
        auto doc = JsonDocument::parse(
            R"("Once you know that you gotta let go and you're going to die.")");
        auto rtv = doc.rtv();
        assert(rtv.is_string());
        assert(rtv.as_string() == "Once you know that you gotta let go and you're going to die.");
        assert(rtv.size() == rtv.as_string().size());
        CHECK_THROWS(rtv.as_integer());
    }

    // 含 Unicode 的字符串
    {
        auto doc = JsonDocument::parse(R"(["你好", "世界和平万岁世界和平万岁"])");
        auto arr = doc.rtv();
        assert(arr.size() == 2);
        assert(arr[0].as_string() == "你好");
        assert(arr[1].as_string() == "世界和平万岁世界和平万岁");
    }

    // 数组
    {
        auto doc = JsonDocument::parse(R"([1, 2.5, "three", true, null, [4], {"a": 5}])");
        auto arr = doc.rtv();
        assert(arr.is_array());
        assert(!arr.is_object());
        assert(arr.size() == 7);
        assert(arr[0].as_integer() == 1);
        assert(arr[1].as_float() == 2.5);
        assert(arr[2].as_string() == "three");
        assert(arr[3].is_bool() && arr[3].as_bool());
        assert(arr[4].is_null());
        assert(arr[5].is_array() && arr[5].size() == 1);
        assert(arr[5][0].as_integer() == 4);
        assert(arr[6].is_object());
        assert(arr[6]["a"].as_integer() == 5);

        // 越界与类型错误
        CHECK_THROWS(arr[7]);
        CHECK_THROWS(arr["a"sv]);
        CHECK_THROWS(arr[0][0]);
    }

    // 空数组与空对象
    {
        auto doc = JsonDocument::parse(R"({"arr": [], "obj": {}})");
        auto root = doc.rtv();
        assert(root.is_object());
        assert(root.size() == 2);
        assert(root["arr"].is_array());
        assert(root["arr"].size() == 0);
        assert(root["obj"].is_object());
        assert(root["obj"].size() == 0);
        CHECK_THROWS(root["arr"][0]);
        CHECK_THROWS(root["obj"]["missing"sv]);
    }

    // 对象
    {
        auto doc = JsonDocument::parse(R"({
            "name": "Alice",
            "age": 25,
            "height": 1.68,
            "active": true,
            "address": {
                "city": "Beijing",
                "zip": "100000"
            },
            "scores": [90, 85, 100]
        })");
        auto root = doc.rtv();
        assert(root.is_object());
        assert(!root.is_array());
        assert(root.size() == 6);

        const auto& name = root["name"];
        assert(name.is_string());
        assert(name.as_string() == "Alice");

        assert(root["age"].is_integer());
        assert(root["age"].as_integer() == 25);

        assert(root["height"].is_float());
        assert(root["height"].as_float() == 1.68);

        assert(root["active"].is_bool());
        assert(root["active"].as_bool() == true);

        auto address = root["address"];
        assert(address.is_object());
        assert(address.size() == 2);
        assert(address["city"].as_string() == "Beijing");
        assert(address["zip"].as_string() == "100000");

        auto scores = root["scores"];
        assert(scores.is_array());
        assert(scores.size() == 3);
        assert(scores[0].as_integer() == 90);
        assert(scores[1].as_integer() == 85);
        assert(scores[2].as_integer() == 100);

        // 不存在的 key 与类型错误
        CHECK_THROWS(root["missing"sv]);
        CHECK_THROWS(root[0]);
        CHECK_THROWS(address["city"]["x"sv]);
    }

    // 嵌套对象中的长字符串 key
    {
        auto doc = JsonDocument::parse(R"({
            "a very long key name": {"another long key name": "another long value value value"}
        })");
        auto root = doc.rtv();
        assert(root.size() == 1);
        assert(root["a very long key name"].is_object());
        assert(root["a very long key name"]["another long key name"].as_string() ==
               "another long value value value");
    }

    // 遍历数组
    {
        auto doc = JsonDocument::parse(R"([1, 2.5, "three", true, null, [4, 5], {"a": 6}])");
        auto arr = doc.rtv();

        std::vector<int64_t> ints;
        int count = 0;
        for (auto ele : arr) {
            ++count;
            if (ele.is_integer()) ints.push_back(ele.as_integer());
        }
        assert(count == 7);
        assert(ints.size() == 1 && ints[0] == 1);

        // 检查每个元素的类型和值，顺序与输入一致
        auto it = arr.begin();
        assert((*it).is_integer() && (*it).as_integer() == 1);
        ++it;
        assert((*it).is_float() && (*it).as_float() == 2.5);
        ++it;
        assert((*it).is_string() && (*it).as_string() == "three");
        ++it;
        assert((*it).is_bool() && (*it).as_bool() == true);
        ++it;
        assert((*it).is_null());
        ++it;
        assert((*it).is_array() && (*it).size() == 2);
        assert((*it)[0].as_integer() == 4 && (*it)[1].as_integer() == 5);
        ++it;
        assert((*it).is_object() && (*it)["a"].as_integer() == 6);
        ++it;
        assert(it == arr.end());

        // 嵌套数组也可以遍历
        auto nested = arr[5];
        int64_t sum = 0;
        for (auto ele : nested) {
            sum += ele.as_integer();
        }
        assert(sum == 9);
    }

    // 遍历空数组与只有一个元素的数组
    {
        auto doc = JsonDocument::parse(R"({"empty": [], "one": ["x"]})");
        auto root = doc.rtv();

        auto empty = root["empty"];
        assert(empty.begin() == empty.end());
        int count = 0;
        for (auto ele : empty) {
            (void)ele;
            ++count;
        }
        assert(count == 0);

        auto one = root["one"];
        assert(one.begin() != one.end());
        auto it = one.begin();
        assert((*it).as_string() == "x");
        ++it;
        assert(it == one.end());
    }

    // 非数组不能遍历
    {
        auto doc = JsonDocument::parse(R"({"a": 1})");
        auto root = doc.rtv();
        CHECK_THROWS(root.begin());
        CHECK_THROWS(root.end());
        auto num = root["a"];
        CHECK_THROWS(num.begin());
        CHECK_THROWS(num.end());
    }

    // 遍历对象 keys（bjson 内部按键排序存储）
    {
        auto doc = JsonDocument::parse(R"({"z": 1, "a": 2, "m": 3, "b": 4})");
        auto root = doc.rtv();

        std::vector<std::string_view> keys;
        for (auto key : root.keys()) {
            keys.push_back(key);
        }
        assert(keys.size() == 4);
        assert(keys[0] == "a");
        assert(keys[1] == "b");
        assert(keys[2] == "m");
        assert(keys[3] == "z");

        // 通过遍历到的 key 可以取到对应值
        for (auto key : root.keys()) {
            auto val = root[key];
            assert(val.is_integer());
            if (key == "a") assert(val.as_integer() == 2);
            if (key == "m") assert(val.as_integer() == 3);
        }
    }

    // 遍历对象 keys：包含长 key、Unicode key 和嵌套对象
    {
        auto doc = JsonDocument::parse(R"({
            "another long key name": 1,
            "a very long key name": 2,
            "short": 3,
            "你好": 4,
            "nested": {"inner": true}
        })");
        auto root = doc.rtv();

        std::vector<std::string_view> keys;
        for (auto key : root.keys()) {
            keys.push_back(key);
        }
        assert(keys.size() == 5);
        // 按键的字典序排列
        for (size_t i = 1; i < keys.size(); ++i) {
            assert(keys[i - 1] < keys[i]);
        }
        auto it = keys.begin();
        assert(*it == "a very long key name");
        ++it;
        assert(*it == "another long key name");
        ++it;
        assert(*it == "nested");
        ++it;
        assert(*it == "short");
        ++it;
        assert(*it == "你好");

        auto nested = root["nested"];
        int nested_count = 0;
        for (auto key : nested.keys()) {
            assert(key == "inner");
            assert(nested[key].as_bool() == true);
            ++nested_count;
        }
        assert(nested_count == 1);
    }

    // 遍历空对象与非对象 keys
    {
        auto doc = JsonDocument::parse(R"({"empty": {}, "not_empty_arr": [1]})");
        auto root = doc.rtv();

        auto empty = root["empty"];
        auto kit = empty.keys().begin();
        assert(kit == empty.keys().end());
        int count = 0;
        for (auto key : empty.keys()) {
            (void)key;
            ++count;
        }
        assert(count == 0);

        CHECK_THROWS(root["arr"].keys());
        CHECK_THROWS(root["empty"]["missing"sv]);
    }

    // 多次从同一文档获取 Retriever，且 Retriever 独立可用
    {
        auto doc = JsonDocument::parse(R"({"a": [1, 2, 3]})");
        auto first = doc.rtv();
        auto second = doc.rtv();
        assert(first["a"].size() == 3);
        assert(second["a"].size() == 3);
        auto elem = first["a"][1];
        assert(elem.is_integer());
        assert(elem.as_integer() == 2);
    }

    return 0;
}
