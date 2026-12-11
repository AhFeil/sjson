#include "sjson/exception.hpp"
#include "sjson/json.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace sjson;

namespace {

std::string read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open " + path);
    }
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

void print_header(const std::string& title) {
    std::cout << "===== " << title << " =====\n";
}

// 在内存中构造一个用户对象，读取字段并输出
void demo_in_memory() {
    print_header("in-memory json");

    Json user = {
        {"name", "Alice"},
        {"age", 25},
        {"active", true},
        {"hobbies", {"C++", "Python"}},
    };

    const auto& fields = user.get<Json::object_t>();
    std::cout << "name: " << fields.at("name").get<std::string>() << '\n';
    std::cout << "age: " << fields.at("age").get<int>() << '\n';
    std::cout << "active: " << (fields.at("active").get<bool>() ? "yes" : "no") << '\n';

    std::cout << "hobbies:";
    for (const Json& hobby : fields.at("hobbies").get<Json::array_t>()) {
        std::cout << ' ' << hobby.get<std::string>();
    }
    std::cout << "\n\n";

    SerializeOptions pretty;
    pretty.indent = 2;
    std::cout << user.dump(pretty) << "\n\n";
}

// 从 JSON 文件读取配置，修改后序列化，并做一次往返校验
void demo_json_file(const std::string& path) {
    print_header("json file: " + path);

    Json config = Json::parse(read_file(path));
    auto& fields = config.get<Json::object_t>();

    std::cout << "service: " << fields.at("service").get<std::string>() << '\n';
    std::cout << "version: " << fields.at("version").get<std::string>() << '\n';
    std::cout << "port: " << fields.at("port").get<int>() << '\n';
    std::cout << "greeting: " << fields.at("greeting").get<std::string>() << '\n';

    const auto& limits = fields.at("limits").get<Json::object_t>();
    std::cout << "max connections: " << limits.at("max_connections").get<int>() << '\n';
    std::cout << "timeout seconds: " << limits.at("timeout_seconds").get<int>() << '\n';
    std::cout << '\n';

    // 模拟运行期修改配置
    fields["port"] = 9090;
    fields["debug"] = true;
    fields.at("features").get<Json::array_t>().emplace_back("encryption");

    SerializeOptions pretty;
    pretty.indent = 2;
    std::cout << "updated config:\n" << config.dump(pretty) << "\n\n";

    // 非 ASCII 字符转义输出
    SerializeOptions ascii;
    ascii.ensure_ascii = true;
    std::cout << "ascii escaped: " << config.dump(ascii) << "\n\n";

    // 往返校验：序列化后再解析应得到相同的数据
    const std::string compact = config.dump(SerializeOptions{});
    const Json reparsed = Json::parse(compact);
    if (reparsed != config) {
        throw std::runtime_error("round-trip mismatch");
    }
    std::cout << "round-trip: ok\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        demo_in_memory();
        demo_json_file(argc > 1 ? argv[1] : SJSON_EXAMPLE_CONFIG);
    } catch (const SJsonParseError& error) {
        std::cerr << "parse error: " << error.what() << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
