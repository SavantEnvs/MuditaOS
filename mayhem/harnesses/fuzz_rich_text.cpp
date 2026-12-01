// gui::Text::setRichText / addRichText (module-gui/gui/widgets/text/Text.cpp):
//   RichTextParser().parse(text, &format, tokenMap)
// The markup template goes through pugixml and the RichTextParser walker (text/p/br/b/token nodes,
// align/color/font/size/weight attributes, each resolved through gui::Font + FontManager), then the
// token values are substituted. Callers pass remote data as token values, e.g. a Bluetooth peer's
// advertised name: BluetoothAuthenticatePopup / BluetoothInfoPopup `{{"$DEVICE", device.name}}`.
// Input: <template> NUL <$DEVICE value> (no NUL: the whole input is the template, no token).
// Fonts: Mudita's public font set (fontmap.json + dejavu_sans .mpf, the PurePhone community assets),
// loaded once, read-only, by FontManager::init in LLVMFuzzerInitialize as the firmware does at boot.
#include <widgets/text/parsers/RichTextParser.hpp>
#include <widgets/text/core/TextDocument.hpp>
#include <widgets/text/core/TextFormat.hpp>
#include <FontManager.hpp>
#include <RawFont.hpp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifndef MUDITA_ASSETS_DIR
#error "MUDITA_ASSETS_DIR must point at the directory holding fonts/fontmap.json"
#endif

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    if (!gui::FontManager::getInstance().init(MUDITA_ASSETS_DIR)) {
        std::fprintf(stderr, "fuzz_rich_text: FontManager::init(%s) failed\n", MUDITA_ASSETS_DIR);
        std::abort();
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const char *p   = reinterpret_cast<const char *>(data);
    const void *nul = std::memchr(p, '\0', size);
    const size_t tl = nul ? static_cast<const char *>(nul) - p : size;
    std::string tmpl(p, tl);
    gui::text::RichTextParser::TokenMap tokens;
    if (nul) {
        tokens.emplace("$DEVICE", std::string(p + tl + 1, size - tl - 1));
    }
    // gui::Text's default format (Text.cpp: FontManager::getFont(style::window::font::small)).
    gui::TextFormat format(gui::FontManager::getInstance().getFont("small"));
    auto doc = gui::text::RichTextParser().parse(UTF8(tmpl), &format, std::move(tokens));
    if (doc) {
        volatile auto n = doc->getText().length();
        (void)n;
    }
    return 0;
}
