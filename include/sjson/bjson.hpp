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
    const JsonNode& m_node;
    const Arena& m_arena;
    Retriever(uint32_t node, const Arena& arena)
        : m_node(*(arena.get<JsonNode>(node))), m_arena(arena) {}
    Retriever jump(uint32_t node) const {
        return Retriever(node, m_arena);
    }

    friend class JsonDocument;

public:
    template <typename T>
    bool is() const noexcept;

    bool is_null() const noexcept;

    template <typename T>
    const T& get() const;

    template <typename T>
    T& get();

    template <typename T>
    const T* get_if() const noexcept;

    template <typename T>
    T* get_if() noexcept;

    std::string_view as_string() const;
    int64_t as_integer() const;

    Retriever operator[](size_t) const;
    Retriever operator[](const std::string&) const;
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

    Retriever rtv() const {
        return Retriever(m_root, m_arena);
    }
};

} // namespace bjson

#endif
