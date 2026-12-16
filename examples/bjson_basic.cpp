#include "sjson/bjson.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

using namespace std;
using namespace bjson;

std::string read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open " + path);
    }
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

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

    JsonDocument doc2 = JsonDocument::parse(read_file(argc > 1 ? argv[1] : BJSON_EXAMPLE_CONFIG));

    return 0;
}
