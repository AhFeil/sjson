#include "parser.hpp"
#include "helper.hpp"
#include "unicode.hpp"
#include <cassert>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstring>
#include <format>
#include <optional>

constexpr char json_whitespace_chars[4] = {' ', '\t', '\n', '\r'};
constexpr bool is_json_whitespace(char c) noexcept {
    for (char w : json_whitespace_chars) {
        if (c == w) return true;
    }
    return false;
}

using namespace std;
using namespace unicode;

/*
    1. 需要确保 m_pos
   始终是合法的，除了一种情况，就是指向最后一个元素的下一个位置。这样在访问时就不必检查。
    2. 不可对返回的 end_pos 修改，保证其始终合法（依然是可以为最后一个元素的下一个位置）。

    以对象为最小粒度解析。解析每种对象的，需要调用方保证前面的所有空白字符都消费过了。
    合法的 json
   只有一个对象（里面可以嵌套更多对象），因此需要一个函数只负责解析一个对象，然后根据特征字符选择更具体的解析函数
    对于单值对象，由于没有分隔符，所以解析前先找到结尾索引，然后再解析。
    对于 number，先尝试按照整数解析，如果失败，再尝试浮点数。
    对于多值，需要调用方保证索引停在首分隔符，每种解析函数负责消费首分隔符和尾分隔符
    对于 array 和 object，利用递归实现解析。
 */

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
    auto end_pos = get_single_end();
    if (end_pos - m_pos == 4 && consume_if(4, "null")) return Json(nullptr);
    throw gen_exp(format("Unknow flag: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

Json Parser::parse_bool() {
    auto end_pos = get_single_end();
    if (end_pos - m_pos == 4 && consume_if(4, "true")) return Json(true);
    if (end_pos - m_pos == 5 && consume_if(5, "false")) return Json(false);
    throw gen_exp(format("Unknow flag: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

Json Parser::parse_number() {
    auto end_pos = 0;
    char c = peek_unchecked();
    if (std::isdigit(c) || c == '+' || c == '-' || c == '.') {
        end_pos = get_single_end();
    } else {
        throw gen_exp(format("Unknow content since: {}", c));
    }

    int sign = consume_pm_sign();
    auto pos = m_pos;
    auto res = parse_int(end_pos);
    if (res.has_value()) {
        return Json(sign * res.value());
    }
    jump(pos);
    return Json(sign * parse_double(end_pos));
}

// 保证当前 m_pos 指向数字第一个字符，不含正负号
optional<int> Parser::parse_int(size_t end_pos) {
    int base = 10;
    if (end_pos - m_pos > 1 && peek_unchecked() == '0') {
        char c = peek(1);
        switch (c) {
        case 'x':
        case 'X':
            base = 16;
            break;
        case 'b':
        case 'B':
            base = 2;
            break;
        case 'o':
        case 'O':
            base = 8;
            break;
        default:
            if (isdigit(c))
                throw gen_exp(format("Leading zero is illegal: {}", m_input.substr(m_pos, 2)));
            return optional<int>(); // 交给 double 尝试解析
        }
        consume(2);
        if (m_pos == end_pos)
            throw gen_exp(format("Illegal number: {}", m_input.substr(m_pos - 2, 2)));
    }
    int v;
    auto result = std::from_chars(m_input.data() + m_pos, m_input.data() + end_pos, v, base);
    if (result.ec == std::errc{} && result.ptr == m_input.data() + end_pos) {
        jump(end_pos);
        return optional<int>(v);
    }
    return optional<int>(); // 交给 double 尝试解析
}

double Parser::parse_double(size_t end_pos) {
    double v;
    auto result = std::from_chars(m_input.data() + m_pos, m_input.data() + end_pos, v);
    if (result.ec == std::errc{} && result.ptr == m_input.data() + end_pos) {
        jump(end_pos);
        return v;
    }
    throw gen_exp(format("Failed to parse number: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

Json Parser::parse_string() {
    assert(peek_unchecked() == '"');
    consume();
    string str;
    while (true) {
        const unsigned char c = consume();
        if (c == '\\') {
            consume_escape_char(str);
            continue;
        } else if (c == '"') {
            break;
        } else if (c >= 0x80) {
            consume_utf8_char(str);
            continue;
        } else if (c >= 0x00 && c <= 0x1F) {
            // -1 是因为上方先消费，位置偏右
            throw SJsonParseError("Invalid control charactor", m_row, m_column - 1);
        }
        str.push_back(c);
    }
    return Json(str);
}

Json Parser::parse_array() {
    assert(peek_unchecked() == '[');
    consume();
    CounterGuard cg{m_level};
    if (m_level > Parser::MAX_RECURSION_LEVEL) throw gen_exp("exceed max recursion");
    Json::array_t arr;
    while (true) {
        skip_whitespace();
        if (consume_if(']')) {
            if (arr.size() > 0) throw gen_exp("Trailing comma");
            break;
        }
        arr.push_back(parse_value());
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if(']')) {
                break;
            } else {
                throw gen_exp("Unclosed array");
            }
        }
    }
    return arr;
}

Json Parser::parse_object() {
    assert(peek_unchecked() == '{');
    consume();
    CounterGuard cg{m_level};
    if (m_level > Parser::MAX_RECURSION_LEVEL) throw gen_exp("exceed max recursion");
    Json::object_t obj;
    while (true) {
        skip_whitespace();
        if (consume_if('}')) {
            if (obj.size() > 0) throw gen_exp("Trailing comma");
            break;
        }
        if (peek() != '"') throw gen_exp("object key must be string");
        string key = parse_string().get<string>();
        if (obj.contains(key)) throw gen_exp(format("duplicate object key {}", key));
        skip_whitespace();
        if (!consume_if(':')) throw gen_exp("object key must followed by a colon");
        skip_whitespace();
        obj.insert({key, parse_value()});
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if('}')) {
                break;
            } else {
                throw gen_exp("Unclosed object");
            }
        }
    }
    return obj;
}

void Parser::skip_whitespace() {
    while (m_pos < m_input.size() && is_json_whitespace(m_input[m_pos])) {
        if (m_input[m_pos] == '\n') {
            ++m_row;
            m_column = 1;
        } else {
            ++m_column;
        }
        ++m_pos;
    }
}

unsigned char Parser::peek() const {
    if (m_pos >= m_input.size()) throw gen_exp("Invalid json format");
    return m_input[m_pos];
}

// 需调用方保证不会越界
unsigned char Parser::peek(std::size_t offset) const {
    assert(m_pos + offset < m_input.size());
    return m_input[m_pos + offset];
}

// 需调用方保证不会越界
unsigned char Parser::peek_unchecked() const {
    assert(m_pos < m_input.size());
    return m_input[m_pos];
}

unsigned char Parser::consume() {
    if (m_pos >= m_input.size()) throw gen_exp("Go to end.");
    ++m_column;
    return m_input[m_pos++];
}

// 需调用方保证不会越界
void Parser::consume(std::size_t offset) {
    assert(m_pos + offset <= m_input.size());
    m_column += offset;
    m_pos += offset;
}

bool Parser::consume_if(unsigned char expected) {
    if (expected == consume()) return true;
    --m_column;
    --m_pos;
    return false;
}

// 需调用方保证不会越界
bool Parser::consume_if(size_t len, const string& str) {
    assert(m_pos + len <= m_input.size());
    if (m_input.compare(m_pos, len, str) == 0) {
        m_column += len;
        m_pos += len;
        return true;
    }
    return false;
}

// 需调用方保证不会越界
void Parser::jump(std::size_t t_pos) {
    assert(t_pos >= 0 && t_pos <= m_input.size());
    int offset = t_pos - m_pos;
    m_column += offset;
    m_pos = t_pos;
}

int Parser::consume_pm_sign() {
    int sign = 1;
    char c = peek_unchecked();
    if (c == '+') {
        consume();
    } else if (c == '-') {
        consume();
        sign = -1;
    }
    c = peek();
    if (c == '+' || c == '-') throw gen_exp("plus-minus sign is more than one");
    return sign;
}

void Parser::consume_escape_char(string& str) {
    const auto c = consume();
    switch (c) {
    case '"':
        str.push_back('"');
        break;
    case '\\':
        str.push_back('\\');
        break;
    case '/':
        str.push_back('/');
        break;
    case 'b':
        str.push_back('\b');
        break;
    case 'f':
        str.push_back('\f');
        break;
    case 'n':
        str.push_back('\n');
        break;
    case 'r':
        str.push_back('\r');
        break;
    case 't':
        str.push_back('\t');
        break;
    case 'u': {
        auto [codepoint, offset] = parse_unicode_escape(m_input, m_pos - 2);
        consume(offset - 2);
        encode_utf8(codepoint, str);
        break;
    }
    default:
        throw SJsonParseError(format("Invalid escape sequence {}", c), m_row, m_column - 1);
    }
}

void Parser::consume_utf8_char(string& str) {
    std::size_t pos = m_pos - 1;
    auto length = measure_utf8(m_input, pos); // TODO 异常没有携带行号列号
    consume(length - 1);
    for (int i = 0; i < length; i++) {
        str.push_back(m_input[pos + i]);
    }
}

// 获得数字、null、bool 结尾的下一个或文件结尾
// 确保不超出范围，使用者不可增加其值
std::size_t Parser::get_single_end() const {
    std::size_t pos = m_pos;
    while (pos < m_input.size() && m_input[pos] != ',' && m_input[pos] != '}' &&
           m_input[pos] != ']' && !is_json_whitespace(m_input[pos])) {
        ++pos;
    }
    return pos;
}

} // namespace sjson
