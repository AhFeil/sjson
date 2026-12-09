#include "sjson/json.hpp"

#include <iostream>

using namespace sjson;


int main() {
    Json::object_t object;

    object["name"] = "Alice";
    object["age"] = 25;
    object["active"] = true;

    Json::array_t hobbies;
    hobbies.emplace_back("C++");
    hobbies.emplace_back("Python");

    object["hobbies"] = std::move(hobbies);

    Json json(std::move(object));

    // 访问 Object
    auto& obj = json.get<Json::object_t>();
    std::cout << obj["name"].get<std::string>() << '\n';
    std::cout << obj["age"].get<int>() << '\n';

    // 访问 Array
    auto& arr = obj["hobbies"].get<Json::array_t>();
    for (const auto& item : arr) {
        std::cout << item.get<std::string>() << '\n';
    }

    return 0;
}
