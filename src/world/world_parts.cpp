// The making and the end of the World's parts (world_parts.h), and the accessors the module headers
// declare.
#include "world/world_parts.h"

#include <utility>

#include "base/make_zeroed.h"
#include "world/fuel_balls.h"
#include "world/wave_end.h"

namespace is::world {

void WorldPartsDelete::operator()(WorldParts* p) const noexcept { std::default_delete<WorldParts>{}(p); }

std::unique_ptr<WorldParts, WorldPartsDelete> make_world_parts(World& w) {
    std::unique_ptr<WorldParts, WorldPartsDelete> parts(base::make_zeroed<WorldParts>().release());
    ProgramHosts& hosts = parts->hosts;
    hosts.ambulance = make_ambulance_host(w);
    hosts.callin = make_callin_host(w);
    hosts.cheats = make_cheat_host(w);
    hosts.law = make_law_host(w);
    hosts.lightning = make_lightning_host(w);
    hosts.missiles = make_missile_host(w);
    hosts.shift = make_shift_host(w);
    hosts.tethers = make_tether_host(w);
    hosts.tether_hooks = std::make_unique<TetherLinkHooks>();
    hosts.wildcard = make_wildcard_host(w);
    parts->links.rng = &parts->own_rng;
    return parts;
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

// ---- the calls out: the structs of slots

AmbulanceLinks& ambulance_links(World& w) { return w.parts->links.ambulance; }
CallInLinks& callin_links(World& w) { return w.parts->links.callin; }
CheatLinks& cheat_links(World& w) { return w.parts->links.cheats; }
CommandLinks& command_links(World& w) { return w.parts->links.commands; }
DefenderMoverLinks& defender_mover_links(World& w) { return w.parts->links.defender_mover; }
EffectLinks& effect_links(World& w) { return w.parts->links.effects; }
IconEffectLinks& icon_effect_links(World& w) { return w.parts->links.icon_effects; }
KeyLinks& key_links(World& w) { return w.parts->links.keys; }
const KeyLinks& key_links(const World& w) { return w.parts->links.keys; }
LightningLinks& lightning_links(World& w) { return w.parts->links.lightning; }
MissileLinks& missile_links(World& w) { return w.parts->links.missiles; }
SpriteLinks& sprite_links(World& w) { return w.parts->links.sprites; }
const SpriteLinks& sprite_links(const World& w) { return w.parts->links.sprites; }
void run_entry_step(World& w) {
    if (sprite_links(w).entry_step) sprite_links(w).entry_step();
}
PlayerTickLinks& player_tick_links(World& w) { return w.parts->links.player_tick; }
AttitudeOut& attitude_links(World& w) { return w.parts->links.attitude; }
ShiftLinks& shift_links(World& w) { return w.parts->links.shift; }
TetherLinks& tether_links(World& w) { return w.parts->links.tethers; }
SmallMoverLinks& small_mover_links(World& w) { return w.parts->links.small_movers; }
VirusLinks& virus_links(World& w) { return w.parts->links.viruses; }
VisitLinks& visit_links(World& w) { return w.parts->links.visit; }
WildcardLinks& wildcard_links(World& w) { return w.parts->links.wildcard; }

// ---- the calls out: the slots that stand alone

void set_pool5_tables(World& w, std::function<CollideGlobals*()> f) { w.parts->links.pool5_tables = std::move(f); }
CollideGlobals* pool5_tables(const World& w) {
    const auto& f = w.parts->links.pool5_tables;
    return f ? f() : nullptr;
}

void set_purchase_pass(World& w, PurchasePass f) { w.parts->links.purchase_pass = std::move(f); }
const PurchasePass& purchase_pass_slot(const World& w) { return w.parts->links.purchase_pass; }

void set_target_shown_source(World& w, TargetShownSource f) { w.parts->links.target_shown = std::move(f); }
bool target_shown(const World& w, int pool, int rec) {
    const TargetShownSource& f = w.parts->links.target_shown;
    return f ? target_shown(f(), pool, rec) : false;
}

std::function<void()>& hall_entry_slot(World& w) { return w.parts->links.hall_entry; }
std::function<void(shell::GameState&, int)>& debrief_entry_slot(World& w) { return w.parts->links.debrief_entry; }

void set_weapon_image(World& w, WeaponImageHook hook) { w.parts->links.weapon_image = std::move(hook); }
const WeaponImageHook& weapon_image(const World& w) { return w.parts->links.weapon_image; }

void set_slot_images(World& w, std::function<std::shared_ptr<gfx::Surface>(int)> f) {
    w.parts->links.slot_images = std::move(f);
}
std::shared_ptr<gfx::Surface> slot_image(const World& w, int slot) {
    const auto& f = w.parts->links.slot_images;
    return f ? f(slot) : nullptr;
}
bool slot_images_linked(const World& w) { return static_cast<bool>(w.parts->links.slot_images); }

SystemsHost& systems_host(World& w) {
    return w.parts->links.systems ? *w.parts->links.systems : w.parts->hosts.no_systems;
}
void set_systems_host(World& w, SystemsHost* h) { w.parts->links.systems = h; }

Blitter* wave_blitter(const World& w) { return w.parts->links.blitter; }
void set_wave_blitter(World& w, Blitter* b) { w.parts->links.blitter = b; }

const VisibilityGlobals* last_visibility(const World& w) { return w.parts->links.visibility; }
void set_last_visibility(World& w, const VisibilityGlobals* g) { w.parts->links.visibility = g; }

shell::Rng& world_rng(World& w) { return *w.parts->links.rng; }
void set_world_rng(World& w, shell::Rng& r) { w.parts->links.rng = &r; }

// ---- the calls out: the hosts over the slots

AmbulanceHost& linked_ambulance_host(World& w) { return *w.parts->hosts.ambulance; }
CallInHost& linked_callin_host(World& w) { return *w.parts->hosts.callin; }
CheatHost& linked_cheat_host(World& w) { return *w.parts->hosts.cheats; }
LawHost& program_law_host(World& w) { return *w.parts->hosts.law; }
LightningHost& linked_lightning_host(World& w) { return *w.parts->hosts.lightning; }
MissileHost& linked_missile_host(World& w) { return *w.parts->hosts.missiles; }
ShiftHost& linked_shift_host(World& w) { return *w.parts->hosts.shift; }
TetherHost& linked_tether_host(World& w) { return *w.parts->hosts.tethers; }
TetherLinkHooks& tether_link_hooks(World& w) { return *w.parts->hosts.tether_hooks; }
WildcardHost& linked_wildcard_host(World& w) { return *w.parts->hosts.wildcard; }

// ---- the guards

GuardScratch& guard_scratch(World& w) { return w.parts->scratch; }

}  // namespace is::world

namespace is::briefing {

RelationsSnapshot& relations_snapshot(world::World& w) { return w.parts->relations_at_start; }
const RelationsSnapshot& relations_snapshot(const world::World& w) { return w.parts->relations_at_start; }

}  // namespace is::briefing
