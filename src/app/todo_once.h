// The one-time forms of app::log_todo. Each source file keeps its own object, so a text two
// files log appears once for each; the files a subject is split over share one [DESIGN].
#pragma once

#include <string>

#include "app/app.h"
#include "base/guard.h"

namespace is::app {

// Logs each text once, whatever its address.
class TodoOncePerText {
public:
    void operator()(const std::string& what, const char* address) {
        if (logged_.first(what)) log_todo(what, address);
    }

private:
    base::LogOncePerText logged_;
};

// Logs each pair of text and address once.
class TodoOncePerSite {
public:
    void operator()(const std::string& what, const char* address) {
        if (logged_.first(what + address)) log_todo(what, address);
    }

private:
    base::LogOncePerText logged_;
};

}  // namespace is::app
