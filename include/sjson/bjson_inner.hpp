#ifndef BJSON_INNER_H
#define BJSON_INNER_H

#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace bjson {

constexpr uint8_t MAX_INLINE_STRING_SIZE = 15;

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

class Arena {
private:
    std::byte* m_data = nullptr;
    size_t m_size = 0;

public:
    Arena() = default;
    ~Arena();

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    // 如果希望减少手动资源管理，可以考虑让 std::unique_ptr<std::byte[]> 管理内存
    // 这样移动构造和移动赋值就可以直接 = default，不需要自己实现资源转移。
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
    uint32_t key_offset;
    uint32_t key_size;

    JsonNode value;

    std::string_view get_key(const Arena& arena) const {
        const char* raw = static_cast<const char*>(arena.get_ptr(key_offset));
        return std::string_view(raw, key_size);
    }
};

static_assert(sizeof(ObjectEntry) == 24);
static_assert(alignof(ObjectEntry) == 8);

} // namespace bjson

#endif
