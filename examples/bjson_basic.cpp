#include "sjson/bjson.hpp"
#include <cassert>
#include <iostream>

using namespace std;
using namespace bjson;

int main(int argc, char** argv) {
    JsonDocument doc = JsonDocument::parse(R"({
        "name": "Alice",
        "age": 25,
        "motto": "Once you know that you gotta let go and you’re going to die, everything changes, The time you spend is really spending time.",
        "scores": [90, 85, 100]
    })");

    auto rtv = doc.rtv();

    auto name = rtv["name"].as_string();
    auto age = rtv["age"].as_integer();
    auto motto = rtv["motto"].as_string();
    cout << name << ": " << age << ", " << motto << endl;
    for (auto ele : rtv["scores"]) {
        cout << ele.as_integer() << ", ";
    }
    cout << endl;
    for (auto key : rtv.keys()) {
        cout << key << ", ";
    }
    cout << endl;
    return 0;
}
