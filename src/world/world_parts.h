// The state of the wave's modules that the World owns beside its own fields: the words of the
// original's DGROUP that the module headers declare. The World holds it through one pointer
// (World::parts), because those headers include world.h. Code reaches each member through its
// module's accessor (shop(w) of purchases.h, contact_words(w) of relations.h, ...); they are all
// defined in world_parts.cpp, the one file that needs this header. Portable, no Win32.
#pragma once

#include "world/ambulance.h"
#include "world/defender_mover.h"
#include "world/law.h"
#include "world/pilot_steer.h"
#include "world/purchases.h"
#include "world/relations.h"
#include "world/viruses.h"

namespace is::world {

// Made with its World and alive as long; never reset or replaced as a whole. No constructor written
// by hand (world.h): make_world_parts makes it zeroed first.
struct WorldParts {
    WorldParts() = default;
    WorldParts(const WorldParts&) = delete;
    WorldParts& operator=(const WorldParts&) = delete;

    // ---- the words of the original
    Shop shop;
    AmbulanceState ambulance{shop};  // two of its words are the shop's, so the shop stands before it
    ContactWords contacts;
    LawWords law;
    SteerGlobals steer;
    VirusState viruses;
    DefenderMoverState defender_mover;
};

}  // namespace is::world
