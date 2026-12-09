#include "sjson/json.hpp"

namespace sjson {

Json Json::parse(std::string_view input) {
    return Json();
}

std::string Json::dump() const {
    return std::string();
}

bool Json::operator==(const Json& other) const noexcept {
    if (this == &other) return true;
    if (is_null() || other.is_null()) return false;
    // if (m_value.index() != other.m_value.index()) return false;
    return m_value == other.m_value;
}

} // namespace sjson
