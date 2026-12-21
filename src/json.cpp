#include "sjson/json.hpp"
#include "parser.hpp"
#include "serializer.hpp"

namespace sjson {

struct StandardPolicy {
    using Value = Json;
    using Array = Json::array_t;
    using Object = Json::object_t;
    using String = std::string;

    Value make_null() {
        return nullptr;
    }

    Value make_bool(bool value) {
        return value;
    }

    Value make_integer(int64_t value) {
        return value;
    }

    Value make_float(double value) {
        return value;
    }

    Value make_string(String&& value) {
        return std::move(value);
    }

    String make_string(uint8_t) {
        return String{};
    }

    Value finish_string(String&& value, uint8_t) {
        return std::move(value);
    }

    String get_string(const Value& value) {
        return value.get<std::string>();
    }

    Array make_array() {
        return {};
    }

    void array_append(Array& arr, Value&& value) {
        arr.push_back(std::move(value));
    }

    Value finish_array(Array&& arr) {
        return std::move(arr);
    }

    bool is_empty_array(const Array& arr) const {
        return arr.size() == 0;
    }

    Object make_object() {
        return {};
    }

    void object_insert(Object& obj, std::pair<String&&, Value&&> obj_entry) {
        obj.emplace(std::move(obj_entry.first), std::move(obj_entry.second));
    }

    void object_adjust(Object& obj) {
        return;
    }

    Value finish_object(Object&& obj) {
        return std::move(obj);
    }

    static constexpr bool CHECK_DUPLICATE_KEY = true;

    bool is_empty_object(const Object& obj) const {
        return obj.size() == 0;
    }

    bool is_duplicate_key(const Object& obj, String& key) const {
        return obj.contains(key);
    }
};

template class Parser<StandardPolicy>;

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
