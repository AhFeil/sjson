#include "sjson/bjson.hpp"
#include "sjson/bjson_inner.hpp"
#include "sjson/json.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

constexpr size_t align_up(size_t value, size_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

namespace bjson {

struct MemoryLayout {
    uint32_t root;
    uint32_t array_start;
    uint32_t object_start;
    uint32_t string_start;

    uint32_t inc_arr_ele() {
        auto start = array_start;
        array_start += sizeof(JsonNode);
        return start;
    }

    uint32_t inc_obj_val() {
        auto start = object_start;
        object_start += sizeof(JsonNode);
        return start;
    }

    uint32_t inc_obj_key() {
        auto start = object_start;
        object_start += offsetof(ObjectEntry, value);
        return start;
    }

    uint32_t inc_str(uint32_t length) {
        auto start = object_start;
        object_start += length;
        return start;
    }

    std::pair<uint32_t, uint32_t> reserve_obj_entry_range(uint32_t number) {
        auto start = object_start;
        object_start += sizeof(ObjectEntry) * number;
        return {start, object_start};
    }

    std::pair<uint32_t, uint32_t> reserve_arr_ele_range(uint32_t number) {
        auto start = array_start;
        array_start += sizeof(JsonNode) * number;
        return {start, array_start};
    }

    uint32_t get_offset(JsonType t) {
        uint32_t offset;
        switch (t) {
        case JsonType::Object:
            offset = inc_obj_val();
            break;
        case JsonType::Array:
            offset = inc_arr_ele();
            break;
        case JsonType::Null:
            offset = 0;
            break;
        default:
            throw runtime_error("can not reach here");
        }
        return offset;
    }
};

struct ContainerInfo {
    // size_t input_position;
    unsigned element_count;
    JsonType type;
};

struct ParseStats {
    unsigned array_elements = 0;
    unsigned object_entries = 0;
    unsigned string_bytes = 0;

    std::vector<ContainerInfo> containers;

    uint32_t length;
    MemoryLayout layout;

    void cal_layout() {
        uint32_t root_size = sizeof(JsonNode); // 前 16 字节放 root 节点
        uint32_t array_size = sizeof(JsonNode) * array_elements;
        uint32_t object_size = sizeof(ObjectEntry) * object_entries;

        uint32_t array_start = align_up(root_size, 8);
        uint32_t object_start = align_up(array_start + array_size, 8);
        uint32_t string_start = align_up(object_start + object_size, 8);
        length = align_up(string_start + string_bytes, 8);
        layout = MemoryLayout(0, array_start, object_start, string_start);
    }

    friend ostream& operator<<(ostream& os, const ParseStats& stats) {
        os << "array_elements: " << stats.array_elements << endl
           << "object_entries: " << stats.object_entries << endl
           << "string_bytes: " << stats.string_bytes << endl
           << "length: " << stats.length << endl;
        return os;
    }
};

void collect(ParseStats& stats, const sjson::Json& json) {
    if (json.is<string>()) {
        auto s = json.get<string>().size();
        if (s > MAX_INLINE_STRING_SIZE) stats.string_bytes += s;
    } else if (json.is<sjson::Json::object_t>()) {
        auto obj = json.get<sjson::Json::object_t>();
        if (obj.size() > 0) {
            stats.object_entries += obj.size();
            stats.containers.emplace_back(obj.size(), JsonType::Object);
            for (const auto& [key, val] : obj) {
                // if (key.size() > MAX_INLINE_STRING_SIZE) stats.string_bytes += key.size(); TODO
                stats.string_bytes += key.size();
                collect(stats, val);
            }
        }
    } else if (json.is<sjson::Json::array_t>()) {
        auto arr = json.get<sjson::Json::array_t>();
        if (arr.size() > 0) {
            stats.array_elements += arr.size();
            stats.containers.emplace_back(arr.size(), JsonType::Array);
            for (const auto& ele : arr) {
                collect(stats, ele);
            }
        }
    }
}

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

uint32_t construct(const sjson::Json& json, Arena& arena) {
    ParseStats stats{};
    collect(stats, json);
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
    jd.m_root = construct(json, jd.m_arena);
    return jd;
}

std::string JsonDocument::dump(const sjson::SerializeOptions& option) const {
    return "";
}

} // namespace bjson
