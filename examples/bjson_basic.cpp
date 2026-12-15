#include "sjson/bjson.hpp"
#include <iostream>

using namespace std;
using namespace bjson;

int main(int argc, char** argv) {
    JsonDocument doc = JsonDocument::parse(R"({
        "name": "Alice",
        "age": 25,
        "scores": [90, 85, 100]
    })");

    auto rtv = doc.rtv();

    auto name = rtv["name"].as_string();
    auto age = rtv["age"].as_integer();
    cout << name << ":" << age << endl;
    return 0;
}
