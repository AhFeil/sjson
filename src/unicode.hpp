#ifndef UNICODE_H
#define UNICODE_H

#include <stdexcept>
#include <string>

namespace unicode {

// 如果涉及到各种编码之间的转换，就先转换到 32 位的中间值 Unicode 再转换到其他的

// 测量当前位置开始的 UTF-8 字符占几个字节，如果非法就抛出异常
unsigned measure_utf8(const std::string_view& input, size_t pos);

// 返回当前位置开始的 UTF-8 字符解码为 Unicode 索引，如果非法就抛出异常
std::pair<char32_t, unsigned> decode_utf8(const std::string_view& input, size_t pos);

// 将 Unicode 索引编码为 UTF-8 字符字节，如果索引超出范围就抛出异常
template <typename T>
void encode_utf8(char32_t codepoint, T& output) {
    if (codepoint > 0x10FFFF || (codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
        throw std::runtime_error("Invalid Unicode codepoint");
    }

    if (codepoint <= 0x7F) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FF) {
        output.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        output.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else {
        output.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
}

constexpr size_t utf8_size(char32_t cp) {
    if (cp <= 0x7F) return 1;
    if (cp <= 0x7FF) return 2;
    if (cp <= 0xFFFF) return 3;
    return 4;
}

// 返回当前位置开始的 JSON Unicode Escape (UTF-16) 解析后的 Unicode 索引，如果非法就抛出异常
std::pair<char32_t, unsigned> parse_unicode_escape(const std::string_view& input, size_t pos);

// 将 Unicode 索引转义为 JSON Unicode Escape (UTF-16)，如果索引超出范围就抛出异常
void escape_unicode(char32_t codepoint, std::string& output);

} // namespace unicode

#endif
