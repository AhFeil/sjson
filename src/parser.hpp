#include "sjson/json.hpp"

namespace sjson {

class Parser {
private:
    std::string_view m_input;
    std::size_t m_pos = 0; // 语义是下一个待处理字符

    Json parse_value();
    Json parse_null();
    Json parse_bool();
    Json parse_number();
    Json parse_int(size_t);
    Json parse_double(size_t);
    Json parse_string();
    Json parse_array();
    Json parse_object();

    void skip();
    void skip_whitespace();
    char peek() const;
    char peek(std::size_t) const;
    char consume();
    void consume(std::size_t);
    bool consume_if(char expected);
    int consume_pm_sign(); // plus-minus sign
    char consume_escape_char();
    std::size_t get_number_end() const;
    std::size_t get_next_comma() const;
    std::size_t get_whitespace_end() const;

public:
    explicit Parser(std::string_view input) : m_input(input), m_pos(0) {}

    Json get() {
        return parse_value();
    }
};

} // namespace sjson
