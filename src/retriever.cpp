#include "sjson/bjson.hpp"
#include "sjson/bjson_inner.hpp"
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string_view>

using namespace std;

namespace bjson {

bool Retriever::is_null() const noexcept {
    return m_node.meta.type() == JsonType::Null;
}

bool Retriever::is_bool() const noexcept {
    const auto type = m_node.meta.type();
    return type == JsonType::True || type == JsonType::False;
}

bool Retriever::is_number() const noexcept {
    const auto type = m_node.meta.type();
    return type == JsonType::Integer || type == JsonType::Float;
}

bool Retriever::is_integer() const noexcept {
    return m_node.meta.type() == JsonType::Integer;
}

bool Retriever::is_float() const noexcept {
    return m_node.meta.type() == JsonType::Float;
}

bool Retriever::is_string() const noexcept {
    const auto type = m_node.meta.type();
    return type == JsonType::Chars || type == JsonType::String;
}

bool Retriever::is_array() const noexcept {
    return m_node.meta.type() == JsonType::Array;
}

bool Retriever::is_object() const noexcept {
    return m_node.meta.type() == JsonType::Object;
}

uint32_t Retriever::size() const {
    const auto type = m_node.meta.type();
    if (type == JsonType::Array || type == JsonType::Object || type == JsonType::String) {
        return m_node.container.size;
    }
    if (type == JsonType::Chars) {
        return m_node.meta.aux();
    }
    throw runtime_error("type is wrong, has no size");
}

bool Retriever::as_bool() const {
    const auto type = m_node.meta.type();
    if (type == JsonType::True) return true;
    if (type == JsonType::False) return false;
    throw runtime_error("type is wrong, not bool");
}

double Retriever::as_float() const {
    if (m_node.meta.type() == JsonType::Float) {
        return m_node.floating;
    }
    throw runtime_error("type is wrong, not float");
}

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
    const auto t = m_node.meta.type();
    if (t == JsonType::Object) {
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

ConstRtvIterator Retriever::begin() const {
    const auto t = m_node.meta.type();
    if (t == JsonType::Array) {
        auto* entry_ptr = m_arena.get<JsonNode>(m_node.container.offset);
        return ConstRtvIterator(entry_ptr, m_arena);
    } else {
        throw runtime_error("not support");
    }
}

ConstRtvIterator Retriever::end() const {
    const auto t = m_node.meta.type();
    if (t == JsonType::Array) {
        auto* node_ptr = m_arena.get<JsonNode>(m_node.container.offset);
        return ConstRtvIterator(node_ptr + m_node.container.size, m_arena);
    } else {
        throw runtime_error("not support");
    }
}

ObjEntry Retriever::keys() const {
    const auto t = m_node.meta.type();
    if (t == JsonType::Object) {
        auto* entry_ptr = m_arena.get<ObjectEntry>(m_node.container.offset);
        return ObjEntry(entry_ptr, m_node.container.size, m_arena);
    } else {
        throw runtime_error("not support");
    }
}

} // namespace bjson
