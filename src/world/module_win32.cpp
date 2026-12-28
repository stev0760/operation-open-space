// The construction and the end of WorldModule (module_win32.h). Win32 only: the host build compiles
// this file empty.
#ifdef _WIN32
#include "world/module_win32.h"

#include "base/make_zeroed.h"
#include "world/flight_hooks.h"
#include "world/flight_runtime_win32.h"
#include "world/gate_exit.h"
#include "world/hooks.h"
#include "world/setup_state_win32.h"
#include "world/wave_end.h"
#include "world/world.h"

namespace is::world {

WorldModule::WorldModule()
    : world(base::make_zeroed<World>()),
      setup(base::make_zeroed<SetupState>()),
      wave_end_links(base::make_zeroed<WaveEndLinks>()),
      gate_host(make_gate_host()),
      wave_end_host(make_wave_end_host()),
      wave_links(base::make_zeroed<WaveLinks>()),
      collide_links(base::make_zeroed<CollideLinks>()),
      pilot_links(base::make_zeroed<PilotLinks>()),
      flight(base::make_zeroed<FlightRuntime>()) {}

WorldModule::~WorldModule() = default;

}  // namespace is::world
#endif
