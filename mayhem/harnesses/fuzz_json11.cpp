// json11 (third-party/json, in-tree) — the parser for every Mudita Center USB request
// (service-desktop MessageHandler::parseMessage), plus a dump/re-parse round trip.
#include <json11.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

static size_t walk(const json11::Json &j, int depth)
{
    size_t n = 1;
    if (depth > 64)
        return n;
    if (j.is_array()) {
        for (const auto &e : j.array_items())
            n += walk(e, depth + 1);
    }
    else if (j.is_object()) {
        for (const auto &kv : j.object_items())
            n += kv.first.size() + walk(kv.second, depth + 1);
    }
    else if (j.is_string()) {
        n += j.string_value().size();
    }
    return n;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const std::string in(reinterpret_cast<const char *>(data), size);
    std::string err;
    json11::Json j = json11::Json::parse(in, err);
    volatile size_t sink = walk(j, 0);
    if (err.empty()) {
        std::string out = j.dump();
        std::string err2;
        json11::Json k = json11::Json::parse(out, err2);
        sink += walk(k, 0) + (k == j);
    }
    size_t pos = 0;
    auto multi = json11::Json::parse_multi(in, pos, err);
    sink += multi.size() + pos;
    (void)sink;
    return 0;
}
