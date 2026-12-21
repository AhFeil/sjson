#include "serializer.hpp"
#include "scanner.hpp"
#include "sjson/exception.hpp"
#include "unicode.hpp"
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <system_error>

using namespace std;
using namespace unicode;

namespace sjson {

// 没统计pretty的空格，反倒更慢了
size_t Serializer::collect(const Json& json) {
    bjson::ParseStats stats{};
    if (json.is<string>()) {
        auto s = json.get<string>().size();
        stats.string_bytes += s + 2;
    } else if (json.is<sjson::Json::object_t>()) {
        auto obj = json.get<sjson::Json::object_t>();
        if (obj.size() > 0) {
            stats.object_entries += obj.size();
            // stats.containers.emplace_back(obj.size(), bjson::JsonType::Object);
            stats.string_bytes += obj.size() - 1;
            for (const auto& [key, val] : obj) {
                stats.string_bytes += key.size();
                collect(val);
            }
        }
    } else if (json.is<sjson::Json::array_t>()) {
        auto arr = json.get<sjson::Json::array_t>();
        if (arr.size() > 0) {
            stats.array_elements += arr.size();
            // stats.containers.emplace_back(arr.size(), bjson::JsonType::Array);
            stats.string_bytes += arr.size() - 1; // 统计逗号
            for (const auto& ele : arr) {
                collect(ele);
            }
        }
    } else {
        stats.string_bytes += 5; // 其他单值都按 5 统计
    }
    return stats.string_bytes + (stats.array_elements + stats.object_entries) * 2;
}

void Serializer::serialize(const Json& json) {
    if (json.is<string>()) {
        put_string(json.get<string>());
        return;
    }
    if (json.is<int64_t>()) {
        put_int(json.get<int64_t>());
        return;
    }
    if (json.is<double>()) {
        put_double(json.get<double>());
        return;
    }
    if (json.is<bool>()) {
        put_bool(json.get<bool>());
        return;
    }
    if (json.is<Json::object_t>()) {
        put_object(json.get<Json::object_t>());
        return;
    }
    if (json.is<Json::array_t>()) {
        put_array(json.get<Json::array_t>());
        return;
    }
    if (json.is<nullptr_t>()) {
        put_null();
    }
}

void Serializer::put_null() {
    m_out += "null";
}

void Serializer::put_bool(bool value) {
    m_out += (value ? "true" : "false");
}

void Serializer::put_int(int64_t value) {
    char buffer[32];
    auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (ec != std::errc{}) {
        throw SJsonSerializeError(SJsonSerializeErrorCode::NumberSerializationFailed,
                                  format("number '{}' serialization failed", value));
    }
    m_out.append(buffer, ptr - buffer);
}

void Serializer::put_double(double value) {
    if (!std::isfinite(value)) {
        throw SJsonSerializeError(SJsonSerializeErrorCode::NonFiniteNumber,
                                  format("number '{}' is not representable in JSON", value));
    }
    char buffer[64];
    auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (ec != std::errc{}) {
        throw SJsonSerializeError(SJsonSerializeErrorCode::NumberSerializationFailed,
                                  format("number '{}' serialization failed", value));
    }
    m_out.append(buffer, ptr - buffer);
}

void Serializer::put_string(const string& value) {
    m_out += '"';
    for (size_t i = 0; i < value.size(); ++i) {
        unsigned char c = value.at(i);
        switch (c) {
        case '"':
            m_out += "\\\"";
            break;
        case '\\':
            m_out += "\\\\";
            break;
        case '\b':
            m_out += "\\b";
            break;
        case '\f':
            m_out += "\\f";
            break;
        case '\n':
            m_out += "\\n";
            break;
        case '\r':
            m_out += "\\r";
            break;
        case '\t':
            m_out += "\\t";
            break;
        default:
            if (c < 0x20) {
                m_out += "\\u00";
                char buffer[2];
                auto [ptr, ec] = to_chars(buffer, buffer + 2, c, 16);
                if (ptr - buffer == 1) {
                    m_out += '0';
                    m_out.append(buffer, 1);
                } else {
                    m_out.append(buffer, 2);
                }
            } else if (c >= 0x80) {
                unsigned length;
                try {
                    if (m_option.ensure_ascii) {
                        auto res = decode_utf8(value, i);
                        length = res.second;
                        escape_unicode(res.first, m_out);
                    } else {
                        length = measure_utf8(value, i);
                        for (int j = 0; j < length; j++) {
                            m_out.push_back(value[i + j]);
                        }
                    }
                } catch (const std::runtime_error& e) {
                    throw SJsonSerializeError(SJsonSerializeErrorCode::InvalidUtf8, e.what());
                }
                i += length - 1;
            } else {
                m_out += c;
            }
        }
    }
    m_out += '"';
}

void Serializer::put_array(const Json::array_t& value) {
    if (value.size() == 0) {
        m_out += "[]";
        return;
    }
    ++m_level;
    m_out += '[';
    put_endl();
    put_indent();
    bool is_first = true;
    for (const Json& ele : value) {
        if (!is_first) {
            m_out += ',';
            put_endl();
            put_indent();
        }
        serialize(ele);
        is_first = false;
    }
    --m_level;
    put_endl();
    put_indent();
    m_out += ']';
}

void Serializer::put_object(const Json::object_t& value) {
    if (value.size() == 0) {
        m_out += "{}";
        return;
    }
    ++m_level;
    m_out += '{';
    put_endl();
    put_indent();
    bool is_first = true;
    for (const auto& [key, val] : value) {
        if (!is_first) {
            m_out += ',';
            put_endl();
            put_indent();
        }
        serialize(key);
        m_out += ':';
        put_space();
        serialize(val);
        is_first = false;
    }
    --m_level;
    put_endl();
    put_indent();
    m_out += '}';
}

void Serializer::put_indent() {
    if (m_option.indent > 0) {
        m_out.append(m_option.indent * m_level, m_option.indent_char);
    }
}

void Serializer::put_endl() {
    if (m_option.indent >= 0) m_out += '\n';
}

void Serializer::put_space() {
    if (m_option.indent >= 0) m_out += ' ';
}

} // namespace sjson
