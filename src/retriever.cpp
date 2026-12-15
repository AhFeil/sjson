#include "sjson/bjson.hpp"
#include "sjson/bjson_inner.hpp"
#include <cstdint>
#include <stdexcept>
#include <string_view>

using namespace std;

namespace bjson {

string_view Retriever::as_string() const {
    if (m_node.meta.type() == JsonType::String) {
        const char* raw = static_cast<const char*>(m_arena.get_ptr(m_node.container.offset));
        string_view sv(raw, m_node.container.size);
        return sv;
    }
    if (m_node.meta.type() == JsonType::Chars) {
        const char* raw = reinterpret_cast<const char*>(m_node.meta.c);
        string_view sv(raw, m_node.meta.aux());
        return sv;
    }
    throw runtime_error("type is wrong, not string");
}

int64_t Retriever::as_integer() const {
    if (m_node.meta.type() == JsonType::Integer) {
        return m_node.integer;
    }
    throw runtime_error("type is wrong, not integer");
}

Retriever Retriever::operator[](size_t index) const {
    if (m_node.meta.type() == JsonType::Array && index < m_node.container.size) {
        return this->jump(m_node.container.offset + index * sizeof(JsonNode));
    }
    throw runtime_error("it is not array, so index is invalid");
}

Retriever Retriever::operator[](const string& key) const {
    if (m_node.meta.type() == JsonType::Object) {
        // 将来改成二分查找
        for (int i = 0; i < m_node.container.size; ++i) {
            auto entry_offset = m_node.container.offset + i * sizeof(ObjectEntry);
            const auto& entry = *m_arena.get<ObjectEntry>(entry_offset);
            const char* raw = static_cast<const char*>(m_arena.get_ptr(entry.key_offset));
            string_view sv(raw, entry.key_size);
            if (sv == key) {
                // TODO 需要一种更好的方式获取，否则每处都要区分两种
                const auto t = entry.value.meta.type();
                if (t == JsonType::String || t == JsonType::Object || t == JsonType::Array) {
                    return this->jump(entry.value.container.offset);
                } else {
                    return this->jump(entry_offset + offsetof(ObjectEntry, value));
                }
            }
        }
        throw runtime_error("key is not found");
    }
    throw runtime_error("it is not object, so key is invalid");
}

} // namespace bjson
