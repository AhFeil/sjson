#ifndef BJSON_INNER_H
#define BJSON_INNER_H

#include "sjson/bjson.hpp"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string_view>

namespace bjson {

constexpr uint8_t MAX_INLINE_STRING_SIZE = 15;
constexpr uint8_t MAX_INLINE_KEY_SIZE = 7;

enum class JsonType : uint8_t {
    Null,
    True,
    False,
    Integer,
    Float,
    Chars,  // 表示存的是值，而不是索引，高 4 位存长度
    String, // 高 4 位可以存引用计数，暂不实现
    Array,
    Object,

    Max = Object
};

struct JsonMeta {
    uint8_t m_value;
    uint8_t c[7];

    JsonMeta(JsonType t) : m_value(static_cast<uint8_t>(t)) {}

    JsonType type() const {
        return static_cast<JsonType>(m_value & 0x0F);
    }

    void set_type(JsonType v) {
        m_value = (m_value & 0xF0) | (static_cast<uint8_t>(v) & 0x0F);
    }

    uint8_t aux() const {
        return m_value >> 4;
    }

    void set_aux(uint8_t v) {
        m_value = (m_value & 0x0F) | ((v & 0x0F) << 4);
    }
};

struct JsonNode {
    JsonMeta meta;

    union {
        int64_t integer;
        double floating;

        struct {
            uint8_t c[8];
        } chars;

        struct {
            uint32_t offset;
            uint32_t size;
        } container;
    };

    JsonNode() : meta(JsonType::Null) {}
    JsonNode(JsonType t) : meta(t) {} // 仅用于 null, true, false
    JsonNode(JsonType t, int64_t integer) : meta(t), integer(integer) {}
    JsonNode(JsonType t, double floating) : meta(t), floating(floating) {}
    JsonNode(JsonType t, std::string_view str) : meta(t) {
        uint8_t length =
            str.length() > MAX_INLINE_STRING_SIZE ? MAX_INLINE_STRING_SIZE : str.length();
        meta.set_aux(length);
        for (int i = 0; i < length; ++i) {
            meta.c[i] = str[i];
        }
    }
    JsonNode(JsonType t, uint32_t offset, uint32_t size) : meta(t), container(offset, size) {}

    std::string_view as_string(const Arena& arena) const {
        if (meta.type() == JsonType::String) {
            const char* raw = static_cast<const char*>(arena.get_ptr(container.offset));
            std::string_view sv(raw, container.size);
            return sv;
        }
        if (meta.type() == JsonType::Chars) {
            const char* raw = reinterpret_cast<const char*>(meta.c);
            std::string_view sv(raw, meta.aux());
            return sv;
        }
        throw std::runtime_error("type is wrong, not string");
    }
};

static_assert(sizeof(JsonMeta) == 8);
static_assert(sizeof(JsonNode) == 16);
static_assert(alignof(JsonNode) >= alignof(double));
static_assert(static_cast<uint8_t>(JsonType::Max) <= 0x0F);

struct ObjectEntry {
    // 前 8 字节与 JsonMeta 布局一致：字节 0 低 4 位为类型、高 4 位为内联 key 长度；
    // 短 key：字节 1..7 存字符；长 key：字节 1..3 存 size（24 位），字节 4..7 存 offset
    union {
        struct {
            uint8_t meta;
            uint8_t c[7];
        } chars;

        struct {
            uint8_t meta;
            uint8_t size[3];
            uint32_t offset;
        } string;
    };

    JsonNode value;

    bool is_short_key() const {
        return (chars.meta & 0x0F) == static_cast<uint8_t>(JsonType::Chars);
    }

    void set_short_length(uint8_t len) {
        assert(len <= MAX_INLINE_KEY_SIZE);
        chars.meta =
            static_cast<uint8_t>((len & 0x0F) << 4) | static_cast<uint8_t>(JsonType::Chars);
    }

    // 内存不能重叠
    void set_short_key(const char* data, uint8_t len) {
        assert(len <= MAX_INLINE_KEY_SIZE);
        chars.meta =
            static_cast<uint8_t>((len & 0x0F) << 4) | static_cast<uint8_t>(JsonType::Chars);
        std::memcpy(chars.c, data, len);
    }

    void set_long_key(uint32_t offset, uint32_t size) {
        assert(size <= 0xFFFFFFu);
        string.meta = static_cast<uint8_t>(JsonType::String);
        string.offset = offset;
        string.size[0] = static_cast<uint8_t>(size & 0xFF);
        string.size[1] = static_cast<uint8_t>((size >> 8) & 0xFF);
        string.size[2] = static_cast<uint8_t>((size >> 16) & 0xFF);
    }

    std::string_view get_key(const Arena& arena) const {
        if (is_short_key()) {
            uint8_t len = static_cast<uint8_t>(chars.meta >> 4);
            return std::string_view(reinterpret_cast<const char*>(chars.c), len);
        }
        uint32_t offset = string.offset;
        uint32_t size = static_cast<uint32_t>(string.size[0]) |
                        (static_cast<uint32_t>(string.size[1]) << 8) |
                        (static_cast<uint32_t>(string.size[2]) << 16);
        const char* raw = static_cast<const char*>(arena.get_ptr(offset));
        return std::string_view(raw, size);
    }
};

static_assert(sizeof(ObjectEntry) == 24);
static_assert(alignof(ObjectEntry) == 8);

} // namespace bjson

#endif
