// The construction and the end of WorldModule (module_win32.h). Win32 only: the host build compiles
// this file empty.
#ifdef _WIN32
#include "world/module_win32.h"

#include "world/gate_exit.h"
#include "world/hooks.h"
#include "world/setup_state_win32.h"
#include "world/wave_end.h"
#include "world/world.h"

namespace is::world {

WorldModule::WorldModule()
    : world(std::make_unique<World>()),
      setup(std::make_unique<SetupState>()),
      wave_end_links(std::make_unique<WaveEndLinks>()),
      gate_host(make_gate_host()),
      wave_end_host(make_wave_end_host()) {}

WorldModule::~WorldModule() = default;

}  // namespace is::world
#endif
