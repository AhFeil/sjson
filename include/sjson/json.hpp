#ifndef SJSON_H
#define SJSON_H

#include <map>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace sjson {

struct SerializeOptions {
    int indent = -1;
    char indent_char = ' ';
    bool ensure_ascii = false;
};

class Json {
public:
    using array_t = std::vector<Json>;
    using object_t = std::map<std::string, Json>;
    using value_t = std::variant<std::nullptr_t, bool, int, double, std::string, array_t, object_t>;

private:
    value_t m_value;

public:
    Json() : m_value(nullptr) {}
    Json(std::nullptr_t) : m_value(nullptr) {}
    Json(bool v) : m_value(v) {}
    Json(int v) : m_value(v) {}
    Json(double v) : m_value(v) {}
    Json(std::string v) : m_value(std::move(v)) {}
    Json(const char* v) : m_value(std::string(v)) {}
    Json(array_t v) : m_value(std::move(v)) {}
    Json(object_t v) : m_value(std::move(v)) {}

    // 类型判断
    template <typename T>
    bool is() const noexcept {
        return std::holds_alternative<T>(m_value);
    }

    bool is_null() const noexcept {
        return std::holds_alternative<std::nullptr_t>(m_value);
    }

    // 类型访问
    template <typename T>
    const T& get() const {
        return std::get<T>(m_value);
    }

    template <typename T>
    T& get() {
        return std::get<T>(m_value);
    }

    template <typename T>
    const T* get_if() const noexcept {
        return std::get_if<T>(&m_value);
    }

    template <typename T>
    T* get_if() noexcept {
        return std::get_if<T>(&m_value);
    }

    bool operator==(const Json&) const noexcept;

    static Json parse(std::string_view);
    std::string dump(const SerializeOptions&) const;
};

} // namespace sjson

#endif
