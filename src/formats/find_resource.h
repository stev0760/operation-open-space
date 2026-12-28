// The search of a module's resource list (NeModule and PeModule). Portable; includes the standard
// library only.
#pragma once

#include <cstdint>
#include <vector>

namespace is::fmt {

// The first resource of an integer type and an integer id, null without one. The element has the
// fields of NeResource and PeResource: a type or a name in text form has the id 0 beside it, which
// this search passes over.
template <class Resource>
const Resource* find_resource(const std::vector<Resource>& list, std::uint16_t type, std::uint16_t id) {
    for (const Resource& e : list)
        if (e.type == type && e.type_name.empty() && e.name.empty() && e.id == id) return &e;
    return nullptr;
}

}  // namespace is::fmt
