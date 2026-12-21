#include "parser.hpp"
#include "bjson_inner.hpp"
#include "helper.hpp"
#include "unicode.hpp"
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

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

// 之所以采用返回值而不是入参，是因为，入参有可能是 array 或 object 代表，有两种可能。

namespace sjson {

template <typename P>
P::Value Parser<P>::parse_value() {
    skip_whitespace();
    switch (peek()) {
    case '{':
        return parse_object();
    case '[':
        return parse_array();
    case '"':
        return parse_string();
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
        throw gen_exp(SJsonErrorCode::UnexpectedToken, format("Unknow content since: {}", c));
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
P::Value Parser<P>::parse_string() {
    assert(peek_unchecked() == '"');
    consume();
    typename P::String str;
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
    return m_policy.make_string(std::move(str));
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
        m_policy.array_append(arr, parse_value());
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
        auto key = parse_string().template get<string>();
        if (m_policy.is_duplicate_key(obj, key))
            throw gen_exp(SJsonErrorCode::DuplicateKey, format("duplicate object key {}", key));
        skip_whitespace();
        if (!consume_if(':'))
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must followed by a colon");
        skip_whitespace();
        m_policy.object_insert(obj, {std::move(key), parse_value()});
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
        auto [codepoint, offset] = parse_unicode_escape(m_input, m_pos - 2);
        consume(offset - 2);
        encode_utf8(codepoint, str);
        break;
    }
    default:
        throw SJsonParseError(SJsonErrorCode::InvalidEscape,
                              format("Invalid escape sequence {}", c), m_row, m_column - 1);
    }
}

template <typename P>
void Parser<P>::consume_utf8_char(P::String& str) {
    std::size_t pos = m_pos - 1;
    auto length = measure_utf8(m_input, pos);
    consume(length - 1);
    for (int i = 0; i < length; i++) {
        str.push_back(m_input[pos + i]);
    }
}

template class Parser<StandardPolicy>;

} // namespace sjson

namespace bjson {

using namespace sjson;

// cur_node_offset 表示这次构建的节点的在 arena 的索引
void Parser::construct_value(uint32_t cur_node_offset) {
    skip_whitespace();
    switch (peek()) {
    case '{':
        parse_object(cur_node_offset);
        break;
    case '[':
        parse_array(cur_node_offset);
        break;
    case '"':
        parse_string(cur_node_offset, true);
        break;
    case 't':
    case 'f':
        parse_bool(cur_node_offset);
        break;
    case 'n':
        parse_null(cur_node_offset);
        break;
    default:
        parse_number(cur_node_offset);
    }
}

void Parser::parse_null(uint32_t cur_node_offset) {
    auto end_pos = get_single_end();
    if (end_pos - m_pos == 4 && consume_if(4, "null")) {
        new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Null);
        return;
    }
    throw gen_exp(SJsonErrorCode::UnexpectedToken,
                  format("Unknow flag: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

void Parser::parse_bool(uint32_t cur_node_offset) {
    auto end_pos = get_single_end();
    if (end_pos - m_pos == 4 && consume_if(4, "true")) {
        new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::True);
        return;
    }
    if (end_pos - m_pos == 5 && consume_if(5, "false")) {
        new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::False);
        return;
    }
    throw gen_exp(SJsonErrorCode::UnexpectedToken,
                  format("Unknow flag: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

void Parser::parse_number(uint32_t cur_node_offset) {
    auto end_pos = 0;
    char c = peek_unchecked();
    if (std::isdigit(c) || c == '+' || c == '-' || c == '.') {
        end_pos = get_single_end();
    } else {
        throw gen_exp(SJsonErrorCode::UnexpectedToken, format("Unknow content since: {}", c));
    }

    int sign = consume_pm_sign();
    auto pos = m_pos;
    auto res = parse_int(end_pos);
    if (res.has_value()) {
        new (m_arena.get_ptr(cur_node_offset))
            JsonNode(JsonType::Integer, static_cast<int64_t>(sign * res.value()));
        return;
    }
    jump(pos);
    new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Float, sign * parse_double(end_pos));
}

void Parser::parse_string(uint32_t cur_node_offset, bool inline_short_str) {
    assert(peek_unchecked() == '"');
    consume();
    StrProxy str(m_layout.str_range(m_arena));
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
    auto strlen = str.length();
    if (inline_short_str && strlen <= MAX_INLINE_STRING_SIZE) {
        new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Chars, str.sv());
    } else {
        auto str_offset = m_layout.inc_str(strlen);
        new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::String, str_offset, strlen);
        m_stats.string_bytes -= strlen;
    }
}

void Parser::parse_array(uint32_t cur_node_offset) {
    assert(peek_unchecked() == '[');
    consume();
    CounterGuard cg{m_level};
    if (m_level > Parser::MAX_RECURSION_LEVEL)
        throw gen_exp(SJsonErrorCode::MaxDepthExceeded, "exceed max recursion");

    const auto& c = m_stats.get_container_info();
    assert(c.type == JsonType::Array); // 需要注意，如果解析器按键排序，有可能不一样
    uint32_t number = c.element_count;

    // 和字符串一样，一次性全部分配
    auto [start, end] = m_layout.reserve_arr_ele_range(number);
    new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Array, start, number);

