// The byte-string rules of base/text.h.
#include <string>

#include "base/text.h"
#include "doctest.h"

using is::case_rule;

TEST_CASE("base text: seg11:0x3fd4's modes on names and activity texts") {
    CHECK(case_rule("Heart of Gold", 0) == "heart of gold");
    CHECK(case_rule("Heart of Gold", 1) == "HEART OF GOLD");
    CHECK(case_rule("HEART OF GOLD", 2) == "Heart Of Gold");
    CHECK(case_rule("fuzzy 19", 2) == "Fuzzy 19");
    // The character after '(' keeps its case; " I " keeps the I.
    CHECK(case_rule("ICON 1 (bRAVO.EXE)", 2) == "Icon 1 (bravo.exe)");
    CHECK(case_rule("so I said", 0) == "so i said");
    CHECK(case_rule("SO I SAID", 3) == "So I said");
    // Mode 3: upper after '.', '!' and the spaces that follow.
    CHECK(case_rule("one. two! three", 3) == "One. Two! Three");
    // Mode 1 skips the character after '(' too (the Hall's charge text, review L3).
    CHECK(case_rule("officer 2771 (interceptor)", 1) == "OFFICER 2771 (iNTERCEPTOR)");
}

TEST_CASE("base text: seg11:0x3fd4's modes and the bytes they leave alone") {
    CHECK(case_rule("Limited Inner Space", 0) == "limited inner space");
    CHECK(case_rule("Inner Space", 0) == "inner space");
    CHECK(case_rule("A (Big) Deal", 0) == "a (Big) deal");  // the character after '(' stays
    CHECK(case_rule("ABC \xC9T\xC9", 0) == "abc \xC9t\xC9");  // signed compare: bytes >= 0x80 stay
    CHECK(case_rule("abc def", 1) == "ABC DEF");
    CHECK(case_rule("abc def", 2) == "Abc Def");
    CHECK(case_rule("one. two! three", 3) == "One. Two! Three");
}

TEST_CASE("base text: seg11:0x3fd4's ends: the empty text, a last '(' and \" I \" near the end") {
    for (int mode = 0; mode <= 3; ++mode) CHECK(case_rule("", mode).empty());
    CHECK(case_rule("AB (", 0) == "ab (");
    CHECK(case_rule("end.  ", 3) == "End.  ");
    CHECK(case_rule("GO I AM", 2) == "Go I Am");
    CHECK(case_rule("GO I A", 3) == "Go I a");  // the space stands before the last three characters
    CHECK(case_rule("GO I ", 3) == "Go i ");    // here it does not
    CHECK(case_rule("one\r\ntwo\n  three", 3) == "One\r\nTwo\n  Three");
}
