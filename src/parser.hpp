#ifndef PARSER_H
#define PARSER_H

#include "sjson/exception.hpp"
#include "sjson/json.hpp"
#include <optional>

namespace sjson {

class Parser {
private:
    std::string_view m_input;
    std::size_t m_pos = 0; // 语义是下一个待处理字符

    Json parse_value();
    Json parse_null();
    Json parse_bool();
    Json parse_number();
    Json parse_string();
    Json parse_array();
    Json parse_object();

    std::optional<int> parse_int(size_t);
    double parse_double(size_t);

    void skip_whitespace();
    unsigned char peek() const;
    unsigned char peek(std::size_t) const;
    unsigned char peek_unchecked() const;
    unsigned char consume();
    void consume(std::size_t);
    bool consume_if(unsigned char expected);
    bool consume_if(size_t len, const std::string& str);
    int consume_pm_sign(); // plus-minus sign
    void consume_escape_char(std::string& str);
    void consume_utf8_char(std::string& str);
    std::size_t get_single_end() const;

public:
    explicit Parser(std::string_view input) : m_input(input), m_pos(0) {}

    Json get() {
        skip_whitespace();
        if (m_pos == m_input.size()) throw SJsonParseError("Invalid json, it is empty.");
        auto json = parse_value();
        skip_whitespace();
        if (m_pos != m_input.size()) throw SJsonParseError("Invalid json, more than one value.");
        return json;
    }
};

} // namespace sjson

#endif
