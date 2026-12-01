// Update/backup package (tar) reading via utils tar::iterator + microtar
// (module-utils/tar). Mirrors tar::unpack, but reads entry data into memory instead of
// creating files, so no input can write outside the scratch file.
#include <tar/tar.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <unistd.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const char *tmpdir = getenv("TMPDIR");
    std::string path   = std::string(tmpdir ? tmpdir : "/tmp") + "/fuzz_tar_XXXXXX";
    int fd             = mkstemp(path.data());
    if (fd < 0) {
        return 0;
    }
    size_t off = 0;
    while (off < size) {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0)
            break;
        off += static_cast<size_t>(w);
    }
    close(fd);

    constexpr std::size_t chunkSize = 256 * 1024;
    auto buf                        = std::make_unique<std::uint8_t[]>(chunkSize);
    volatile size_t sink            = 0;
    try {
        for (const auto &entry : tar::iterator(path)) {
            sink += entry.name().string().size();
            if (entry.is_directory()) {
                sink += 1;
            }
            else if (entry.is_file()) {
                auto bytesLeft = static_cast<std::size_t>(entry.size());
                while (bytesLeft > 0) {
                    const auto n = std::min(bytesLeft, chunkSize);
                    entry.read(buf.get(), n);
                    sink += buf[0];
                    bytesLeft -= n;
                }
            }
        }
    }
    catch (const std::exception &) {
        // tar::iterator/entry report malformed archives by throwing filesystem_error
    }
    unlink(path.c_str());
    (void)sink;
    return 0;
}
