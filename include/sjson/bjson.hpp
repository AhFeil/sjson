// binary json
#ifndef BJSON_H
#define BJSON_H

#include "bjson_inner.hpp"
#include "json.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace bjson {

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
