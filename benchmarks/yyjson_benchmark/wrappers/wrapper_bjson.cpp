#include "benchmark.h"
#include "sjson/bjson.hpp"
#include <cstring>
#include <string_view>

static void stats_rtv(const bjson::Retriever& rtv, stats_data* data) {
    if (rtv.is_null()) {
        data->num_null++;
    } else if (rtv.is_bool()) {
        if (rtv.as_bool()) data->num_true++;
        else data->num_false++;
    } else if (rtv.is_number()) {
        data->num_number++;
    } else if (rtv.is_string()) {
        data->num_string++;
    } else if (rtv.is_array()) {
        data->num_array++;
        for (bjson::Retriever child : rtv) {
            stats_rtv(child, data);
        }
    } else if (rtv.is_object()) {
        data->num_object++;
        for (auto [key, val] : rtv.members()) {
            (void)key;
            data->num_string++;
            stats_rtv(val, data);
        }
    }
}

extern "C" {

u64 reader_measure_bjson(const char *json, size_t size, int repeat) {
    benchmark_tick_init();

    for (int i = 0; i < repeat; i++) {
        try {
            benchmark_tick_begin();
            auto doc = bjson::JsonDocument::parse(std::string_view(json, size));
            benchmark_tick_end();
        } catch (...) {
            return 0;
        }
    }

    return benchmark_tick_min();
}

u64 stats_measure_bjson(const char *json, size_t size, stats_data *data, int repeat) {
    benchmark_tick_init();

    try {
        auto doc = bjson::JsonDocument::parse(std::string_view(json, size));
        auto root = doc.rtv();
        for (int i = 0; i < repeat; i++) {
            memset(data, 0, sizeof(stats_data));
            benchmark_tick_begin();
            stats_rtv(root, data);
            benchmark_tick_end();
        }
    } catch (...) {
        return 0;
    }

    return benchmark_tick_min();
}

}
