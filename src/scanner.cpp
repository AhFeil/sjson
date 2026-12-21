#include "scanner.hpp"
#include "bjson_inner.hpp"
#include "helper.hpp"
#include "sjson/exception.hpp"
#include "unicode.hpp"
#include <cassert>
#include <charconv>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

using namespace std;

namespace bjson {

using namespace sjson;

void JsonScanner::scan_value(ParseStats& stats) {
    switch (peek()) {
    case '{':
        scan_object(stats);
        break;
    case '[':
        scan_array(stats);
        break;
    case '"':
        scan_string(stats, MAX_INLINE_STRING_SIZE);
        break;
    default:
        auto end_pos = get_single_end();
        jump(end_pos);
    }
}

// UTF-8 编码的大于 0x80 不检测有效性，有多长就记多长
// 理想情况只检查会改变长度的，也就只有转义符
void JsonScanner::scan_string(ParseStats& stats, uint8_t inline_limit) {
    assert(peek_unchecked() == '"');
    consume();
    unsigned length = 0;
    while (true) {
        const auto c = consume();
        ++length;
        if (c == '\\') {
            if (consume() == 'u') {
                auto [codepoint, offset] = unicode::parse_unicode_escape(m_input, m_pos - 2);
                consume(offset - 2);
                length += unicode::utf8_size(codepoint) - 1;
            } // 如果非法的，吃掉结尾引号导致统计错误，由 parser 引发异常
        } else if (c == '"') {
            --length;
            break;
        } else if (c >= 0x00 && c <= 0x1F) {
            throw SJsonParseError(SJsonErrorCode::InvalidString, "Invalid control charactor", m_row,
                                  m_column - 1);
        }
    }
    if (length <= inline_limit) return;
    stats.string_bytes += length;
}

void JsonScanner::scan_array(ParseStats& stats) {
    assert(peek_unchecked() == '[');
    consume();
    CounterGuard cg{m_level};
    if (m_level > JsonScanner::MAX_RECURSION_LEVEL)
        throw gen_exp(SJsonErrorCode::MaxDepthExceeded, "exceed max recursion");

    stats.containers.emplace_back(0, JsonType::Array);
    auto i = stats.containers.size() - 1;

    unsigned length = 0;
    while (true) {
        skip_whitespace();
        if (consume_if(']')) {
            if (length > 0) throw gen_exp(SJsonErrorCode::InvalidArray, "Trailing comma");
            break;
        }
        scan_value(stats);
        ++length;
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if(']')) {
                break;
            } else {
                throw gen_exp(SJsonErrorCode::InvalidArray, "Unclosed array");
            }
        }
    }
    stats.containers[i].element_count = length;
    stats.array_elements += length;
}

void JsonScanner::scan_object(ParseStats& stats) {
    assert(peek_unchecked() == '{');
    consume();
    CounterGuard cg{m_level};
    if (m_level > JsonScanner::MAX_RECURSION_LEVEL)
        throw gen_exp(SJsonErrorCode::MaxDepthExceeded, "exceed max recursion");

    stats.containers.emplace_back(0, JsonType::Object);
    auto i = stats.containers.size() - 1;

    // 直接用原始 string_view 检测重复键，避免解码
    std::unordered_set<std::string_view> keys;

    unsigned length = 0;
    while (true) {
        skip_whitespace();
        if (consume_if('}')) {
            if (length > 0) throw gen_exp(SJsonErrorCode::InvalidObject, "Trailing comma");
            break;
        }
        if (peek() != '"')
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must be string");
        const auto key_start = m_pos;
        scan_string(stats, MAX_INLINE_KEY_SIZE);
        const std::string_view key(m_input.data() + key_start, m_pos - key_start);
        if (!keys.insert(key).second)
            throw gen_exp(SJsonErrorCode::DuplicateKey, "duplicate object key");
        skip_whitespace();
        if (!consume_if(':'))
            throw gen_exp(SJsonErrorCode::InvalidObject, "object key must followed by a colon");
        skip_whitespace();
        scan_value(stats);
        ++length;
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if('}')) {
                break;
            } else {
                throw gen_exp(SJsonErrorCode::InvalidObject, "Unclosed object");
            }
        }
    }
    stats.containers[i].element_count = length;
    stats.object_entries += length;
}

} // namespace bjson

// 保证当前 m_pos 指向数字第一个字符，不含正负号
optional<int64_t> ScannerBase::parse_int(size_t end_pos) {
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
                throw gen_exp(sjson::SJsonErrorCode::InvalidNumber,
                              format("Leading zero is illegal: {}", m_input.substr(m_pos, 2)));
            return optional<int64_t>(); // 交给 double 尝试解析
        }
        consume(2);
        if (m_pos == end_pos)
            throw gen_exp(sjson::SJsonErrorCode::InvalidNumber,
                          format("Illegal number: {}", m_input.substr(m_pos - 2, 2)));
    }
    int64_t v;
    auto result = std::from_chars(m_input.data() + m_pos, m_input.data() + end_pos, v, base);
    if (result.ec == std::errc{} && result.ptr == m_input.data() + end_pos) {
        jump(end_pos);
        return optional<int64_t>(v);
    }
    return optional<int64_t>(); // 交给 double 尝试解析
}

double ScannerBase::parse_double(size_t end_pos) {
    double v;
    auto result = std::from_chars(m_input.data() + m_pos, m_input.data() + end_pos, v);
    if (result.ec == std::errc{} && result.ptr == m_input.data() + end_pos) {
        jump(end_pos);
        return v;
    }
    throw gen_exp(sjson::SJsonErrorCode::InvalidNumber,
                  format("Failed to parse number: {}", m_input.substr(m_pos, end_pos - m_pos)));
}

unsigned char ScannerBase::peek() const {
    if (m_pos >= m_input.size())
        throw gen_exp(sjson::SJsonErrorCode::UnexpectedEnd, "Invalid json format");
    return m_input[m_pos];
}

// 需调用方保证不会越界
unsigned char ScannerBase::peek(std::size_t offset) const {
    assert(m_pos + offset < m_input.size());
    return m_input[m_pos + offset];
}

// 需调用方保证不会越界
unsigned char ScannerBase::peek_unchecked() const {
    assert(m_pos < m_input.size());
    return m_input[m_pos];
}

unsigned char ScannerBase::consume() {
    if (m_pos >= m_input.size()) throw gen_exp(sjson::SJsonErrorCode::UnexpectedEnd, "Go to end.");
    ++m_column;
    return m_input[m_pos++];
}

// 需调用方保证不会越界
void ScannerBase::consume(std::size_t offset) {
    assert(m_pos + offset <= m_input.size());
    m_column += offset;
    m_pos += offset;
}

bool ScannerBase::consume_if(unsigned char expected) {
    if (expected == consume()) return true;
    --m_column;
    --m_pos;
    return false;
}

// 需调用方保证不会越界
bool ScannerBase::consume_if(size_t len, const string& str) {
    assert(m_pos + len <= m_input.size());
    if (m_input.compare(m_pos, len, str) == 0) {
        m_column += len;
        m_pos += len;
        return true;
    }
    return false;
}

// 需调用方保证不会越界
void ScannerBase::jump(std::size_t t_pos) {
    assert(t_pos >= 0 && t_pos <= m_input.size());
    int offset = t_pos - m_pos;
    m_column += offset;
    m_pos = t_pos;
}

void ScannerBase::skip_whitespace() {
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

std::size_t ScannerBase::get_single_end() const {
    return get_single_type_end(m_pos, m_input);
}
