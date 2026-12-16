#ifndef SERIALIZER_H
#define SERIALIZER_H

#include "sjson/json.hpp"
#include <string>

namespace sjson {

class Serializer {
private:
    SerializeOptions m_option;
    std::string m_out;
    unsigned m_level;

    size_t collect(const Json&);
    void serialize(const Json&);
    void put_null();
    void put_bool(bool);
    void put_int(int64_t);
    void put_double(double);
    void put_string(const std::string&);
    void put_array(const Json::array_t&);
    void put_object(const Json::object_t&);

    void put_indent();
    void put_endl();
    void put_space();

public:
    Serializer(SerializeOptions option) : m_option(option), m_level(0) {}

    std::string get(const Json& json) {
        if (m_out.empty()) {
            // m_out.reserve(collect(json));
            serialize(json);
        }
        m_level = 0;
        return std::move(m_out);
    }
};

} // namespace sjson

#endif
