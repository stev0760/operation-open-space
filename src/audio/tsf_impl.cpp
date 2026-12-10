// The one translation unit that holds TinySoundFont's implementation (third_party/tsf, kept as
// upstream ships it). It stands apart from the port's own code so that the checked build
// (IS_SANITIZE, preset host-san) can exempt it alone from the shift check: tsf_region_operator
// shifts a negative generator amount left, which C++17 leaves undefined. [DESIGN]
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define TSF_IMPLEMENTATION
#include "tsf.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
