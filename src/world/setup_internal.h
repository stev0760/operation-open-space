// What the files of the wave set-up share (setup.h; setup.cpp, setup_generate.cpp,
// setup_templates.cpp, setup_icons.cpp, setup_place.cpp). Included by these files only.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "world/setup.h"
#include "world/world.h"

namespace is::world {

using std::int16_t;
using std::int32_t;

void log_setup(SetupHost& h, const std::string& s);      // setup.cpp
std::uint32_t setup_now(SetupHost& h);                   // setup.cpp
int16_t scaled_side(const World& w, int c);              // setup_templates.cpp
ObjectRecord& pool_object(World& w, int pool, int i);    // setup.cpp
const HazardClass& hazard_class(const World& w, int c);  // setup_generate.cpp

// The current directory record with the accessors the set-up uses.
struct DirView {
    DirRecord& r;
    std::array<std::uint8_t, kDirRecordSize>& b;
    explicit DirView(DirRecord& rec) : r(rec), b(rec.b) {}
    std::int8_t s8(int off) const { return r.sbyte(static_cast<std::size_t>(off)); }
    int16_t w(int off) const { return r.word(static_cast<std::size_t>(off)); }
    void set_w(int off, int16_t v) { r.set_word(static_cast<std::size_t>(off), v); }
    std::uint8_t& at(int off) { return b[static_cast<std::size_t>(off)]; }
};
DirView directory_view(World& w);  // setup.cpp

}  // namespace is::world
