#include "sjson/bjson.hpp"
#include "sjson/bjson_inner.hpp"
#include <algorithm>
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

Retriever Retriever::operator[](uint32_t index) const {
    if (m_node.meta.type() == JsonType::Array && index < m_node.container.size) {
        return this->jump(m_node.container.offset + index * sizeof(JsonNode));
    }
    throw runtime_error("it is not array, so index is invalid");
}

Retriever Retriever::operator[](string_view key) const {
    if (m_node.meta.type() == JsonType::Object) {
        const auto* entry_ptr = m_arena.get<ObjectEntry>(m_node.container.offset);
        const auto* it = lower_bound(entry_ptr, entry_ptr + m_node.container.size, key,
                                     [this](const ObjectEntry& entry, string_view key) {
                                         return entry.get_key(m_arena) < key;
                                     });
        if (it == entry_ptr + m_node.container.size || it->get_key(m_arena) != key) {
            throw runtime_error("key is not found");
        }
        return Retriever(it->value, m_arena);
    }
    throw runtime_error("it is not object, so key is invalid");
}

} // namespace bjson
