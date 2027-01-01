// What the files of the debriefing's page share (debriefing.h): the writer of its lines, and the blocks that end the page
// of a race and of a duel. Inside src/briefing only. Portable.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "briefing/lang_format.h"

namespace is::briefing {

struct DebriefInputs;

// What the lines are written with: the strings, the formatter seg10:0xa332 and rand().
struct PageText {
    const LangLookup& lang;
    int phase = 0;
    const std::function<int()>& rand;

    // seg9:0x95ba(id): LoadString(id) appended to the page [BYTES seg9:0x95ba].
    std::string load(int id) const { return lang ? lang(id) : std::string(); }
    // seg10:0xa332(page, id, 0, ...), which appends [BYTES seg10:0xa37b-0xa38a].
    std::string format(int id, const std::vector<FArg>& a) const {
        std::string s;
        lang_format_into(s, id, 0, a, lang, phase, rand);
        return s;
    }
};

// seg9:0x71d3-0x7db5, the page of a race behind the directory and the score (debriefing_race.cpp).
std::string race_block(const DebriefInputs& in, const PageText& t);
// seg9:0x7e17-0x7fa0, the page of a duel behind the time it took (debriefing_race.cpp).
std::string duel_block(const DebriefInputs& in, const PageText& t);

}  // namespace is::briefing
