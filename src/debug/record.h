// The record of a debug run: what was delivered and answered, written down as a script that replays
// the run without its driver. Each line is flushed as it is written, so that the record of a run that
// crashed leads up to the crash. Portable.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "debug/event.h"
#include "debug/script.h"
#include "platform/unique_file.h"

namespace is::debug {

// One event or answer as the line of a script, without its line end, stamped @`at`. parse_script
// gives the same values back.
std::string to_line(const Event& e, std::uint32_t at);
std::string to_line(const Answer& a, std::uint32_t at);
// "driver keys 7" or "driver off".
std::string words_of(const DriverEvent& e);
// The magic and the header's lines, each ended by a line feed.
std::string to_text(const ScriptHeader& header);

class RecordWriter {
public:
    // Opens the file and writes the header; false when it cannot.
    bool open(const std::filesystem::path& path, const ScriptHeader& header);
    bool is_open() const { return static_cast<bool>(file_); }
    // The event was delivered at the tick `now`, or the program asked at it for what the answer gave.
    // A driver's start and stop become notes: the replay needs no driver, but its clock must stop at
    // the same ticks. Nothing more is written after a write that failed, nor after the end line, which
    // no line may follow.
    void event(const Event& e, std::uint32_t now);
    void answer(const Answer& a, std::uint32_t now);
    bool failed() const { return failed_; }

private:
    void write(const std::string& text);
    platform::UniqueFile file_;
    bool failed_ = false;
    bool ended_ = false;  // the end line is written
};

}  // namespace is::debug
