#include "sjson/bjson.hpp"
#include "scanner.hpp"
#include "sjson/bjson_inner.hpp"
#include "sjson/json.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace bjson {

void sort_obj_entries(uint32_t obj_offset, Arena& arena) {
    const auto& obj = *(arena.get<JsonNode>(obj_offset));
    ObjectEntry* ptr = arena.get<ObjectEntry>(obj.container.offset);
    sort(ptr, ptr + obj.container.size, [&arena](const ObjectEntry& a, const ObjectEntry& b) {
        return a.get_key(arena) < b.get_key(arena);
    });
    // for (int i = 0; i < obj.container.size; ++i) {
    //     const auto& entry = ptr[i];
    //     cout << entry.get_key(arena) << ", ";
    // }
    // cout << endl;
}

// cur_node_offset 表示这次构建的节点的在 arena 的索引
void _construct(const ParseStats& stats, MemoryLayout& layout, uint32_t cur_node_offset,
                const sjson::Json& json, Arena& arena) {
    if (json.is<std::nullptr_t>()) {
        new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Null);
    } else if (json.is<bool>()) {
        auto v = json.get<bool>();
        new (arena.get_ptr(cur_node_offset)) JsonNode(v ? JsonType::True : JsonType::False);
    } else if (json.is<int>()) {
        auto v = json.get<int>();
        new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Integer, static_cast<int64_t>(v));
    } else if (json.is<double>()) {
        auto v = json.get<double>();
        new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Float, v);
    } else if (json.is<string>()) {
        auto str = json.get<string>();
        uint32_t strlen = str.size();
        if (strlen <= MAX_INLINE_STRING_SIZE) {
            new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Chars, str);
        } else {
            uint32_t str_offset = layout.inc_str(strlen);
            const void* src_ptr = str.c_str();
            memcpy(arena.get_ptr(str_offset), src_ptr, strlen);
            new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::String, str_offset, strlen);
        }
    } else if (json.is<sjson::Json::object_t>()) {
        auto obj = json.get<sjson::Json::object_t>();
        uint32_t number = obj.size(); // TODO 应该通过 stats 获得
        // 和字符串一样，一次性全部分配
        auto [start, end] = layout.reserve_obj_entry_range(number);
        new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Object, start, number);

        if (number > 0) {
            for (const auto& [key, val] : obj) {
                // 复制 key 到字符串区，并给 entry 的 key 部分赋值
                uint32_t strlen = key.size();
                uint32_t str_offset = layout.inc_str(strlen);
                const void* src_ptr = key.c_str();
                memcpy(arena.get_ptr(str_offset), src_ptr, strlen);

                new (arena.get_ptr(start)) uint32_t(str_offset);
                new (arena.get_ptr(start + sizeof(uint32_t))) uint32_t(strlen);
                _construct(stats, layout, start + offsetof(ObjectEntry, value), val, arena);
                start += sizeof(ObjectEntry);
            }
            sort_obj_entries(cur_node_offset, arena);
        }
    } else if (json.is<sjson::Json::array_t>()) {
        auto arr = json.get<sjson::Json::array_t>();
        uint32_t number = arr.size(); // TODO 应该通过 stats 获得
        auto [start, end] = layout.reserve_arr_ele_range(number);
        new (arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Array, start, number);

        if (number > 0) {
            for (const auto& ele : arr) {
                _construct(stats, layout, start, ele, arena);
                start += sizeof(JsonNode);
            }
        }
    }
}

uint32_t construct(std::string_view input, const sjson::Json& json, Arena& arena) {
    JsonScanner scanner(input);
    auto stats = scanner.get();
    stats.cal_layout();
    auto layout = stats.layout;
    if (!arena.allocate(stats.length)) {
        throw std::bad_alloc();
    }
    vector<uint32_t> obj_start{};
    _construct(stats, layout, layout.root, json, arena);
    return layout.root;
}

JsonDocument JsonDocument::parse(std::string_view input) {
    auto json = sjson::Json::parse(input);
    JsonDocument jd{};
    jd.m_root = construct(input, json, jd.m_arena);
    return jd;
}

std::string JsonDocument::dump(const sjson::SerializeOptions& option) const {
    return "";
}

} // namespace bjson
