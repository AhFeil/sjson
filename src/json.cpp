#include "sjson/json.hpp"

namespace sjson {

Json Json::parse(std::string_view input) {
    return Json();
}

std::string Json::dump() const {
    return std::string();
}

}
