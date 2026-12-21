// binary json
#ifndef BJSON_H
#define BJSON_H

#include "bjson_iterators.hpp"
#include "configuration.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace bjson {

class ObjectEntry;
class JsonNode;

class Arena {
private:
    std::byte* m_data = nullptr;
    size_t m_size = 0;

public:
    Arena() = default;
    ~Arena();

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    // 让 std::unique_ptr<std::byte[]> 管理内存可以减少手动资源管理
    // 移动构造和移动赋值可以直接 = default
    Arena(Arena&& other) noexcept
        : m_data(std::exchange(other.m_data, nullptr)), m_size(std::exchange(other.m_size, 0)) {}
    Arena& operator=(Arena&& other) noexcept {
        if (this == &other) return *this;
        free(m_data);
        m_data = std::exchange(other.m_data, nullptr);
        m_size = std::exchange(other.m_size, 0);
        return *this;
    }

    bool allocate(size_t size);

    void* data() noexcept;
    const void* data() const noexcept;

    size_t size() const noexcept;

    void* get_ptr(uint32_t) noexcept;
    const void* get_ptr(uint32_t) const noexcept;

    template <typename T>
    T* get(uint32_t offset) noexcept {
        return reinterpret_cast<T*>(m_data + offset);
    }

    template <typename T>
    const T* get(uint32_t offset) const noexcept {
        return reinterpret_cast<T*>(m_data + offset);
    }
};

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

    friend class JsonDocument; // TODO 使用友元函数
    friend class ConstRtvIterator<Retriever>;
    friend class ObjMemberIterator<Retriever>;
    friend void sort_obj_entries(uint32_t, Arena&);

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

    ConstRtvIterator<Retriever> begin() const;
    ConstRtvIterator<Retriever> end() const;

    ObjEntry keys() const;
    ObjMembers<Retriever> members() const;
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
