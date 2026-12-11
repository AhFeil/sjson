#ifndef UNICODE_H
#define UNICODE_H

#include <string>

namespace unicode {

// 如果涉及到各种编码之间的转换，就先转换到 32 位的中间值 Unicode 再转换到其他的

// 测量当前位置开始的 UTF-8 字符占几个字节，如果非法就抛出异常
unsigned measure_utf8(const std::string_view& input, size_t pos);

// 返回当前位置开始的 UTF-8 字符解码为 Unicode 索引，如果非法就抛出异常
std::pair<char32_t, unsigned> decode_utf8(const std::string_view& input, size_t pos);

// 将 Unicode 索引编码为 UTF-8 字符字节，如果索引超出范围就抛出异常
void encode_utf8(char32_t codepoint, std::string& output);

// 返回当前位置开始的 JSON Unicode Escape 解析后的 Unicode 索引，如果非法就抛出异常
std::pair<char32_t, unsigned> parse_unicode_escape(const std::string_view& input, size_t pos);

// 将 Unicode 索引转义为 JSON Unicode Escape，如果索引超出范围就抛出异常
void escape_unicode(char32_t codepoint, std::string& output);

} // namespace unicode

#endif
