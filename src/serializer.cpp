#include "serializer.hpp"
#include "sjson/exception.hpp"
#include "sjson/json.hpp"
#include <charconv>
#include <cstddef>
#include <format>
#include <string>
#include <system_error>

using namespace std;

namespace sjson {

void Serializer::serialize(const Json& json) {
    if (json.is<string>()) {
        put_string(json.get<string>());
        return;
    }
    if (json.is<int>()) {
        put_int(json.get<int>());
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

void Serializer::put_int(int value) {
    char buffer[32];
    auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (ec != std::errc{}) {
        throw SJsonSerializeError(format("number '{}' serialization failed", value));
    }
    m_out.append(buffer, ptr - buffer);
}

void Serializer::put_double(double value) {
    char buffer[64];
    auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (ec != std::errc{}) {
        throw SJsonSerializeError(format("number '{}' serialization failed", value));
    }
    m_out.append(buffer, ptr - buffer);
}

void Serializer::put_string(const string& value) {
    m_out += '"';
    for (unsigned char c : value) {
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
    put_endl();
    put_indent();
    m_out += ']';
    --m_level;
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
    put_endl();
    put_indent();
    m_out += '}';
    --m_level;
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
