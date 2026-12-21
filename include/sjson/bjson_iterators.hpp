#ifndef BJSON_ITERATORS_H
#define BJSON_ITERATORS_H

#include <cstdint>
#include <iterator>
#include <string_view>

namespace bjson {

class Arena;
class ObjectEntry;
class JsonNode;

// TODO 其实可以定义一个基类模板，再分别定义各种

template <typename T>
class ConstRtvIterator {
public:
    using iterator_category = std::forward_iterator_tag;
    using pointer = const JsonNode*;
    using value_type = T;

private:
    pointer m_ptr;
    const Arena& m_arena;

public:
    explicit ConstRtvIterator(pointer ptr, const Arena& arena) : m_ptr(ptr), m_arena(arena) {}

    value_type operator*() const;
    ConstRtvIterator& operator++();

    bool operator==(const ConstRtvIterator& other) const {
        return m_ptr == other.m_ptr;
    }

    bool operator!=(const ConstRtvIterator& other) const {
        return m_ptr != other.m_ptr;
    }
};

template <typename T>
class ObjMemberIterator {
public:
    using iterator_category = std::forward_iterator_tag;
    using pointer = const ObjectEntry*;
    using value_type = std::pair<std::string_view, T>;

private:
    pointer m_ptr;
    const Arena& m_arena;

public:
    explicit ObjMemberIterator(pointer ptr, const Arena& arena) : m_ptr(ptr), m_arena(arena) {}

    value_type operator*() const;
    ObjMemberIterator& operator++();

    bool operator==(const ObjMemberIterator& other) const {
        return m_ptr == other.m_ptr;
    }

    bool operator!=(const ObjMemberIterator& other) const {
        return m_ptr != other.m_ptr;
    }
};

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

    value_type operator*() const;
    ConstKeyIterator& operator++();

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

    ConstKeyIterator end() const;
};

template <typename T>
class ObjMembers {
private:
    const ObjectEntry* m_entry;
    uint32_t m_size;
    const Arena& m_arena;

public:
    ObjMembers(const ObjectEntry* entry, uint32_t size, const Arena& arena)
        : m_entry(entry), m_size(size), m_arena(arena) {}

    ObjMemberIterator<T> begin() const {
        return ObjMemberIterator<T>(m_entry, m_arena);
    }

    ObjMemberIterator<T> end() const;
};

} // namespace bjson

#endif
