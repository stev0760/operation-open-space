// platform/text_win32.h against the portable cp1252 table of formats/bytes.h.
#ifdef _WIN32
#include "platform/text_win32.h"

#include <string>

#include "doctest.h"
#include "formats/bytes.h"

using namespace is;

TEST_CASE("platform text: widen equals fmt::cp1252_to_utf16 for every byte, narrow turns it back") {
    std::string all;
    for (int i = 0; i < 256; ++i) all.push_back(static_cast<char>(i));
    const std::u16string u = fmt::cp1252_to_utf16(all);
    const std::wstring w = platform::widen(all);
    CHECK(w == std::wstring(u.begin(), u.end()));
    CHECK(platform::narrow(w) == all);
    CHECK(platform::widen("").empty());
    CHECK(platform::narrow(L"").empty());
}

TEST_CASE("platform text: utf8_from_wide equals fmt::utf8_from_utf16 for every unit and a surrogate pair") {
    int differ = 0;
    for (int c = 1; c < 0x10000; ++c) {
        const std::wstring w{L'a', static_cast<wchar_t>(c), L'b'};
        differ += platform::utf8_from_wide(w) != fmt::utf8_from_utf16(std::u16string(w.begin(), w.end())) ? 1 : 0;
    }
    CHECK(differ == 0);
    CHECK(platform::utf8_from_wide(L"\xD83D\xDE80") == "\xF0\x9F\x9A\x80");
    CHECK(platform::utf8_from_wide(L"").empty());
}
#endif
