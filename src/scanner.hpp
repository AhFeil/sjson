#ifndef SCANNER_H
#define SCANNER_H

#include "bjson_inner.hpp"
#include "sjson/exception.hpp"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

constexpr size_t align_up(size_t value, size_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

constexpr char json_whitespace_chars[4] = {' ', '\t', '\n', '\r'};
constexpr bool is_json_whitespace(char c) noexcept {
    for (char w : json_whitespace_chars) {
        if (c == w) return true;
    }
    return false;
}

// 获得数字、null、bool 结尾的下一个或文件结尾
// 确保不超出范围，使用者不可增加其值
constexpr std::size_t get_single_type_end(std::size_t pos, std::string_view input) {
    while (pos < input.size() && input[pos] != ',' && input[pos] != '}' && input[pos] != ']' &&
           !is_json_whitespace(input[pos])) {
        ++pos;
    }
    return pos;
}

class ScannerBase {
protected:
    std::string_view m_input;
    std::size_t m_pos = 0; // 语义是下一个待处理字符
    unsigned m_row;
    unsigned m_column;
    unsigned m_level;

    std::optional<int64_t> parse_int(size_t);
    double parse_double(size_t);

    unsigned char peek() const;
    unsigned char peek(std::size_t) const;
    unsigned char peek_unchecked() const;
    unsigned char consume();
    void consume(std::size_t);
    bool consume_if(unsigned char expected);
    bool consume_if(size_t len, const std::string& str);
    void jump(std::size_t);
    void skip_whitespace();
    std::size_t get_single_end() const;

    sjson::SJsonParseError gen_exp(sjson::SJsonErrorCode code, const std::string& msg) const {
        return sjson::SJsonParseError(code, msg, m_row, m_column); // 需要换层级，更底层的异常
    }

public:
    explicit ScannerBase(std::string_view input)
        : m_input(input), m_pos(0), m_row(1), m_column(1), m_level(0) {}
};

namespace bjson {

// 没必要进行越界检测，因为解析时会校验 stats，只要 stats 符合预期，就不会出错
// 只要 scan 和 parser 逻辑一致，也不会出错
struct MemoryLayout {
    std::uint32_t root;
    std::uint32_t array_start;
    std::uint32_t object_start;
    std::uint32_t string_start;

    std::uint32_t length;

    std::uint32_t inc_arr_ele() {
        auto start = array_start;
        array_start += sizeof(JsonNode);
        return start;
    }

    std::uint32_t inc_obj_key() {
        auto start = object_start;
        object_start += offsetof(ObjectEntry, value);
        return start;
    }

    std::uint32_t inc_obj_val() {
        auto start = object_start;
        object_start += sizeof(JsonNode);
        return start;
    }

    std::uint32_t inc_str(std::uint32_t length) {
        auto start = string_start;
        string_start += length;
        return start;
    }

    std::pair<char*, uint32_t> str_range(Arena& arena) {
        return {static_cast<char*>(arena.get_ptr(string_start)), length - string_start};
    }

    std::pair<std::uint32_t, std::uint32_t> reserve_obj_entry_range(std::uint32_t number) {
        auto start = object_start;
        object_start += sizeof(ObjectEntry) * number;
        return {start, object_start};
    }

    std::pair<std::uint32_t, std::uint32_t> reserve_arr_ele_range(std::uint32_t number) {
        auto start = array_start;
        array_start += sizeof(JsonNode) * number;
        return {start, array_start};
    }

    std::uint32_t get_offset(JsonType t) {
        std::uint32_t offset;
        switch (t) {
        case JsonType::Object:
            offset = inc_obj_val();
            break;
        case JsonType::Array:
            offset = inc_arr_ele();
            break;
        case JsonType::Null:
            offset = 0;
            break;
        default:
            throw std::runtime_error("can not reach here");
        }
        return offset;
    }
};

struct ContainerInfo {
    // size_t input_position;
    unsigned element_count;
    JsonType type;
};

struct ParseStats {
    unsigned array_elements = 0;
    unsigned object_entries = 0;
    unsigned string_bytes = MAX_INLINE_STRING_SIZE; // TODO

    std::vector<ContainerInfo> containers;
    mutable unsigned m_index = 0;

    const ContainerInfo& get_container_info() const {
        assert(m_index < containers.size());
        return containers[m_index++];
    }

    MemoryLayout cal_layout() {
        std::uint32_t root_size = sizeof(JsonNode); // 前 16 字节放 root 节点
        std::uint32_t array_size = sizeof(JsonNode) * array_elements;
        std::uint32_t object_size = sizeof(ObjectEntry) * object_entries;

        std::uint32_t array_start = align_up(root_size, 8);
        std::uint32_t object_start = align_up(array_start + array_size, 8);
        std::uint32_t string_start = align_up(object_start + object_size, 8);
        auto length = align_up(string_start + string_bytes, 8);
        return MemoryLayout(0, array_start, object_start, string_start, length);
    }

    bool check_consumed() {
        return array_elements == 0 && object_entries == 0 &&
               string_bytes == MAX_INLINE_STRING_SIZE && m_index == containers.size();
    }

    friend std::ostream& operator<<(std::ostream& os, const ParseStats& stats) {
        os << "array_elements: " << stats.array_elements << std::endl
           << "object_entries: " << stats.object_entries << std::endl
           << "string_bytes: " << stats.string_bytes << std::endl;
        // for (const auto& c : stats.containers) {
        //     os << static_cast<int>(c.type) << ", ";
        // }
        // os << std::endl;
        return os;
    }
};

// 只检查结构是否合法，具体的值由 parser 校验
class JsonScanner : public ScannerBase {
public:
    static const unsigned MAX_RECURSION_LEVEL = 1000;

private:
    void scan_value(ParseStats&);
    void scan_single_value();
    void scan_string(ParseStats&, bool);
    void scan_array(ParseStats&);
    void scan_object(ParseStats&);

public:
    explicit JsonScanner(std::string_view input) : ScannerBase(input) {}

    ParseStats get() {
        ParseStats stats{};
        skip_whitespace();
        if (m_pos == m_input.size())
            throw gen_exp(sjson::SJsonErrorCode::UnexpectedEnd, "Invalid json, it is empty.");
        scan_value(stats);
        skip_whitespace();
        if (m_pos != m_input.size())
            throw gen_exp(sjson::SJsonErrorCode::UnexpectedToken,
                          "Invalid json, more than one value.");
        return stats;
    }
};

} // namespace bjson

#endif
