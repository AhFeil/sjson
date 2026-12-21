#include "bjson_inner.hpp"
#include "sjson/bjson.hpp"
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
    return m_node.as_string(m_arena);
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

ConstRtvIterator<Retriever> Retriever::begin() const {
    const auto t = m_node.meta.type();
    if (t == JsonType::Array) {
        auto* entry_ptr = m_arena.get<JsonNode>(m_node.container.offset);
        return ConstRtvIterator<Retriever>(entry_ptr, m_arena);
    } else {
        throw runtime_error("not support");
    }
}

ConstRtvIterator<Retriever> Retriever::end() const {
    const auto t = m_node.meta.type();
    if (t == JsonType::Array) {
        auto* node_ptr = m_arena.get<JsonNode>(m_node.container.offset);
        return ConstRtvIterator<Retriever>(node_ptr + m_node.container.size, m_arena);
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

ObjMembers<Retriever> Retriever::members() const {
    const auto t = m_node.meta.type();
    if (t == JsonType::Object) {
        auto* entry_ptr = m_arena.get<ObjectEntry>(m_node.container.offset);
        return ObjMembers<Retriever>(entry_ptr, m_node.container.size, m_arena);
    } else {
        throw runtime_error("not support");
    }
}

} // namespace bjson

namespace bjson {

ConstKeyIterator::value_type ConstKeyIterator::operator*() const {
    return m_ptr->get_key(m_arena);
}

ConstKeyIterator& ConstKeyIterator::operator++() {
    ++m_ptr;
    return *this;
}

ConstKeyIterator ObjEntry::end() const {
    return ConstKeyIterator(m_entry + m_size, m_arena);
}

template <typename T>
ConstRtvIterator<T>::value_type ConstRtvIterator<T>::operator*() const {
    return value_type(*m_ptr, m_arena);
}

template <typename T>
ConstRtvIterator<T>& ConstRtvIterator<T>::operator++() {
    ++m_ptr;
    return *this;
}

template <typename T>
ObjMemberIterator<T>::value_type ObjMemberIterator<T>::operator*() const {
    return {m_ptr->get_key(m_arena), Retriever(m_ptr->value, m_arena)};
}

template <typename T>
ObjMemberIterator<T>& ObjMemberIterator<T>::operator++() {
    ++m_ptr;
    return *this;
}

template <typename T>
ObjMemberIterator<T> ObjMembers<T>::end() const {
    return ObjMemberIterator<T>(m_entry + m_size, m_arena);
}

// 迭代器模板依赖内部类型 JsonNode/ObjectEntry，定义不在公开头文件中，
// 这里为公开的 Retriever 显式实例化，保证链接阶段可见。
template class ConstRtvIterator<Retriever>;
template class ObjMemberIterator<Retriever>;
template class ObjMembers<Retriever>;

} // namespace bjson