    while (true) {
        skip_whitespace();
        if (consume_if(']')) {
            if (number < c.element_count)
                throw gen_exp(SJsonErrorCode::InvalidArray, "Trailing comma");
            break;
        }
        construct_value(start);
        start += sizeof(JsonNode);
        --number; // TODO 还是 ++ 更好，下面只需要一步
        m_stats.array_elements -= 1;
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if(']')) {
                break;
            } else {
                throw gen_exp(SJsonErrorCode::InvalidArray, "Unclosed array");
            }
        }
    }
    assert(0 == number);
}

void sort_obj_entries(uint32_t obj_offset, Arena& arena) {
    const auto& obj = *(arena.get<JsonNode>(obj_offset));
    ObjectEntry* ptr = arena.get<ObjectEntry>(obj.container.offset);
    sort(ptr, ptr + obj.container.size, [&arena](const ObjectEntry& a, const ObjectEntry& b) {
        return a.get_key(arena) < b.get_key(arena);
    });
    // for (int i = 0; i < obj.container.size; ++i) {
    //     const auto& entry = ptr[i];
    //     cout << entry.get_key(arena) << ", ";
    // }
    // cout << endl;
}

void Parser::parse_object(uint32_t cur_node_offset) {
    assert(peek_unchecked() == '{');
    consume();
    CounterGuard cg{m_level};
    if (m_level > Parser::MAX_RECURSION_LEVEL)
        throw gen_exp(SJsonErrorCode::MaxDepthExceeded, "exceed max recursion");

    const auto& c = m_stats.get_container_info();
    assert(c.type == JsonType::Object);
    uint32_t number = c.element_count;

    auto [start, end] = m_layout.reserve_obj_entry_range(number);
    new (m_arena.get_ptr(cur_node_offset)) JsonNode(JsonType::Object, start, number);

    set<string_view> keys; // TODO 效率可能比较低
    while (true) {
        skip_whitespace();
        if (consume_if('}')) {
            if (number < c.element_count)
                throw gen_exp(SJsonErrorCode::InvalidObject, "Trailing comma");
            break;
        }
        if (peek() != '"')
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must be string");
        parse_string(start, false); // TODO 考虑返回 JsonNode
        const auto* tmp_node = m_arena.get<JsonNode>(start);
        auto key = tmp_node->as_string(m_arena);
        if (keys.contains(key))
            throw gen_exp(SJsonErrorCode::DuplicateKey, format("duplicate object key {}", key));
        keys.insert(key);

        // 由于 parse_string 会在 start 构造 node，实际上只需要 offset 和 size
        const auto offset = tmp_node->container.offset;
        const auto size = tmp_node->container.size;
        new (m_arena.get_ptr(start)) uint32_t(offset);
        new (m_arena.get_ptr(start + sizeof(uint32_t))) uint32_t(size);

        skip_whitespace();
        if (!consume_if(':'))
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must followed by a colon");
        skip_whitespace();
        construct_value(start + offsetof(ObjectEntry, value));
        start += sizeof(ObjectEntry);
        --number;
        m_stats.object_entries -= 1;
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if('}')) {
                break;
            } else {
                throw gen_exp(SJsonErrorCode::InvalidObject, "Unclosed object");
            }
        }
    }
    assert(0 == number);
    sort_obj_entries(cur_node_offset, m_arena);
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
    if (c == '+' || c == '-')
        throw gen_exp(SJsonErrorCode::InvalidNumber, "plus-minus sign is more than one");
    return sign;
}

void Parser::consume_escape_char(StrProxy& str) {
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
        throw SJsonParseError(SJsonErrorCode::InvalidEscape,
                              format("Invalid escape sequence {}", c), m_row, m_column - 1);
    }
}

void Parser::consume_utf8_char(StrProxy& str) {
    std::size_t pos = m_pos - 1;
    auto length = measure_utf8(m_input, pos);
    consume(length - 1);
    for (int i = 0; i < length; i++) {
        str.push_back(m_input[pos + i]);
    }
}

} // namespace bjson
