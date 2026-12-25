// The program's saved game (save_game_win32.cpp): the Win32 host over LocalPath, INSPACE.INI and
// the main window, and the program's state (dialogs::session(), app::g, world::current(),
// app::g.nav->records(), world::flight_globals()). Win32 only.
#pragma once

#ifdef _WIN32
namespace is::dialogs {
// seg6:0x885c(named, kind); `player` is DGROUP:0x95bc.
int program_save(int named, int kind, int player);
// seg6:0x99b6 then seg6:0x885c(1, 0) (the save step's arguments 1 to 3).
int program_roster_save(int player);
// seg6:0x930a after its callers' trial test (intro::GameStart::restore).
int program_restore(int player);
// LASTGAME at the wave end: seg9:0x31f0's seg6:0x885c(0, 0) (wave_end.cpp:52's hook; the
// world's WaveEndLinks needs a save_lastgame slot that calls this, the fixer's request).
void program_save_lastgame();
// The directory records' sync at Navigation's open and at Enter (save::sync_to_nav,
// save::sync_from_nav on the program's World and app::g.nav->records()).
void sync_records_to_nav();
void sync_records_from_nav();
// A new game (New Game OK): the granularity back to 32 (ADR 0014 decision 1).
void save_new_game();
// briefing::high_score_links() bound to the score list, the .ded save and the table.
void install_high_scores();
}  // namespace is::dialogs
#endif
