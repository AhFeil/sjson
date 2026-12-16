#include "sjson/bjson.hpp"
#include "sjson/json.hpp"
#ifdef MEMORY_BENCH_HAS_YYJSON
#include "yyjson.h"
#endif
#ifdef MEMORY_BENCH_HAS_RAPIDJSON
#include "rapidjson/document.h"
#endif
#include <sys/resource.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

static long max_rss_kb() {
    struct rusage ru {};
    if (getrusage(RUSAGE_SELF, &ru) != 0) return -1;
    return ru.ru_maxrss;
}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s <sjson|bjson|yyjson|rapidjson> <json-file>\n", argv[0]);
        return 2;
    }
    std::string lib = argv[1];
    std::string path = argv[2];

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        std::fprintf(stderr, "cannot open file: %s\n", path.c_str());
        return 1;
    }
    std::string data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    std::string_view input(data);

    long before = max_rss_kb();
    long peak = before;
    bool ok = true;

    try {
        if (lib == "sjson") {
            auto doc = sjson::Json::parse(input);
            peak = max_rss_kb();
        } else if (lib == "bjson") {
            auto doc = bjson::JsonDocument::parse(input);
            auto rtv = doc.rtv();
            (void)rtv;
            peak = max_rss_kb();
        }
#ifdef MEMORY_BENCH_HAS_YYJSON
        else if (lib == "yyjson") {
            yyjson_doc* doc = yyjson_read(input.data(), input.size(), YYJSON_READ_NOFLAG);
            if (!doc) throw std::runtime_error("parse failed");
            peak = max_rss_kb();
            yyjson_doc_free(doc);
        }
#endif
#ifdef MEMORY_BENCH_HAS_RAPIDJSON
        else if (lib == "rapidjson") {
            rapidjson::Document doc;
            doc.Parse<rapidjson::kParseValidateEncodingFlag |
                      rapidjson::kParseFullPrecisionFlag>(input.data(), input.size());
            if (doc.HasParseError()) throw std::runtime_error("parse failed");
            peak = max_rss_kb();
        }
#endif
        else {
            std::fprintf(stderr, "unknown library: %s\n", lib.c_str());
            return 2;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "parse failed (%s): %s\n", lib.c_str(), e.what());
        ok = false;
    }

    if (!ok) return 1;
    long delta = peak > before ? peak - before : 0;
    std::printf("%s\t%s\t%zu\t%ld\n", lib.c_str(), path.c_str(), data.size(), delta);
    return 0;
}
