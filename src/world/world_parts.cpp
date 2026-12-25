// The making and the end of the World's parts (world_parts.h), and the accessors the module headers
// declare.
#include "world/world_parts.h"

namespace is::world {

void WorldPartsDelete::operator()(WorldParts* p) const noexcept { std::default_delete<WorldParts>{}(p); }

std::unique_ptr<WorldParts, WorldPartsDelete> make_world_parts(World&) {
    return std::unique_ptr<WorldParts, WorldPartsDelete>(std::make_unique<WorldParts>().release());
}

// ---- the words of the original. A const World gives a const reference: the pointer to the parts
// does not pass constness on by itself.

Shop& shop(World& w) { return w.parts->shop; }
const Shop& shop(const World& w) { return w.parts->shop; }

AmbulanceState& ambulance_state(World& w) { return w.parts->ambulance; }
const AmbulanceState& ambulance_state(const World& w) { return w.parts->ambulance; }

ContactWords& contact_words(World& w) { return w.parts->contacts; }
const ContactWords& contact_words(const World& w) { return w.parts->contacts; }

LawWords& law_words(World& w) { return w.parts->law; }
const LawWords& law_words(const World& w) { return w.parts->law; }

SteerGlobals& steer_state(World& w) { return w.parts->steer; }
const SteerGlobals& steer_state(const World& w) { return w.parts->steer; }

VirusState& virus_state(World& w) { return w.parts->viruses; }
const VirusState& virus_state(const World& w) { return w.parts->viruses; }

DefenderMoverState& defender_mover_state(World& w) { return w.parts->defender_mover; }
const DefenderMoverState& defender_mover_state(const World& w) { return w.parts->defender_mover; }

}  // namespace is::world
