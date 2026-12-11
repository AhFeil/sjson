#include "sjson/json.hpp"
#include "parser.hpp"
#include "serializer.hpp"

namespace sjson {

Json Json::parse(std::string_view input) {
    return Parser(input).get();
}

std::string Json::dump(const SerializeOptions& option) const {
    Serializer slr(option);
    return slr.get(*this);
}

bool Json::operator==(const Json& other) const noexcept {
    if (this == &other) return true;
    if (is_null() || other.is_null()) return false;
    // if (m_value.index() != other.m_value.index()) return false;
    return m_value == other.m_value;
}

} // namespace sjson
