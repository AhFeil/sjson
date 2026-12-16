#include "benchmark.h"
#include "sjson/json.hpp"
#include <cstring>
#include <string_view>

static void stats_json(const sjson::Json& json, stats_data* data) {
    if (json.is_null()) {
        data->num_null++;
    } else if (const auto* b = json.get_if<bool>()) {
        if (*b) data->num_true++;
        else data->num_false++;
    } else if (json.is<int64_t>() || json.is<double>()) {
        data->num_number++;
    } else if (json.is<std::string>()) {
        data->num_string++;
    } else if (const auto* arr = json.get_if<sjson::Json::array_t>()) {
        data->num_array++;
        for (const auto& ele : *arr) {
            stats_json(ele, data);
        }
    } else if (const auto* obj = json.get_if<sjson::Json::object_t>()) {
        data->num_object++;
        for (const auto& [key, val] : *obj) {
            (void)key;
            data->num_string++;
            stats_json(val, data);
        }
    }
}

extern "C" {

u64 reader_measure_sjson(const char *json, size_t size, int repeat) {
    benchmark_tick_init();

    for (int i = 0; i < repeat; i++) {
        try {
            benchmark_tick_begin();
            auto doc = sjson::Json::parse(std::string_view(json, size));
            benchmark_tick_end();
        } catch (...) {
            return 0;
        }
    }

    return benchmark_tick_min();
}

u64 writer_measure_sjson(const char *json, size_t size, size_t *out_size,
                         bool *roundtrip, bool pretty, int repeat) {
    benchmark_tick_init();

    sjson::Json doc;
    try {
        doc = sjson::Json::parse(std::string_view(json, size));
    } catch (...) {
        return 0;
    }

    sjson::SerializeOptions opts;
    opts.indent = pretty ? 4 : -1;

    bool processed = false;
    for (int i = 0; i < repeat; i++) {
        try {
            std::string str;
            benchmark_tick_begin();
            str = doc.dump(opts);
            benchmark_tick_end();
            if (!processed) {
                processed = true;
                *out_size = str.size();
                *roundtrip = (*out_size == size && memcmp(json, str.data(), size) == 0);
            }
        } catch (...) {
            return 0;
        }
    }

    return benchmark_tick_min();
}

u64 stats_measure_sjson(const char *json, size_t size, stats_data *data, int repeat) {
    benchmark_tick_init();

    try {
        auto doc = sjson::Json::parse(std::string_view(json, size));
        for (int i = 0; i < repeat; i++) {
            memset(data, 0, sizeof(stats_data));
            benchmark_tick_begin();
            stats_json(doc, data);
            benchmark_tick_end();
        }
    } catch (...) {
        return 0;
    }

    return benchmark_tick_min();
}

}
