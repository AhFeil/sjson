// binary json
#ifndef BJSON_H
#define BJSON_H

#include "bjson_inner.hpp"
#include "json.hpp"
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

namespace bjson {

class ConstKeyIterator {
public:
    using iterator_category = std::forward_iterator_tag;
    using pointer = const ObjectEntry*;
    using value_type = std::string_view;

private:
    pointer m_ptr;
    const Arena& m_arena;

public:
    explicit ConstKeyIterator(pointer ptr, const Arena& arena) : m_ptr(ptr), m_arena(arena) {}

    value_type operator*() const {
        return m_ptr->get_key(m_arena);
    }

    ConstKeyIterator& operator++() {
        ++m_ptr;
        return *this;
    }

    bool operator==(const ConstKeyIterator& other) const {
        return m_ptr == other.m_ptr;
    }

    bool operator!=(const ConstKeyIterator& other) const {
        return m_ptr != other.m_ptr;
    }
};

class ObjEntry {
private:
    const ObjectEntry* m_entry;
    uint32_t m_size;
    const Arena& m_arena;

public:
    ObjEntry(const ObjectEntry* entry, uint32_t size, const Arena& arena)
        : m_entry(entry), m_size(size), m_arena(arena) {}

    ConstKeyIterator begin() const {
        return ConstKeyIterator(m_entry, m_arena);
    }

    ConstKeyIterator end() const {
        return ConstKeyIterator(m_entry + m_size, m_arena);
    }
};

class ConstRtvIterator;
class ObjMembers;

class Retriever {
private:
    // TODO 可以加个 shared ptr ，指示当前节点是否依然有效
    const JsonNode& m_node;
    const Arena& m_arena;
    Retriever(const JsonNode& node, const Arena& arena) : m_node(node), m_arena(arena) {}
    Retriever(uint32_t node, const Arena& arena)
        : m_node(*(arena.get<JsonNode>(node))), m_arena(arena) {}
    Retriever jump(uint32_t node) const {
        return Retriever(node, m_arena);
    }

    friend class JsonDocument;
    friend class ConstRtvIterator;
    friend class ObjMemberIterator;

public:
    bool is_null() const noexcept;
    bool is_bool() const noexcept;
    bool is_number() const noexcept;
    bool is_integer() const noexcept;
    bool is_float() const noexcept;
    bool is_string() const noexcept;
    bool is_array() const noexcept;
    bool is_object() const noexcept;
    uint32_t size() const;

    bool as_bool() const;
    int64_t as_integer() const;
    double as_float() const;
    std::string_view as_string() const;

    Retriever operator[](uint32_t) const;
    Retriever operator[](std::string_view) const;

    ConstRtvIterator begin() const;
    ConstRtvIterator end() const;

    ObjEntry keys() const;
    ObjMembers members() const;
};

class ConstRtvIterator {
public:
    using iterator_category = std::forward_iterator_tag;
    using pointer = const JsonNode*;
    using value_type = Retriever;

private:
    pointer m_ptr;
    const Arena& m_arena;

public:
    explicit ConstRtvIterator(pointer ptr, const Arena& arena) : m_ptr(ptr), m_arena(arena) {}

    value_type operator*() const {
        return value_type(*m_ptr, m_arena);
    }

    ConstRtvIterator& operator++() {
        ++m_ptr;
        return *this;
    }

    bool operator==(const ConstRtvIterator& other) const {
        return m_ptr == other.m_ptr;
    }

    bool operator!=(const ConstRtvIterator& other) const {
        return m_ptr != other.m_ptr;
    }
};

class ObjMemberIterator {
public:
    using iterator_category = std::forward_iterator_tag;
    using pointer = const ObjectEntry*;
    using value_type = std::pair<std::string_view, Retriever>;

private:
    pointer m_ptr;
    const Arena& m_arena;

public:
    explicit ObjMemberIterator(pointer ptr, const Arena& arena) : m_ptr(ptr), m_arena(arena) {}

    value_type operator*() const {
        return {m_ptr->get_key(m_arena), Retriever(m_ptr->value, m_arena)};
    }

    ObjMemberIterator& operator++() {
        ++m_ptr;
        return *this;
    }

    bool operator==(const ObjMemberIterator& other) const {
        return m_ptr == other.m_ptr;
    }

    bool operator!=(const ObjMemberIterator& other) const {
        return m_ptr != other.m_ptr;
    }
};

class ObjMembers {
private:
    const ObjectEntry* m_entry;
    uint32_t m_size;
    const Arena& m_arena;

public:
    ObjMembers(const ObjectEntry* entry, uint32_t size, const Arena& arena)
        : m_entry(entry), m_size(size), m_arena(arena) {}

    ObjMemberIterator begin() const {
        return ObjMemberIterator(m_entry, m_arena);
    }

    ObjMemberIterator end() const {
        return ObjMemberIterator(m_entry + m_size, m_arena);
    }
};

class JsonDocument {
private:
    Arena m_arena;
    uint32_t m_root;

    JsonDocument() : m_root(0) {}
    void build(std::string_view) noexcept;

public:
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;

    JsonDocument(JsonDocument&&) noexcept = default;
    JsonDocument& operator=(JsonDocument&&) noexcept = default;

    static JsonDocument parse(std::string_view);
    std::string dump(const sjson::SerializeOptions&) const;

    Retriever rtv() const noexcept {
        return Retriever(m_root, m_arena);
    }
};

} // namespace bjson

#endif
