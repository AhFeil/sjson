#include "parser.hpp"
#include "sjson/exception.hpp"
#include <cassert>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstring>
#include <format>

constexpr char json_whitespace_chars[4] = {' ', '\t', '\n', '\r'};
constexpr bool is_json_whitespace(char c) noexcept {
    for (char w : json_whitespace_chars) {
        if (c == w) return true;
    }
    return false;
}

using namespace std;

namespace sjson {

Json Parser::parse_value() {
    skip_whitespace();
    Json json;
    switch (peek()) {
    case '{':
        json = parse_object();
        break;
    case '[':
        json = parse_array();
        break;
    case '"':
        json = parse_string();
        break;
    case 't':
    case 'f':
        json = parse_bool();
        break;
    case 'n':
        json = parse_null();
        break;
    default:
        json = parse_number();
    }
    return json;
}

// 这里三种单值（number、bool、null）逻辑都是先找到结尾，然后校验、赋值，最后修改索引
Json Parser::parse_null() {
    auto end_pos = get_number_end();
    if (end_pos - m_pos == 4 && m_input[m_pos] == 'n' && m_input[m_pos + 1] == 'u' &&
        m_input[m_pos + 2] == 'l' && m_input[m_pos + 3] == 'l') {
        m_pos = end_pos;
        return Json(nullptr);
    }
    throw SJsonParseError(format("Unknow flag: {}", m_input.substr(m_pos, end_pos)));
}

Json Parser::parse_bool() {
    auto end_pos = get_number_end();
    if (end_pos - m_pos == 4 && m_input[m_pos] == 't' && m_input[m_pos + 1] == 'r' &&
        m_input[m_pos + 2] == 'u' && m_input[m_pos + 3] == 'e') {
        m_pos = end_pos;
        return Json(true);
    }
    if (end_pos - m_pos == 5 && m_input[m_pos] == 'f' && m_input[m_pos + 1] == 'a' &&
        m_input[m_pos + 2] == 'l' && m_input[m_pos + 3] == 's' && m_input[m_pos + 4] == 'e') {
        m_pos = end_pos;
        return Json(false);
    }
    throw SJsonParseError(format("Unknow flag: {}", m_input.substr(m_pos, end_pos)));
}

Json Parser::parse_number() {
    auto end_pos = 0;
    char c = peek();
    if (std::isdigit(c) || c == '+' || c == '-' || c == '.') {
        end_pos = get_number_end();
    } else {
        throw SJsonParseError(format("Unknow content since: {}", c));
    }

    auto pos = m_pos;
    auto res = parse_int(end_pos);
    if (res.is_null()) {
        m_pos = pos;
        return parse_double(end_pos);
    }
    return res;
}

// 保证当前 m_pos 指向数字第一个字符
Json Parser::parse_int(size_t end_pos) {
    int sign = consume_pm_sign();
    int base = 10;
    if (peek() == '0') {
        switch (peek(1)) {
        case 'x':
        case 'X':
            base = 16;
            consume(2);
            break;
        case 'b':
        case 'B':
            base = 2;
            consume(2);
            break;
        case 'o':
        case 'O':
            base = 8;
            consume(2);
            break;
        }
    }
    int v;
    auto result = std::from_chars(m_input.data() + m_pos, m_input.data() + end_pos, v, base);
    if (result.ec == std::errc{} && result.ptr == m_input.data() + end_pos) {
        m_pos = end_pos;
        return Json(sign * v);
    }
    return Json(nullptr);
}

Json Parser::parse_double(size_t end_pos) {
    int sign = consume_pm_sign();
    double v;
    std::from_chars(m_input.data() + m_pos, m_input.data() + end_pos, v);
    m_pos = end_pos;
    return Json(sign * v);
}

Json Parser::parse_string() {
    assert(peek() == '"');
    consume();
    string str;
    while (true) {
        char c = consume();
        if (c == '\\') {
            c = consume_escape_char();
        } else if (c == '"') {
            break;
        } else if (c >= 0x00 && c <= 0x1F) {
            throw SJsonParseError("Invalid control charactor");
        }
        str.push_back(c);
    }
    return Json(str);
}

Json Parser::parse_array() {
    return Json();
}

Json Parser::parse_object() {
    return Json();
}

void Parser::skip_whitespace() {
    m_pos = get_whitespace_end();
}

// TODO 没有检查长度，下同
void Parser::skip() {
    ++m_pos;
}

char Parser::peek() const {
    return m_input[m_pos];
}

char Parser::peek(std::size_t index) const {
    if (m_pos + index >= m_input.size()) return m_input.back();
    return m_input[m_pos + index];
}

char Parser::consume() {
    return m_input[m_pos++]; // TOOD 如果不接收返回值，是否会优化为 skip
}

void Parser::consume(std::size_t index) {
    if (m_pos + index >= m_input.size()) m_pos = m_input.size();
    m_pos = m_pos + index;
}

bool Parser::consume_if(char expected) {
    if (expected == peek()) {
        ++m_pos;
        return true;
    }
    return false;
}

int Parser::consume_pm_sign() {
    int sign = 1;
    if (peek() == '+') {
        consume();
    } else if (peek() == '-') {
        consume();
        sign = -1;
    }
    return sign;
}

char Parser::consume_escape_char() {
    char c = consume();
    switch (c) {
    case '"':
        return '"';
    case '\\':
        return '\\';
    case '/':
        return '/';
    case 'b':
        return '\b';
    case 'f':
        return '\f';
    case 'n':
        return '\n';
    case 'r':
        return '\r';
    case 't':
        return '\t';
    case 'u':
        return 'u';
    default:
        throw SJsonParseError(format("Invalid escape sequence {}", c));
    }
}

// 获得数字、null、bool 结尾的下一个
std::size_t Parser::get_number_end() const {
    std::size_t pos = m_pos;
    while (pos < m_input.size() && m_input[pos] != ',' && m_input[pos] != '}' &&
           m_input[pos] != ']' && !is_json_whitespace(m_input[pos])) {
        ++pos;
    }
    return pos;
}

// 获得下一个逗号索引或者是 } ] 索引，不可用于字符串
std::size_t Parser::get_next_comma() const {
    std::size_t pos = m_pos;
    while (pos < m_input.size() && m_input[pos] != ',' && m_input[pos] != '}' &&
           m_input[pos] != ']') {
        ++pos;
    }
    return pos;
}

// 获得下一个非空白索引
std::size_t Parser::get_whitespace_end() const {
    std::size_t pos = m_pos;
    while (pos < m_input.size() && is_json_whitespace(m_input[pos])) {
        ++pos;
    }
    return pos;
}

} // namespace sjson
