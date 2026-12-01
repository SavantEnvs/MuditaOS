// AT command response-body parsers (module-cellular/at/response.cpp): operator lists (COPS), PIN
// counters (QPINC), network info (CSQ/CREG/QNWINFO/QCFG IMS), and the MMI supplementary-service
// parsers (CLIR/CLIP/CCFC/CLCK/CCWA) that ServiceCellular runs on modem replies.
// Input: byte 0 selects the parser; the rest is the modem's reply, one at::Result line per '\n'.
#include <response.hpp>
#include <Result.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) {
        return -1;
    }
    const uint8_t sel = data[0];
    std::vector<std::string> lines;
    std::string cur;
    for (size_t i = 1; i < size; ++i) {
        if (data[i] == '\n') {
            lines.push_back(cur);
            cur.clear();
        }
        else if (data[i] != '\r') {
            cur.push_back(static_cast<char>(data[i]));
        }
    }
    lines.push_back(cur);
    const std::string first = lines.front();
    at::Result resp(at::Result::Code::OK, lines);
    volatile size_t sink = 0;
    using namespace at::response;

    switch (sel % 16) {
    case 0: {
        std::vector<cops::Operator> ops;
        sink += parseCOPS(resp, ops);
        for (auto &o : ops)
            sink += o.getNameByFormat(cops::NameFormat::Long).size() + o.getNameByFormat(cops::NameFormat::Numeric).size();
        break;
    }
    case 1: {
        cops::CurrentOperatorInfo info;
        sink += parseCOPS(resp, info);
        sink += info.getOperator().has_value();
        break;
    }
    case 2: {
        qpinc::AttemptsCounters c{};
        sink += parseQPINC(resp, c);
        break;
    }
    case 3: {
        int r = 0;
        sink += parseCLCK(resp, r) + r;
        break;
    }
    case 4: {
        std::string s;
        std::uint32_t u = 0;
        sink += parseCSQ(first, s) + parseCSQ(first, u) + s.size() + u;
        break;
    }
    case 5: {
        std::string a = first, b = first, s;
        std::uint32_t u = 0;
        sink += parseCREG(a, u) + parseCREG(b, s) + creg::isRegistered(u);
        break;
    }
    case 6: {
        std::string a = first, s;
        sink += parseQNWINFO(a, s) + s.size();
        std::string c = first;
        sink += qnwinfo::parseOperatorCode(c).size();
        std::string d = first;
        sink += qnwinfo::parseNetworkFrequency(d);
        std::string e = first, f = first;
        sink += qnwinfo::parseNumericBandString(e) + qnwinfo::parseLteBandString(f);
        break;
    }
    case 7: {
        std::pair<qcfg_ims::IMSState, qcfg_ims::VoLTEIMSState> r;
        sink += parseQCFG_IMS(resp, r);
        break;
    }
    case 8: {
        auto r = clir::parse(first);
        sink += r.has_value();
        break;
    }
    case 9: {
        auto r = clip::parse(first);
        sink += r.has_value();
        break;
    }
    case 10: {
        std::vector<ccfc::ParsedCcfc> parsed;
        if (ccfc::parse(lines, parsed)) {
            auto n = ccfc::getNumbers(parsed);
            (void)n;
            sink += ccfc::isAnyActive(parsed);
        }
        break;
    }
    case 11: {
        std::vector<clck::ClckParsed> parsed;
        sink += clck::parseQueryResponse(lines, parsed) + parsed.size();
        break;
    }
    case 12: {
        std::vector<ccwa::CcwaParsed> parsed;
        sink += ccwa::parse(lines, parsed) + parsed.size();
        break;
    }
    case 13: {
        auto t = getTokensForATCommand(resp, first.substr(0, first.find(':') == std::string::npos ? 0 : first.find(':')));
        sink += t ? t->size() : 0;
        break;
    }
    case 14: {
        auto t = getTokensForATResults(resp, first.substr(0, first.find(':') == std::string::npos ? 0 : first.find(':')));
        sink += t ? t->size() : 0;
        break;
    }
    default: { // tokenize() is declared in response.hpp but has no definition upstream
        std::vector<ccfc::ParsedCcfc> parsed;
        sink += ccfc::parse(lines, parsed) + parsed.size();
        break;
    }
    }
    (void)sink;
    return 0;
}
