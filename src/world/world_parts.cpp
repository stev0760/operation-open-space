// The making and the end of the World's parts (world_parts.h), and the accessors the module headers
// declare.
#include "world/world_parts.h"

#include "world/input.h"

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

DefenderTable& defender_table(World& w) { return w.parts->defenders; }
const DefenderTable& defender_table(const World& w) { return w.parts->defenders; }

CheatState& cheat_state(World& w) { return w.parts->cheats; }
const CheatState& cheat_state(const World& w) { return w.parts->cheats; }

CommandWords& command_words(World& w) { return w.parts->commands; }
const CommandWords& command_words(const World& w) { return w.parts->commands; }

MissileState& missile_state(World& w) { return w.parts->missiles; }
const MissileState& missile_state(const World& w) { return w.parts->missiles; }

BoltState& bolt_state(World& w) { return w.parts->bolt; }
const BoltState& bolt_state(const World& w) { return w.parts->bolt; }

EffectState& effect_state(World& w) { return w.parts->effects; }
const EffectState& effect_state(const World& w) { return w.parts->effects; }

ShotState& shot_state(World& w) { return w.parts->shots; }
const ShotState& shot_state(const World& w) { return w.parts->shots; }

TetherState& tether_state(World& w) { return w.parts->tethers; }
const TetherState& tether_state(const World& w) { return w.parts->tethers; }

PlayerTickState& player_tick_state(World& w) { return w.parts->player_tick; }
const PlayerTickState& player_tick_state(const World& w) { return w.parts->player_tick; }

RosterWords& roster_words(World& w) { return w.parts->roster; }
const RosterWords& roster_words(const World& w) { return w.parts->roster; }

RosterSide& roster_side(World& w) { return w.parts->roster_side; }
const RosterSide& roster_side(const World& w) { return w.parts->roster_side; }

ShiftWords& shift_words(World& w) { return w.parts->shift; }
const ShiftWords& shift_words(const World& w) { return w.parts->shift; }

std::int16_t& shield_direction(World& w) { return w.parts->shield_direction; }
const std::int16_t& shield_direction(const World& w) { return w.parts->shield_direction; }

SizeSession& size_session(World& w) { return w.parts->size_session; }
const SizeSession& size_session(const World& w) { return w.parts->size_session; }

VisitState& visit_state(World& w) { return w.parts->visit; }
const VisitState& visit_state(const World& w) { return w.parts->visit; }

DesignStore& design_store(World& w) { return w.parts->designs; }
const DesignStore& design_store(const World& w) { return w.parts->designs; }

// ---- the drawing state

WaveGraphics& wave_graphics(World& w) { return w.parts->wave_graphics; }
const WaveGraphics& wave_graphics(const World& w) { return w.parts->wave_graphics; }

PlanQueue& icon_plans(World& w) { return w.parts->icon_plans; }
const PlanQueue& icon_plans(const World& w) { return w.parts->icon_plans; }

ShipSheets& ship_sheets(World& w) { return w.parts->sheets.copies; }
const ShipSheets& ship_sheets(const World& w) { return w.parts->sheets.copies; }

FlameStrip& flame_strip(World& w) { return w.parts->sheets.flames; }
const FlameStrip& flame_strip(const World& w) { return w.parts->sheets.flames; }

ShipSlotCache& ship_slot_cache(World& w) { return w.parts->sheets.slots; }
const ShipSlotCache& ship_slot_cache(const World& w) { return w.parts->sheets.slots; }

DesignSources& design_sources(World& w) { return w.parts->sheets.sources; }
const DesignSources& design_sources(const World& w) { return w.parts->sheets.sources; }

}  // namespace is::world

namespace is::briefing {

RelationsSnapshot& relations_snapshot(world::World& w) { return w.parts->relations_at_start; }
const RelationsSnapshot& relations_snapshot(const world::World& w) { return w.parts->relations_at_start; }

}  // namespace is::briefing
