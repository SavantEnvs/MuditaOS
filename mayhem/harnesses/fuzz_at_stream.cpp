// AT response stream parser (module-cellular/modem/ATStream.cpp): the modem's reply bytes arrive in
// DMA chunks and are fed to ATStream::write until isReady(); getResult() yields the at::Result
// (lines + OK/ERROR/+CME/+CMS code) every command handler then parses — as ATParser/DLCChannel do.
// Input: byte 0 = expected response line count (rxCount, 0 = until final status), byte 1 = chunk size.
#include <ATStream.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 2) {
        return -1;
    }
    const size_t rxCount = data[0] % 8;
    const size_t chunk   = (data[1] % 64) + 1;
    at::ATStream stream(rxCount);
    volatile size_t sink = 0;
    for (size_t off = 2; off < size; off += chunk) {
        const size_t n = (size - off < chunk) ? size - off : chunk;
        stream.write(std::string(reinterpret_cast<const char *>(data + off), n));
        if (stream.isReady()) {
            at::Result r = stream.getResult();
            sink += static_cast<size_t>(r.code) + r.response.size();
            for (const auto &l : r.response)
                sink += l.size();
            stream.reset();
        }
    }
    (void)sink;
    return 0;
}
