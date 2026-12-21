#ifndef PARSER_H
#define PARSER_H

#include "helper.hpp"
#include "scanner.hpp"
#include "sjson/bjson.hpp"
#include "unicode.hpp"
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstring>
#include <format>
#include <string_view>
#include <type_traits>
#include <utility>

namespace bjson {

struct ArenaPolicy; // 改用接口

}

namespace sjson {

struct StandardPolicy;

inline constexpr unsigned MAX_RECURSION_LEVEL = 1000;

template <typename P>
class Parser : public ScannerBase {
public:
    static constexpr unsigned MAX_RECURSION_LEVEL = sjson::MAX_RECURSION_LEVEL;
    using Value = typename P::Value;

private:
    P m_policy;

    Value construct_value();
    Value parse_null();
    Value parse_bool();
    Value parse_number();
    Value parse_string(bool inline_short_str);
    Value parse_array();
    Value parse_object();

    int consume_pm_sign(); // plus-minus sign
    void consume_escape_char(P::String& str);
    void consume_utf8_char(P::String& str);

public:
    explicit Parser(std::string_view input)
        requires std::is_same_v<P, StandardPolicy>
        : ScannerBase(input) {}
    explicit Parser(std::string_view input, bjson::Arena& arena, bjson::MemoryLayout& layout,
                    bjson::ParseStats& stats)
        requires std::is_same_v<P, bjson::ArenaPolicy>
        : ScannerBase(input), m_policy(arena, layout, stats) {}

    Value construct() {
        skip_whitespace();
        if (m_pos == m_input.size())
            throw gen_exp(SJsonErrorCode::UnexpectedEnd, "Invalid json, it is empty.");
        auto json = construct_value();
        skip_whitespace();
        if (m_pos != m_input.size())
            throw gen_exp(SJsonErrorCode::UnexpectedToken, "Invalid json, more than one value.");
        return json;
    }

