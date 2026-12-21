#ifndef PARSER_H
#define PARSER_H

#include "scanner.hpp"
#include "sjson/json.hpp"
#include <stdexcept>
#include <string>
#include <string_view>

namespace sjson {

class Parser : public ScannerBase {
public:
    static const unsigned MAX_RECURSION_LEVEL = 1000;

private:
    Json parse_value();
    Json parse_null();
    Json parse_bool();
    Json parse_number();
    Json parse_string();
    Json parse_array();
    Json parse_object();

    int consume_pm_sign(); // plus-minus sign
    void consume_escape_char(std::string& str);
    void consume_utf8_char(std::string& str);

public:
    explicit Parser(std::string_view input) : ScannerBase(input) {}

    Json get() {
        skip_whitespace();
        if (m_pos == m_input.size())
            throw gen_exp(SJsonErrorCode::UnexpectedEnd, "Invalid json, it is empty.");
        auto json = parse_value();
        skip_whitespace();
        if (m_pos != m_input.size())
            throw gen_exp(SJsonErrorCode::UnexpectedToken, "Invalid json, more than one value.");
        return json;
    }
};

} // namespace sjson

namespace bjson {

class StrProxy {
private:
    char* m_data;
    uint32_t m_capacity;
    uint32_t m_index;

public:
    StrProxy(char* data, uint32_t capacity) : m_data(data), m_capacity(capacity), m_index(0) {}
    StrProxy(std::pair<char*, uint32_t> p) : StrProxy(p.first, p.second) {}

    void push_back(char c) {
        if (m_index >= m_capacity) throw std::runtime_error("exceed length");
        m_data[m_index++] = c;
    }

    uint32_t length() {
        return m_index;
    }

    std::string_view sv() {
        return std::string_view(m_data, m_index);
    }
};

class Parser : public ScannerBase {
public:
    static const unsigned MAX_RECURSION_LEVEL = JsonScanner::MAX_RECURSION_LEVEL;

private:
    Arena& m_arena;
    MemoryLayout& m_layout;
    ParseStats& m_stats;

    void construct_value(uint32_t);
    void parse_null(uint32_t);
    void parse_bool(uint32_t);
    void parse_number(uint32_t);
    void parse_string(uint32_t, bool);
    void parse_array(uint32_t);
    void parse_object(uint32_t);

    int consume_pm_sign();
    void consume_escape_char(StrProxy&);
    void consume_utf8_char(StrProxy&);

public:
    explicit Parser(std::string_view input, Arena& arena, MemoryLayout& layout, ParseStats& stats)
        : ScannerBase(input), m_arena(arena), m_layout(layout), m_stats(stats) {}

    void construct() {
        skip_whitespace();
        if (m_pos == m_input.size())
            throw gen_exp(sjson::SJsonErrorCode::UnexpectedEnd, "Invalid json, it is empty.");
        construct_value(m_layout.root);
        skip_whitespace();
        if (m_pos != m_input.size())
            throw gen_exp(sjson::SJsonErrorCode::UnexpectedToken,
                          "Invalid json, more than one value.");
    }
};

} // namespace bjson

#endif
