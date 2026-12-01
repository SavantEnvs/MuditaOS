// SMS-DELIVER / WAP-push / MMS-notification PDU decoder (module-services/service-cellular/Pdu.cpp),
// fed the raw PDU bytes ServiceCellular passes it after hex decoding.
#include <Pdu.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const std::string msg(reinterpret_cast<const char *>(data), size);
    auto n = pdu::parse(msg);
    if (n) {
        volatile size_t sink = n->fromAddress.size() + n->contentLocation.size();
        (void)sink;
    }
    return 0;
}
