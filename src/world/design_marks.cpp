#include "world/design_marks.h"

#include <algorithm>

#include "base/arith16.h"
#include "formats/ships.h"
#include "world/flight.h"

namespace is::world {

DesignMarks design_marks(const fmt::ShipRecord& design, const fmt::BodyRecord& body) {
    const FlightDesign f = flight_design(design.thruster, design.armor, body.strength_base, body.byte_1c, body.byte_1d, body.flags);
    const std::int16_t fuel = static_cast<std::int8_t>(design.fuel_tank);
    const std::int16_t push = mul16(sub16(add16(f.thrust, f.thrust), f.drag), 10);
    DesignMarks m;
    m.acceleration = div16_or_zero(push, add16(f.mass, add16(fuel, fuel)));
    m.top_speed = max16(1, lo16(div32_or_zero(std::int32_t{f.thrust} * 345, f.drag)));
    m.toughness = std::max(1, std::int32_t{f.mass} * static_cast<std::int8_t>(design.armor) / 360);
    return m;
}

}  // namespace is::world
