// UTF8 string class and UCS2 conversions (module-utils/unicode), used for all SMS/contact/GUI text.
#include <utf8/UTF8.hpp>
#include <ucs2/UCS2.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) {
        return -1;
    }
    const uint32_t a = data[0] | (data[1] << 8);
    const uint32_t b = data[2] | (data[3] << 8);
    const std::string raw(reinterpret_cast<const char *>(data + 4), size - 4);
    volatile uint64_t sink = 0;

    UTF8 u(raw);
    const uint32_t len = u.length();
    sink += len + u.used();
    for (uint32_t i = 0; i < len; ++i) {
        sink += u[i];
    }
    UTF8 sub = u.substr(a % (len + 1), b % (len + 1));
    sink += sub.length();
    sink += u.find("a", a % (len + 1));
    sink += u.findLast("a", b % (len + 1));
    UTF8 copy(u);
    copy.insert("\xc4\x85", a % (len + 2));
    copy.insertCode(b, a % (len + 2));
    copy.removeChar(b % (len + 2), a % 4);
    UTF8 tail = copy.split(b % (copy.length() + 1));
    sink += tail.length() + copy.length();
    UTF8 lines(raw);
    sink += lines.getLine().length();
    uint32_t clen = 0;
    sink += UTF8::decode(raw.c_str(), clen) + clen;

    // UCS2 from a hex string (as SMS bodies arrive) and from UTF8
    UCS2 hex(raw);
    sink += hex.toUTF8().length();
    UCS2 fromUtf(u);
    sink += fromUtf.str().size();
    (void)sink;
    return 0;
}
