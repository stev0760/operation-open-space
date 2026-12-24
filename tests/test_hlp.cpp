// Unit tests of the WinHelp reader's helpers (src/formats/hlp); the golden tests against
// `isre hlp` are in test_hlp_markdown.cpp. Expected values come from re/isre/hlp.py.
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "doctest.h"
#include "formats/hlp.h"

using namespace is::fmt;

TEST_CASE("hlp: context hash as re/isre/hlp.py context_hash") {
    CHECK(hlp_context_hash("") == 1u);
    CHECK(hlp_context_hash("a") == 0x11u);
    CHECK(hlp_context_hash("General") == 0x9839fb1cu);
    CHECK(hlp_context_hash("general") == 0x9839fb1cu);  // case-blind
    CHECK(hlp_context_hash("idh_Contents") == 0x68310beeu);
    CHECK(hlp_context_hash("Credits") == 0x252add62u);
    CHECK(hlp_context_hash("Why_Register_Inner_Space") == 0x2b2a120eu);
}

TEST_CASE("hlp: LZ77 and RunLen") {
    const std::vector<std::uint8_t> lz = {0x04, 'a', 'b', 0x01, 0x10};
    const auto out = hlp_lz77_expand(lz.data(), lz.size());
    CHECK(std::string(out.begin(), out.end()) == "ababab");
    CHECK(hlp_lz77_expand(lz.data(), lz.size(), 3).size() == 3);
    const std::vector<std::uint8_t> bad = {0x01, 0x00, 0x00};  // reference before the start
    CHECK_THROWS_AS(hlp_lz77_expand(bad.data(), bad.size()), FormatError);

    const std::vector<std::uint8_t> rl = {0x83, 1, 2, 3, 4, 9};
    CHECK(hlp_runlen_expand(rl.data(), rl.size()) ==
          std::vector<std::uint8_t>{1, 2, 3, 9, 9, 9, 9});
}

TEST_CASE("hlp: a file that is not WinHelp throws") {
    CHECK_THROWS_AS(HlpFile(std::vector<std::uint8_t>(8, 0)), FormatError);
    std::vector<std::uint8_t> b(64, 0);
    b[0] = 0x3F, b[1] = 0x5F, b[2] = 0x03, b[3] = 0x00;  // magic, directory at 0
    b[4] = 0xF0;                                         // directory far outside the file
    CHECK_THROWS_AS(HlpFile(std::move(b)), FormatError);
}

TEST_CASE("hlp: picture to BMP") {
    HlpPicture p;
    p.ptype = 6;
    p.width = 2;
    p.height = 2;
    p.bit_count = 1;
    p.bits = {0x80, 0, 0, 0, 0x40, 0, 0, 0};
    auto bmp = p.to_bmp();
    REQUIRE(bmp.size() == 14 + 40 + 8 + 8);
    CHECK(bmp[0] == 'B');
    CHECK(bmp[10] == 62);  // pixel data offset: headers + the default 1 bpp palette
    CHECK(bmp[14 + 40 + 4] == 0xff);  // second palette entry white

    // A DDB is stored top-down with 16-bit rows; the BMP flips it and pads to 32 bits.
    p.ptype = 5;
    p.bits = {0x80, 0, 0x40, 0};
    bmp = p.to_bmp();
    REQUIRE(bmp.size() == 14 + 40 + 8 + 8);
    CHECK(bmp[62] == 0x40);  // bottom row first
    CHECK(bmp[66] == 0x80);

    p.ptype = 8;  // metafile
    CHECK(p.to_bmp().empty());
}

namespace {

// A display record of one paragraph: TopicSize (a compressed long, here 2 bytes), TopicLength
// (a compressed short, 1 byte), the paragraph's 4 skipped bytes and an empty flag word, then
// the commands. re/tests/test_hlp.py builds the same record.
std::vector<std::uint8_t> display_record(std::initializer_list<std::uint8_t> commands) {
    std::vector<std::uint8_t> r = {0x00, 0x80, 0x00, 0, 0, 0, 0, 0, 0};
    r.insert(r.end(), commands);
    return r;
}

}  // namespace

TEST_CASE("hlp: a display record's macro hotspot") {
    // 0xC8 with a stored length of 2 ("A" and its NUL), the text "go" inside the hotspot, the
    // hotspot's end, the paragraph's end
    const auto ld1 = display_record({0xC8, 2, 0, 'A', 0, 0x89, 0x82, 0xFF});
    const std::vector<std::uint8_t> ld2 = {0, 'g', 'o', 0};
    HlpTopic topic;
    std::vector<std::string> errors;
    hlp_read_display(topic, 0x20, ld1, ld2, false, errors);
    CHECK(errors.empty());
    REQUIRE(topic.link_table.size() == 1);
    CHECK(topic.link_table[0].kind == HlpLinkKind::kMacro);
    CHECK(topic.link_table[0].target == "A");
    const auto paragraphs = topic.paragraphs();
    REQUIRE(paragraphs.size() == 1);
    REQUIRE(paragraphs[0]->runs.size() == 1);
    CHECK(paragraphs[0]->runs[0].text == "go");
    CHECK(paragraphs[0]->runs[0].link == 0);
}

TEST_CASE("hlp: a command whose stored length does not advance is damage, not a loop") {
    // Each of these would read its own command again for ever: a macro and an external jump
    // with a stored length of -3, a picture with a stored size of -4, and a macro whose length
    // of -8 leads back to an earlier command [DESIGN]
    const std::vector<std::vector<std::uint8_t>> damaged = {
        display_record({0xC8, 0xFD, 0xFF, 'A', 0, 0x89, 0xFF}),
        display_record({0xEA, 0xFD, 0xFF, 0, 1, 2, 3, 4, 0x89, 0xFF}),
        display_record({0x86, 9, 0xF8, 0x7F, 0x89, 0xFF}),
        display_record({0x89, 0x89, 0x89, 0x89, 0x89, 0x89, 0xC8, 0xF8, 0xFF, 'A', 0, 0xFF}),
    };
    for (const auto& ld1 : damaged) {
        HlpTopic topic;
        std::vector<std::string> errors;
        CHECK_THROWS_AS(hlp_read_display(topic, 0x20, ld1, {}, false, errors), FormatError);
        CHECK(topic.link_table.size() <= 1);  // the command ran once
    }
    HlpTopic topic;
    std::vector<std::string> errors;
    CHECK_THROWS_WITH(hlp_read_display(topic, 0x20, damaged[3], {}, false, errors),
                      "HLP: formatting command 0xc8 at 15 does not advance");
}

TEST_CASE("hlp: an error names its command as the reference does") {
    HlpTopic topic;
    std::vector<std::string> errors;
    CHECK_THROWS_WITH(hlp_read_display(topic, 0x20, display_record({0x55, 0xFF}), {}, false, errors),
                      "HLP: unknown formatting command 0x55 at 9");
    // a picture of a type the reader does not know is listed, and the record still reads
    hlp_read_display(topic, 0x20, display_record({0x86, 9, 0x00, 0x80, 0xFF}), {}, false, errors);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0] == "topic 0: unknown picture type 0x9");
}
