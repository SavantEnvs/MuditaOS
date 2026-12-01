// Typed AT command result parsers (module-cellular/at/cmd/src): CPBR (SIM phonebook entries), CSQ,
// QCFG usbnet, QNWINFO, QSIMSTAT — each cmd's parseXXX(at::Result) as ServiceCellular calls it on the
// modem reply. (CFUN/QECCNUM/CLCC/CSCA include PhoneNumber.hpp -> libphonenumber+protobuf: not built.)
// Input: byte 0 selects the command, byte 1 the result code (OK / ERROR / CME / ...); the rest is the
// reply, one at::Result line per '\n'.
#include <at/cmd/CPBR.hpp>
#include <at/cmd/CSQ.hpp>
#include <at/cmd/QCFGUsbnet.hpp>
#include <at/cmd/QNWINFO.hpp>
#include <at/cmd/QSIMSTAT.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 2) {
        return -1;
    }
    const uint8_t sel = data[0];
    const auto code   = data[1] % 4 == 0 ? at::Result::Code::OK : static_cast<at::Result::Code>(data[1] % 14);
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 2; i < size; ++i) {
        if (data[i] == '\n') {
            lines.push_back(cur);
            cur.clear();
        }
        else if (data[i] != '\r') {
            cur.push_back(static_cast<char>(data[i]));
        }
    }
    lines.push_back(cur);
    at::Result res(code, lines);
    volatile size_t sink = 0;
    using namespace at::cmd;
    switch (sel % 5) {
    case 0: {
        CPBR c;
        auto r = c.parseCPBR(res);
        sink += static_cast<size_t>(r.code);
        for (const auto &e : r.contacts)
            sink += e.number.size() + e.name.size();
        break;
    }
    case 1: {
        CSQ c;
        auto r = c.parseCSQ(res);
        sink += static_cast<size_t>(r.code);
        break;
    }
    case 2: {
        QCFGUsbnet c;
        auto r = c.parseQCFGUsbnet(res);
        sink += static_cast<size_t>(r.code);
        break;
    }
    case 3: {
        QNWINFO c;
        auto r = c.parseQNWINFO(res);
        sink += static_cast<size_t>(r.code);
        break;
    }
    default: {
        QSIMSTAT c;
        auto r = c.parseQSIMSTAT(res);
        sink += static_cast<size_t>(r.code);
        break;
    }
    }
    (void)sink;
    return 0;
}
