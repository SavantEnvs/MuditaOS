// SMSParser.cpp keeps its parse state (the multi-part concatenatedMessage map, the last message and
// sender number) in file-static variables of an anonymous namespace, which nothing outside the file
// can reach. Compile upstream's SMSParser.cpp as part of this translation unit (instead of linking
// it separately) so the harness can reset that state before every input: each input's result then
// depends only on that input, and the map cannot grow across inputs. No upstream file is changed.
#include "module-services/service-cellular/SMSParser.cpp"

void fuzz_reset_sms()
{
    SMSParser::concatenatedMessage.clear();
    SMSParser::message.clear();
    SMSParser::number = UTF8();
}
