#include "sjson/json.hpp"


namespace sjson {

class Parser {
private:
    std::string_view input_;
    std::size_t pos_ = 0;

public:
    explicit Parser(std::string_view input);

    Json parse();

private:
    Json parse_value();
    Json parse_null();
    Json parse_bool();
    Json parse_number();
    Json parse_string();
    Json parse_array();
    Json parse_object();

    void skip_whitespace();
    char peek() const;
    char consume();
    bool consume_if(char expected);
};

}
