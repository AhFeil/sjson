#include "scanner.hpp"
#include "helper.hpp"
#include "sjson/bjson_inner.hpp"
#include "sjson/exception.hpp"
#include <cassert>
#include <string>
#include <vector>

using namespace std;

namespace bjson {

void JsonScanner::scan_value(ParseStats& stats) {
    switch (peek()) {
    case '{':
        scan_object(stats);
        break;
    case '[':
        scan_array(stats);
        break;
    case '"':
        scan_string(stats, true);
        break;
    default:
        auto end_pos = get_single_end();
        jump(end_pos);
    }
}

// UTF-8 编码的大于 0x80 不检测有效性，有多长就记多长
// 理想情况只检查会改变长度的，也就只有转义符
void JsonScanner::scan_string(ParseStats& stats, bool ignore_short_str) {
    assert(peek_unchecked() == '"');
    consume();
    unsigned length = 0;
    while (true) {
        const auto c = consume();
        ++length;
        if (c == '\\') {
            if (consume() == 'u') {
                ++length; // 暂定，一个 \u 需要两个字节
                consume(4);
            } // 如果非法的，吃掉结尾引号导致统计错误，由 parser 引发异常
        } else if (c == '"') {
            --length;
            break;
        } else if (c >= 0x00 && c <= 0x1F) {
            throw sjson::SJsonParseError("Invalid control charactor", m_row, m_column - 1);
        }
    }
    if (ignore_short_str && length <= MAX_INLINE_STRING_SIZE) return;
    stats.string_bytes += length;
}

void JsonScanner::scan_array(ParseStats& stats) {
    assert(peek_unchecked() == '[');
    consume();
    CounterGuard cg{m_level};
    if (m_level > JsonScanner::MAX_RECURSION_LEVEL) throw gen_exp("exceed max recursion");

    stats.containers.emplace_back(0, JsonType::Array);
    auto i = stats.containers.size() - 1;

    unsigned length = 0;
    while (true) {
        skip_whitespace();
        if (consume_if(']')) {
            if (length > 0) throw gen_exp("Trailing comma");
            break;
        }
        scan_value(stats);
        ++length;
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if(']')) {
                break;
            } else {
                throw gen_exp("Unclosed array");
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
    if (m_level > JsonScanner::MAX_RECURSION_LEVEL) throw gen_exp("exceed max recursion");

    stats.containers.emplace_back(0, JsonType::Object);
    auto i = stats.containers.size() - 1;

    unsigned length = 0;
    while (true) {
        skip_whitespace();
        if (consume_if('}')) {
            if (length > 0) throw gen_exp("Trailing comma");
            break;
        }
        if (peek() != '"') throw gen_exp("object key must be string"); // TODO 自行检测？
        // TODO 短字符串没有优化
        scan_string(
            stats, false); // 未检查重复，在合法情况下，没影响；不合法下，会在解析时抛出异常，没问题
        skip_whitespace();
        if (!consume_if(':')) throw gen_exp("object key must followed by a colon");
        skip_whitespace();
        scan_value(stats);
        ++length;
        skip_whitespace();
        if (!consume_if(',')) {
            if (consume_if('}')) {
                break;
            } else {
                throw gen_exp("Unclosed object");
            }
        }
    }
    stats.containers[i].element_count = length;
    stats.object_entries += length;
}

} // namespace bjson

unsigned char ScannerBase::peek() const {
    if (m_pos >= m_input.size()) throw gen_exp("Invalid json format");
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
    if (m_pos >= m_input.size()) throw gen_exp("Go to end.");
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
