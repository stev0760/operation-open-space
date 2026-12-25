// What src/world keeps for the program's whole run: the World and what its hooks (hooks.cpp,
// flight_hooks.cpp) need beside it. App holds one WorldModule (app.h). Win32 only.
#pragma once

#ifdef _WIN32
#include <memory>

namespace is::world {

class World;
class GateExitHost;
class WaveEndHost;
struct WaveEndLinks;
struct SetupState;
struct WaveLinks;
struct CollideLinks;
struct PilotLinks;
struct FlightRuntime;

// Made by App::make_parts() and alive to the program's end; no member is ever empty, reset or
// replaced. It holds pointers only, so its constructor can leave no value unset. What they point to
// has no constructor written by hand: only then does std::make_unique<T>() zero the object before
// its initialisers run, as a static object is.
struct WorldModule {
    WorldModule();
    ~WorldModule();

    std::unique_ptr<World> world;                  // current() (hooks.h)
    std::unique_ptr<SetupState> setup;             // setup_state_win32.h
    std::unique_ptr<WaveEndLinks> wave_end_links;  // wave_end_links() (hooks.h)
    std::unique_ptr<GateExitHost> gate_host;       // the program's hosts of the gate exit and the
    std::unique_ptr<WaveEndHost> wave_end_host;    // wave end
    std::unique_ptr<WaveLinks> wave_links;         // wave_links() (flight_hooks.h)
    std::unique_ptr<CollideLinks> collide_links;   // collide_links()
    std::unique_ptr<PilotLinks> pilot_links;       // pilot_links()
    std::unique_ptr<FlightRuntime> flight;         // rt() (flight_runtime_win32.h)
};

// The two hosts, made beside their classes (hooks.cpp).
std::unique_ptr<GateExitHost> make_gate_host();
std::unique_ptr<WaveEndHost> make_wave_end_host();

}  // namespace is::world
#endif
