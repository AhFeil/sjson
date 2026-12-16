#ifndef PARSER_H
#define PARSER_H

#include "scanner.hpp"
#include "sjson/json.hpp"
#include <optional>
#include <string>

namespace sjson {

class Parser : public ScannerBase {
public:
    static const unsigned MAX_RECURSION_LEVEL = 100;

private:
    Json parse_value();
    Json parse_null();
    Json parse_bool();
    Json parse_number();
    Json parse_string();
    Json parse_array();
    Json parse_object();

    std::optional<int> parse_int(size_t);
    double parse_double(size_t);

    int consume_pm_sign(); // plus-minus sign
    void consume_escape_char(std::string& str);
    void consume_utf8_char(std::string& str);

public:
    explicit Parser(std::string_view input) : ScannerBase(input) {}

    Json get() {
        skip_whitespace();
        if (m_pos == m_input.size()) throw gen_exp("Invalid json, it is empty.");
        auto json = parse_value();
        skip_whitespace();
        if (m_pos != m_input.size()) throw gen_exp("Invalid json, more than one value.");
        return json;
    }
};

} // namespace sjson

#endif
