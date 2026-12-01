// A database file restored/synced from Mudita Center, opened the way the firmware opens every DB:
// Database::initialize() (registers the "ecophone" sqlite VFS, sqlite3vfs.cpp), Database(path) (open +
// PRAGMA integrity_check/locking_mode/application_id), then queries and a write through the same VFS.
// Reaches the vendored sqlite3.c and sqlite3vfs.cpp changed by MOS-787 (e6bc56f362).
#include <Database.hpp>
#include <QueryResult.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <string>
#include <unistd.h>
#include <vector>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    // process-wide, once: registers the VFS (no per-input state)
    Database::initialize();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const char *tmpdir = getenv("TMPDIR");
    std::string path   = std::string(tmpdir ? tmpdir : "/tmp") + "/fuzz_db_XXXXXX";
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

    volatile size_t sink = 0;
    try {
        Database db(path.c_str());
        std::vector<std::string> tables;
        if (auto r = db.query("SELECT name FROM sqlite_master WHERE type='table' LIMIT 16;"); r) {
            do {
                if (r->getRowCount() > 0 && r->getFieldCount() > 0)
                    tables.push_back((*r)[0].getString());
            } while (r->nextRow());
        }
        for (const auto &t : tables) {
            if (t.find('"') != std::string::npos)
                continue;
            if (auto r = db.query("SELECT * FROM \"%s\" LIMIT 64;", t.c_str()); r) {
                sink += r->getRowCount();
                do {
                    if (r->getRowCount() == 0)
                        break;
                    for (uint32_t i = 0; i < r->getFieldCount(); ++i)
                        sink += (*r)[i].getString().size();
                } while (r->nextRow());
            }
        }
        // a write: journal + page appends through the ecophone VFS
        sink += db.execute("CREATE TABLE IF NOT EXISTS fuzz_probe(x TEXT);");
        sink += db.execute("INSERT INTO fuzz_probe VALUES('%s');", "probe");
        sink += db.execute("VACUUM;");
    }
    catch (const std::exception &) {
        // DatabaseInitialisationError on files sqlite refuses to open
    }
    unlink(path.c_str());
    unlink((path + "-journal").c_str());
    unlink((path + "-wal").c_str());
    unlink((path + "-shm").c_str());
    (void)sink;
    return 0;
}
