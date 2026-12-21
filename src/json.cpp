#include "sjson/json.hpp"
#include "parser.hpp"
#include "serializer.hpp"

namespace sjson {

Json Json::parse(std::string_view input) {
    return Parser<StandardPolicy>(input).get();
}

std::string Json::dump(const SerializeOptions& option) const {
    Serializer slr(option);
    return slr.get(*this);
}

bool Json::operator==(const Json& other) const noexcept {
    if (this == &other) return true;
    if (is_null() || other.is_null()) return false;
    return m_value == other.m_value;
}

Json::Json(std::initializer_list<Json> values) {
    if (values.size() == 0) {
        m_value = nullptr;
        return;
    }

    bool is_object = true;
    for (const Json& item : values) {
        const auto* arr = item.get_if<array_t>();
        if (arr == nullptr || arr->size() != 2 || !arr->at(0).is<std::string>()) {
            is_object = false;
            break;
        }
    }
    if (is_object) {
        object_t obj;
        for (const Json& item : values) {
            const auto& arr = item.get<array_t>();
            obj.emplace(arr.at(0).get<std::string>(), arr.at(1));
        }
        m_value = std::move(obj);
        return;
    }
    if (values.size() == 1) {
        m_value = (*values.begin()).m_value;
        return;
    }
    m_value = array_t(values);
}

} // namespace sjson