    Value get() {
        return construct();
    }
};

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

// 之所以采用返回值而不是入参，是因为，入参有可能是 array 或 object 代表，有两种可能。

template <typename P>
P::Value Parser<P>::construct_value() {
    skip_whitespace();
    switch (peek()) {
    case '{':
        return parse_object();
    case '[':
        return parse_array();
    case '"':
        return parse_string(true);
    case 't':
    case 'f':
        return parse_bool();
    case 'n':
        return parse_null();
    default:
        return parse_number();
    }
}

// 这里三种单值（number、bool、null）逻辑都是先找到结尾，然后校验、赋值，最后修改索引
template <typename P>
P::Value Parser<P>::parse_null() {
    auto end_pos = get_single_end();
    if (end_pos - m_pos == 4 && consume_if(4, "null")) return m_policy.make_null();
    throw gen_exp(SJsonErrorCode::UnexpectedToken,
                  format("Unknow flag: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

template <typename P>
P::Value Parser<P>::parse_bool() {
    auto end_pos = get_single_end();
    if (end_pos - m_pos == 4 && consume_if(4, "true")) return m_policy.make_bool(true);
    if (end_pos - m_pos == 5 && consume_if(5, "false")) return m_policy.make_bool(false);
    throw gen_exp(SJsonErrorCode::UnexpectedToken,
                  format("Unknow flag: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

template <typename P>
P::Value Parser<P>::parse_number() {
    auto end_pos = 0;
    char c = peek_unchecked();
    if (std::isdigit(c) || c == '+' || c == '-' || c == '.') {
        end_pos = get_single_end();
    } else {
        throw gen_exp(SJsonErrorCode::UnexpectedToken, std::format("Unknow content since: {}", c));
    }

    int sign = consume_pm_sign();
    auto pos = m_pos;
    auto res = parse_int(end_pos);
    if (res.has_value()) {
        return m_policy.make_integer(sign * res.value());
    }
    jump(pos);
    return m_policy.make_float(sign * parse_double(end_pos));
}

template <typename P>
P::Value Parser<P>::parse_string(bool inline_short_str) {
    assert(peek_unchecked() == '"');
    consume();
    auto str = m_policy.make_string(inline_short_str);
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
            throw SJsonParseError(SJsonErrorCode::InvalidString, "Invalid control charactor", m_row,
                                  m_column - 1);
        }
        str.push_back(c);
    }
    return m_policy.finish_string(std::move(str), inline_short_str);
}

template <typename P>
P::Value Parser<P>::parse_array() {
    assert(peek_unchecked() == '[');
    consume();
    CounterGuard cg{m_level};
    if (m_level > Parser<P>::MAX_RECURSION_LEVEL)
        throw gen_exp(SJsonErrorCode::MaxDepthExceeded, "exceed max recursion");

    auto arr = m_policy.make_array();
    while (true) {
        skip_whitespace();
        if (consume_if(']')) {
            if (!m_policy.is_empty_array(arr))
                throw gen_exp(SJsonErrorCode::InvalidArray, "Trailing comma");
            break;
        }
        m_policy.array_append(arr, construct_value());
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if(']')) {
                break;
            } else {
                throw gen_exp(SJsonErrorCode::InvalidArray, "Unclosed array");
            }
        }
    }
    return m_policy.finish_array(std::move(arr));
}

template <typename P>
P::Value Parser<P>::parse_object() {
    assert(peek_unchecked() == '{');
    consume();
    CounterGuard cg{m_level};
    if (m_level > Parser<P>::MAX_RECURSION_LEVEL)
        throw gen_exp(SJsonErrorCode::MaxDepthExceeded, "exceed max recursion");

    auto obj = m_policy.make_object();
    while (true) {
        skip_whitespace();
        if (consume_if('}')) {
            if (!m_policy.is_empty_object(obj))
                throw gen_exp(SJsonErrorCode::InvalidObject, "Trailing comma");
            break;
        }
        if (peek() != '"')
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must be string");
        auto key = m_policy.get_string(parse_string(false));
        if constexpr (P::CHECK_DUPLICATE_KEY) {
            if (m_policy.is_duplicate_key(obj, key))
                throw gen_exp(SJsonErrorCode::DuplicateKey, "duplicate object key");
            // throw gen_exp(SJsonErrorCode::DuplicateKey, std::format("duplicate object key {}",
            // key)); TODO
        }
        m_policy.object_adjust(obj);

        skip_whitespace();
        if (!consume_if(':'))
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must followed by a colon");
        skip_whitespace();
        m_policy.object_insert(obj, {std::move(key), construct_value()});

        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if('}')) {
                break;
            } else {
                throw gen_exp(SJsonErrorCode::InvalidObject, "Unclosed object");
            }
        }
    }
    return m_policy.finish_object(std::move(obj));
}

template <typename P>
int Parser<P>::consume_pm_sign() {
    int sign = 1;
    char c = peek_unchecked();
    if (c == '+') {
        consume();
    } else if (c == '-') {
        consume();
        sign = -1;
    }
    c = peek();
    if (c == '+' || c == '-')
        throw gen_exp(SJsonErrorCode::InvalidNumber, "plus-minus sign is more than one");
    return sign;
}

template <typename P>
void Parser<P>::consume_escape_char(P::String& str) {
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
        auto [codepoint, offset] = unicode::parse_unicode_escape(m_input, m_pos - 2);
        consume(offset - 2);
        unicode::encode_utf8(codepoint, str);
        break;
    }
    default:
        throw SJsonParseError(SJsonErrorCode::InvalidEscape,
                              std::format("Invalid escape sequence {}", c), m_row, m_column - 1);
    }
}

template <typename P>
void Parser<P>::consume_utf8_char(P::String& str) {
    std::size_t pos = m_pos - 1;
    auto length = unicode::measure_utf8(m_input, pos);
    consume(length - 1);
    for (int i = 0; i < length; i++) {
        str.push_back(m_input[pos + i]);
    }
}

} // namespace sjson

#endif
