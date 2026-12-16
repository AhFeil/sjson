#include "sjson/bjson.hpp"
#include "parser.hpp"
#include "scanner.hpp"
#include "sjson/bjson_inner.hpp"
#include "sjson/json.hpp"
#include <cassert>
#include <iostream>
#include <string>

using namespace std;

namespace bjson {

JsonDocument JsonDocument::parse(std::string_view input) {
    JsonDocument jd{};
    JsonScanner scanner(input);
    auto stats = scanner.get();
    auto layout = stats.cal_layout();
    if (!jd.m_arena.allocate(layout.length)) {
        throw std::bad_alloc();
    }
    Parser parser(input, jd.m_arena, layout, stats);
    parser.construct();
    cout << stats << endl;
    assert(stats.check_consumed());
    jd.m_root = layout.root;
    return jd;
}

std::string JsonDocument::dump(const sjson::SerializeOptions& option) const {
    return "";
}

} // namespace bjson
