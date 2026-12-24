// The one-time forms of app::log_todo. Each source file keeps its own object, so a text two
// files log appears once for each [DESIGN].
#pragma once

#include <set>
#include <string>

#include "app/app.h"

namespace is::app {

// Logs each text once, whatever its address.
class TodoOncePerText {
public:
    void operator()(const std::string& what, const char* address) {
        if (seen_.insert(what).second) log_todo(what, address);
    }

private:
    std::set<std::string> seen_;
};

// Logs each pair of text and address once.
class TodoOncePerSite {
public:
    void operator()(const std::string& what, const char* address) {
        if (seen_.insert(what + address).second) log_todo(what, address);
    }

private:
    std::set<std::string> seen_;
};

}  // namespace is::app
