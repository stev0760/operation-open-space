// The music backends behind one interface (ADR 0011 decision 3). The track tables, sections,
// control codes and notify handling sit above this interface; a backend only opens, seeks,
// plays, pauses and closes one MIDI file.
#pragma once

#include <filesystem>
#include <memory>
#include <string>

namespace is {
class DialogDoor;
}

namespace is::audio::music {

struct Backend {
    virtual ~Backend();
    virtual bool open(const std::filesystem::path& midi) = 0;
    virtual bool seek_ms(unsigned ms, bool wait) = 0;
    virtual bool play_to_ms(unsigned ms) = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual void close() = 0;
    virtual void set_volume(int percent) = 0;
};

struct MciSeam;  // music_tracks.h

// The MCI sequencer backend (music_mci_win32.cpp); hwnd_notify receives MM_MCINOTIFY.
// `dialogs` shows the Midi Mapper question and outlives the backend. `question` is its text,
// string 2219 "Midi Mapper is not available. Continue?" (cp1252), from the language module's
// string table [BYTES ENG_LANG.DLL STRING 139] id 2219. `seam` is for the tests.
std::unique_ptr<Backend> make_mci(void* hwnd_notify, DialogDoor& dialogs, std::string question = "",
                                  const MciSeam* seam = nullptr);

}  // namespace is::audio::music
