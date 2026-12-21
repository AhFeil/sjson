#include "sjson/bjson.hpp"
#include "parser.hpp"
#include "scanner.hpp"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <format>
#include <string>
#include <string_view>

using namespace std;

namespace bjson {

class StrProxy {
private:
    char* m_data;
    char* m_spill; // 溢出后迁移到的字符串区缓冲；nullptr 表示不能再迁移
    uint32_t m_capacity;
    uint32_t m_spill_capacity;
    uint32_t m_index;

    void migrate_to_spill() {
        assert(m_spill != nullptr);
        std::memcpy(m_spill, m_data, m_index);
        m_data = m_spill;
        m_capacity = m_spill_capacity;
        m_spill = nullptr; // 只迁移一次
    }

public:
    // 直接写入 arena 字符串区
    StrProxy(char* data, uint32_t capacity)
        : m_data(data), m_spill(nullptr), m_capacity(capacity), m_spill_capacity(0), m_index(0) {}
    StrProxy(std::pair<char*, uint32_t> p) : StrProxy(p.first, p.second) {}
    // 先写内联区，溢出时迁移到字符串区
    StrProxy(char* inline_data, uint32_t inline_capacity, char* spill, uint32_t spill_capacity)
        : m_data(inline_data), m_spill(spill), m_capacity(inline_capacity),
          m_spill_capacity(spill_capacity), m_index(0) {}
    // const 转换，如果使用在使用方添加 const 会怎么样
    StrProxy(std::string_view sv)
        : m_data(const_cast<char*>(sv.data())), m_spill(nullptr), m_capacity(sv.size()),
          m_spill_capacity(0), m_index(sv.size()) {}

    void push_back(char c) {
        if (m_index >= m_capacity) { // PERF 在字符串区，理论上不需要检测
            if (m_spill == nullptr) throw std::runtime_error("exceed length");
            migrate_to_spill();
        }
        m_data[m_index++] = c;
    }

    uint32_t length() {
        return m_index;
    }

    std::string_view sv() const {
        return std::string_view(m_data, m_index);
    }
};

void sort_obj_entries(uint32_t obj_offset, Arena& arena) {
    const auto& obj = *(arena.get<JsonNode>(obj_offset));
    ObjectEntry* ptr = arena.get<ObjectEntry>(obj.container.offset);
    const uint32_t n = obj.container.size;
    auto less = [&arena](const ObjectEntry& a, const ObjectEntry& b) {
        return a.get_key(arena) < b.get_key(arena);
    };
    constexpr uint32_t INSERTION_SORT_THRESHOLD = 16;
    if (n <= INSERTION_SORT_THRESHOLD) {
        // 对象字段较少时，插入排序比 std::sort 的递归开销更小
        for (uint32_t i = 1; i < n; ++i) {
            ObjectEntry cur = ptr[i];
            uint32_t j = i;
            while (j > 0 && less(cur, ptr[j - 1])) {
                ptr[j] = ptr[j - 1];
                --j;
            }
            ptr[j] = cur;
        }
    } else {
        sort(ptr, ptr + n, less);
    }
    // for (const auto& key : Retriever(obj, arena).keys()) {
    //     cout << key << ", ";
    // }
    // cout << endl;
}

// 容器解析过程中的游标；预留区间起点可从容器节点的 container.offset 获得
struct ArenaContainer {
    uint32_t node_offset; // 容器节点自身在 arena 中的偏移
    uint32_t cursor;      // 下一个待写入元素/entry 的偏移
};

struct ArenaPolicy {
    using Value = JsonNode*;
    using Array = ArenaContainer;
    using Object = ArenaContainer;
    using String = StrProxy;

    Arena& m_arena;
    MemoryLayout& m_layout;
    ParseStats& m_stats;
    uint32_t cur_offset;

    explicit ArenaPolicy(Arena& arena, MemoryLayout& layout, ParseStats& stats)
        : m_arena(arena), m_layout(layout), m_stats(stats), cur_offset(layout.root) {}

    Value make_null() {
        return new (m_arena.get_ptr(cur_offset)) JsonNode(JsonType::Null);
    }

    Value make_bool(bool value) {
        return new (m_arena.get_ptr(cur_offset)) JsonNode(value ? JsonType::True : JsonType::False);
    }

    Value make_integer(int64_t value) {
        return new (m_arena.get_ptr(cur_offset)) JsonNode(JsonType::Integer, value);
    }

    Value make_float(double value) {
        return new (m_arena.get_ptr(cur_offset)) JsonNode(JsonType::Float, value);
    }

    // 乐观地直接解码到当前节点的内联字符串区；若溢出则迁移到字符串区
    String make_string(uint8_t inline_limit) {
        auto [spill_data, spill_capacity] = m_layout.str_range(m_arena);
        if (inline_limit > 0) {
            // 内联字符串紧跟在 meta.m_value 之后，最多可写 inline_limit 字节
            char* data = static_cast<char*>(m_arena.get_ptr(cur_offset)) + offsetof(JsonMeta, c);
            return StrProxy(data, inline_limit, spill_data, spill_capacity);
        }
        return StrProxy(spill_data, spill_capacity);
    }

