// Incoming SMS handling, as in ServiceCellular::receiveSMS (module-services/service-cellular):
// +QCMGR response lines -> SMSParser::parse -> hexToBytes -> pdu::parse -> UCS2 -> UTF8.
#include <SMSParser.hpp>
#include <Pdu.hpp>
#include <Utils.hpp>
#include <ucs2/UCS2.hpp>
#include <utf8/UTF8.hpp>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

// mayhem/harnesses/sms_parser_tu.cpp: clears SMSParser's file-static state (multi-part map, message, number).
void fuzz_reset_sms();

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz_reset_sms();
    // at::Result::response: one string per modem line (the final OK/ERROR status is consumed
    // by the AT parser into Result::code, so it is not part of the lines).
    std::vector<std::string> response;
    std::string cur;
    for (size_t i = 0; i < size; ++i) {
        if (data[i] == '\n') {
            response.push_back(cur);
            cur.clear();
        }
        else if (data[i] != '\r') {
            cur.push_back(static_cast<char>(data[i]));
        }
    }
    response.push_back(cur);
    if (response.size() < 3) {
        return -1; // ServiceCellular::receiveSMS rejects responses with fewer than 3 lines
    }
    const size_t received = response.size();
    response.emplace_back("OK"); // status line the modem sends after the message
    for (size_t i = 0; i < received; i++) {
        if (SMSParser::parse(&response[i])) {
            UTF8 decodedMessage;
            UTF8 smsNumber         = SMSParser::getNumber();
            std::string smsMessage = SMSParser::getMessage();
            std::string decodedStr;
            try {
                decodedStr = utils::hexToBytes<std::string>(smsMessage);
            }
            catch (const std::exception &) {
                break;
            }
            const auto mms = pdu::parse(decodedStr);
            if (mms) {
                decodedMessage = UTF8("[MMS]");
                smsNumber      = UTF8(mms->fromAddress);
            }
            if (decodedMessage.empty()) {
                decodedMessage = UCS2(smsMessage).toUTF8();
            }
            volatile size_t sink = decodedMessage.length() + smsNumber.length() + SMSParser::getTime();
            (void)sink;
        }
    }
    return 0;
}
