#ifndef SJSON_H
#define SJSON_H

#include <initializer_list>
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

    // 用列表初始化构造 Json：
    //   Json{1}                  -> 1        （单个非键值对元素直接取该值）
    //   Json{1, 2, 3}            -> [1,2,3]  （普通列表构造成数组）
    //   Json{{"a", 1}, {"b", 2}} -> {"a":1,"b":2} （键值对构造成对象）
    // 键值对在列表里表现为 ["key", value] 这样一个双元素数组。
    // 如果直接匹配到 object_t 构造，就不会进到这里面，因此把 item 当作单个 json 看就行。
    Json(std::initializer_list<Json> values) {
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