    Value finish_string(String&& value, uint8_t inline_limit) {
        auto strlen = value.length();
        if (inline_limit > 0 && strlen <= inline_limit) {
            // 长度不超过内联上限说明未发生迁移，字节已直接写入节点内部
            auto* node = new (m_arena.get_ptr(cur_offset)) JsonNode(JsonType::Chars);
            node->meta.set_aux(static_cast<uint8_t>(strlen));
            return node;
        }
        // 溢出迁移：数据位于字符串区起始处
        auto str_offset = m_layout.inc_str(strlen);
        m_stats.string_bytes -= strlen;
        return new (m_arena.get_ptr(cur_offset)) JsonNode(JsonType::String, str_offset, strlen);
    }

    String get_string(const Value& value) {
        return value->as_string(m_arena);
    }

    Array make_array() {
        const auto& c = m_stats.get_container_info();
        assert(c.type == JsonType::Array); // 需要注意，如果解析器按键排序，有可能不一样
        uint32_t number = c.element_count;

        // 和字符串一样，一次性全部分配
        auto [start, end] = m_layout.reserve_arr_ele_range(number);
        uint32_t node_offset = cur_offset;
        new (m_arena.get_ptr(node_offset)) JsonNode(JsonType::Array, start, number);
        cur_offset = start;
        return {node_offset, start};
    }

    void array_append(Array& arr, Value&& value) {
        (void)value;
        arr.cursor += sizeof(JsonNode);
        cur_offset = arr.cursor;
        m_stats.array_elements -= 1;
    }

    Value finish_array(Array&& arr) {
        return m_arena.get<JsonNode>(arr.node_offset);
    }

    bool is_empty_array(const Array& arr) const {
        return arr.cursor == m_arena.get<JsonNode>(arr.node_offset)->container.offset;
    }

    Object make_object() {
        const auto& c = m_stats.get_container_info();
        assert(c.type == JsonType::Object);
        uint32_t number = c.element_count;

        auto [start, end] = m_layout.reserve_obj_entry_range(number);
        uint32_t node_offset = cur_offset;
        new (m_arena.get_ptr(node_offset)) JsonNode(JsonType::Object, start, number);
        cur_offset = start;
        return {node_offset, start};
    }

    void object_insert(Object& obj, std::pair<String&&, Value&&> obj_entry) {
        // key 和 value 节点均已写入当前 entry
        (void)obj_entry;
        obj.cursor += sizeof(ObjectEntry);
        cur_offset = obj.cursor;
        m_stats.object_entries -= 1;
    }

    void object_adjust(Object& obj) {
        // 由于 parse_string 会在 entry 起始处构造 node，实际上只需要修改第一个字节
        auto* entry = m_arena.get<ObjectEntry>(cur_offset);
        auto* node = m_arena.get<JsonNode>(cur_offset);
        if (node->meta.type() == JsonType::Chars) {
            // 内联字符位于临时节点的 meta.c，理论上只有 type 不一样
            entry->set_short_length(node->meta.aux());
        } else {
            assert(node->meta.type() == JsonType::String);
            entry->set_long_key(node->container.offset, node->container.size);
        }
        // 让后续 construct_value 把 value 节点写到 entry 的 value 字段
        cur_offset = obj.cursor + offsetof(ObjectEntry, value);
    }

    Value finish_object(Object&& obj) {
        auto* node = m_arena.get<JsonNode>(obj.node_offset);
        if (node->container.size > 1) sort_obj_entries(obj.node_offset, m_arena);
        return node;
    }

    bool is_empty_object(const Object& obj) const {
        return obj.cursor == m_arena.get<JsonNode>(obj.node_offset)->container.offset;
    }

    static constexpr bool CHECK_DUPLICATE_KEY = false; // 已在 JsonScanner 中检测
};

} // namespace bjson

namespace std {

template <>
struct formatter<bjson::StrProxy> : formatter<string_view> {
    auto format(const bjson::StrProxy& str, format_context& ctx) const {
        return formatter<string_view>::format(str.sv(), ctx);
    }
};

} // namespace std

namespace sjson {

template class Parser<bjson::ArenaPolicy>;

}

namespace bjson {

JsonDocument JsonDocument::parse(std::string_view input) {
    JsonDocument jd{};
    JsonScanner scanner(input);
    auto stats = scanner.get();
    auto layout = stats.cal_layout();
    if (!jd.m_arena.allocate(layout.length)) {
        throw std::bad_alloc();
    }
    sjson::Parser<ArenaPolicy> parser(input, jd.m_arena, layout, stats);
    parser.construct();
    assert(stats.check_consumed());
    jd.m_root = layout.root;
    return jd;
}

std::string JsonDocument::dump(const sjson::SerializeOptions& option) const {
    return "";
}

} // namespace bjson
