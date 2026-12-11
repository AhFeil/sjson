#include <stdexcept>
#include <string>

using namespace std;

// 判断是否为 UTF-8 continuation byte
bool is_continuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

// 获取一个十六进制数字的值
unsigned hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    throw std::runtime_error("Invalid hexadecimal digit");
}

// 读取 4 个十六进制数字
char16_t read_hex4(const std::string_view& input, size_t pos) {
    if (input.size() - pos < 4) {
        throw std::runtime_error("Incomplete Unicode escape");
    }
    unsigned value = 0;
    for (int i = 0; i < 4; ++i) {
        value = (value << 4) | hex_value(input[pos + i]);
    }
    return static_cast<char16_t>(value);
}

void write_hex4(char16_t value, string& output) {
    static constexpr char hex[] = "0123456789abcdef";

    output += "\\u";

    for (int i = 12; i >= 0; i -= 4) {
        output.push_back(hex[(value >> i) & 0xF]);
    }
}

namespace unicode {

unsigned measure_utf8(const string_view& input, size_t pos) {
    if (pos >= input.size()) {
        throw std::runtime_error("Unexpected end of UTF-8 input");
    }

    const auto first = static_cast<unsigned char>(input[pos]);
    unsigned length;

    if (first <= 0x7F) {
        length = 1;
    } else if (first >= 0xC2 && first <= 0xDF) {
        length = 2;
    } else if (first >= 0xE0 && first <= 0xEF) {
        length = 3;
    } else if (first >= 0xF0 && first <= 0xF4) {
        length = 4;
    } else {
        throw std::runtime_error("Invalid UTF-8 leading byte");
    }

    if (pos + length > input.size()) {
        throw std::runtime_error("Incomplete UTF-8 sequence");
    }

    // 检查后续字节
    for (int i = 1; i < length; ++i) {
        if (!is_continuation(static_cast<unsigned char>(input[pos + i]))) {
            throw std::runtime_error("Invalid UTF-8 continuation byte");
        }
    }

    // 检查过长编码、代理区间以及超过 U+10FFFF 的编码
    if (length == 3) {
        const auto second = static_cast<unsigned char>(input[pos + 1]);
        if (first == 0xE0 && second < 0xA0) {
            throw std::runtime_error("Overlong UTF-8 encoding");
        }

        if (first == 0xED && second >= 0xA0) {
            throw std::runtime_error("UTF-8 encodes a surrogate");
        }
    }

    if (length == 4) {
        const auto second = static_cast<unsigned char>(input[pos + 1]);

        if (first == 0xF0 && second < 0x90) {
            throw std::runtime_error("Overlong UTF-8 encoding");
        }

        if (first == 0xF4 && second > 0x8F) {
            throw std::runtime_error("Codepoint exceeds U+10FFFF");
        }
    }

    return length;
}

pair<char32_t, unsigned> decode_utf8(const string_view& input, size_t pos) {
    char32_t codepoint;
    const auto length = measure_utf8(input, pos);
    const auto first = static_cast<unsigned char>(input[pos]);
    switch (length) {
    case 1:
        codepoint = first;
        break;
    case 2:
        codepoint = first & 0x1F;
        break;
    case 3:
        codepoint = first & 0x0F;
        break;
    case 4:
        codepoint = first & 0x07;
        break;
    }
    for (int i = 1; i < length; ++i) {
        codepoint = (codepoint << 6) | (static_cast<unsigned char>(input[pos + i]) & 0x3F);
    }
    return {codepoint, length};
}

void encode_utf8(char32_t codepoint, string& output) {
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

pair<char32_t, unsigned> parse_unicode_escape(const string_view& input, size_t pos) {
    if (pos + 6 > input.size() || input[pos] != '\\' || input[pos + 1] != 'u') {
        throw std::runtime_error("Missing Unicode escape");
    }
    pos += 2;
    const char16_t first = read_hex4(input, pos);
    pos += 4;
    // 孤立低代理项
    if (first >= 0xDC00 && first <= 0xDFFF) {
        throw std::runtime_error("Unexpected low surrogate");
    }
    // 高代理项，必须跟随低代理项
    if (first >= 0xD800 && first <= 0xDBFF) {
        if (pos + 6 > input.size() || input[pos] != '\\' || input[pos + 1] != 'u') {
            throw std::runtime_error("Missing low surrogate");
        }
        pos += 2;

        const char16_t second = read_hex4(input, pos);
        if (second < 0xDC00 || second > 0xDFFF) {
            throw std::runtime_error("Invalid low surrogate");
        }
        const char32_t codepoint = 0x10000 + ((static_cast<char32_t>(first) - 0xD800) << 10) +
                                   (static_cast<char32_t>(second) - 0xDC00);

        return {codepoint, 12};
    }

    return {static_cast<char32_t>(first), 6};
}

void escape_unicode(char32_t codepoint, string& output) {
    if (codepoint > 0x10FFFF || (codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
        throw std::runtime_error("Invalid Unicode codepoint");
    }

    if (codepoint <= 0xFFFF) {
        write_hex4(static_cast<char16_t>(codepoint), output);
    } else {
        codepoint -= 0x10000;

        const char16_t high = 0xD800 + (codepoint >> 10);
        const char16_t low = 0xDC00 + (codepoint & 0x3FF);
        write_hex4(high, output);
        write_hex4(low, output);
    }
}

} // namespace unicode
