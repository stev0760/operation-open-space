// Test helper: the ENG_LANG.DLL strings of a race and a duel (work/assets/eng_lang.dll/strings.tsv): the race display,
// the watch's texts, the course page and the two blocks of the debriefing. Portable and header-only.
#pragma once

#include <map>
#include <string>

namespace is::test {

inline std::string race_string(int id) {
    // clang-format off
    static const std::map<int, std::string> kStrings = {
        {318, "DIRECTORY"}, {545, ": "}, {740, "Lazy Loop"}, {741, "SDi Speedway"}, {742, "Grand Prix"}, {797, " AND"},
        {870, "YOU PLAYED FOR"}, {1079, "Off And Running."}, {1080, "I Passed You."}, {1081, "You Passed Me."},
        {1082, "You Are "}, {1083, "I'm "}, {1084, " Ahead Of You"}, {1085, "Trailing You By "},
        {1086, "Awaiting The Start Gun."}, {1087, "Practicing Until Other Racers Finish."},
        {1088, "Leaving The Course."}, {1089, "Racing Around Flag "},
        {1600, "This race course has long straightaways and few turns"},
        {1601, "Since there are few turns, go full out for best results"},
        {1602, "This track is a bit curvy, but also has straightaways where you can go full out"},
        {1603, "Both speed and handling are needed for best results"},
        {1604, "This is a true performance track that tests your handling to the limit"},
        {1605, "Don't be too cocky on this one"}, {1606, " THERE'S SURE NOT MUCH LEFT OF YOU!"},
        {1607, " AND YET YOU'RE IN TERRIBLE SHAPE."}, {1608, " BUT YOU CAME OUT OKAY."},
        {1609, " BUT YOU GOT A FEW BUMPS AND BRUISES."}, {1610, " BUT YOU BARELY SUFFERED A SCRATCH!"},
        {1611, " AND EMERGED IN GREAT SHAPE."}, {1983, "YOU BEAT HIM HANDILY."}, {1984, "YOU KICKED SOME BUTT."},
        {1985, "YOU REALLY OUTCLASSED HIM!"}, {1986, "THEY WERE NO MATCH FOR YOU!"},
        {1987, "YOU TOTALLY DECIMATED HIM!"}, {1988, "THEY NEEDED A LOT MORE HELP!"},
        {1995, "I'M SURPRISED YOU MADE IT OUT!"}, {1996, "IT WAS A GOOD, CLOSE BATTLE."}, {1997, "YOU FOUGHT FOR"},
        {2084, "This is a "}, {2085, " lap race"}, {2086, "Since the race is short, don't hold back"},
        {2087, "You need to be fast, but be careful in the turns"},
        {2088, "It's a long race. Use strategy and finesse to win"}, {2095, "ST"}, {2096, "ND"}, {2097, "RD"},
        {2098, "TH"}, {2146, "DUEL"}, {2194, " LAP RACE - "}, {2195, " PLACE"}, {2196, " LAST LAP"},
        {2197, " LAPS TO GO   "}, {2198, "BEST LAP: "}, {2199, "LAP "}, {2200, "  TIME: "}, {2201, "RACE TIME: "},
        {2202, "FINAL TIME: "}, {2203, "PREPARE TO RACE"}, {2204, "GO"}, {2214, " (YOU)"}, {2239, "RACE TRACK"},
        {2249, " PLACE  "}, {2250, " DID NOT FINISH  "}, {2251, " LAP"}, {2252, " COURSE RECORD ("},
        {2253, " LAP RECORD"}, {2255, "OVERALL"}, {2256, "OLD RECORDS\t350BEST\t425BEST HUMAN"}, {2263, "ANY SHIP! "},
        {2267, "YOU DID NOT FINISH. "}, {2510, "MINUTE"}, {2511, "SECOND"}, {2512, "SHOT"}, {2513, "HIT"},
        {2523, "hazard"}, {3004, "%<SCORE: %l%N%>%N"},
        {3008, "YOU WON THE RACE, %s!  %<THE %s WAS %s BEHIND YOU. %>"},
        {3009, "THE %s WON THE RACE AND FINISHED %s AHEAD OF YOU. "}, {3010, "%? %<%#, %>%#"},
        {3011, ". IF YOU ARE READING THIS, YOU HAVE WON THE DUEL. "},
        {3015, "YOU SET A NEW %d LAP COURSE RECORD FOR %<HUMANS FLYING %>%s"},
        {3016, "YOU %<ALSO %> SET A NEW LAP RECORD FOR %<HUMANS FLYING %>%s"},
        {3018, "%N%NYOU CONNECTED WITH %# FOR %l POINTS OF DAMAGE. YOUR ENEMY HAD %# FOR %l POINTS OF DAMAGE. "},
        {3026, "there are %# on the course. Watch out for %S%< and %S%> "}, {12510, "MINUTES"}, {12511, "SECONDS"},
        {12512, "SHOTS"}, {12513, "HITS"}, {12523, "hazards"},
    };
    // clang-format on
    const auto it = kStrings.find(id);
    return it == kStrings.end() ? std::string() : it->second;
}

}  // namespace is::test
