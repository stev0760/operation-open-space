// The program's HUD as the other modules reach it (src/hud/program.h ProgramHud): the calls that the
// HUD's hooks bind, nothing without them, and the HUD's part of the wave start (seg9:0x60bc).
#include <functional>
#include <string>
#include <vector>

#include "doctest.h"
#include "hud/hud.h"
#include "hud/program.h"
#include "hud_fakes.h"

using namespace is::hud;
using hudtest::FakeHost;
using hudtest::RecordingCanvas;

namespace {

using Calls = std::vector<std::string>;

std::string line(const std::string& what, std::initializer_list<int> values) {
    std::string s = what;
    for (const int v : values) s += " " + std::to_string(v);
    return s;
}

// Every call out of `p`, once.
void call_all(ProgramHud& p) {
    p.vscroll(4, 480);
    p.set_scroll_pos(300);
    p.close();
    p.post_message(2, 7, 0, 0x54);
    p.switch_info_mode(3);
    p.wave_start();
}

void bind_all(ProgramHud& p, const std::string& name, Calls& calls) {
    p.links.vscroll = [&calls, name](int code, int pos) { calls.push_back(line(name + " vscroll", {code, pos})); };
    p.bind_program(
        nullptr, [&calls, name](int pos) { calls.push_back(line(name + " position", {pos})); },
        [&calls, name] { calls.push_back(name + " close"); });
    p.bind_messages(
        [&calls, name](int to, int pool, int rec, int code) { calls.push_back(line(name + " message", {to, pool, rec, code})); },
        [&calls, name](int mode) { calls.push_back(line(name + " mode", {mode})); });
}

}  // namespace

TEST_CASE("hud program: a call reaches what was bound to its own HUD, and nothing without it") {
    Calls calls;
    ProgramHud a, b;
    call_all(a);  // before the bindings
    CHECK(a.hud == nullptr);
    bind_all(a, "a", calls);
    CHECK(calls.empty());
    call_all(b);
    CHECK(calls.empty());
    const Calls once{"a vscroll 4 480", "a position 300", "a close", "a message 2 7 0 84", "a mode 3"};
    call_all(a);
    CHECK(calls == once);
    bind_all(b, "b", calls);
    calls.clear();
    call_all(a);
    CHECK(calls == once);
}

TEST_CASE("hud program: the wave start picks the first icon and shows the target display") {
    RecordingCanvas canvas;
    FakeHost host;
    host.in_use_[0] = 3;
    host.dist_[{0, 1}] = 500;
    Hud hud(canvas, host);
    hud.info().set_mode(kModeMessage);
    ProgramHud p;
    p.wave_start();  // no HUD yet
    CHECK(host.targets.empty());
    p.bind_program(&hud, {}, {});
    CHECK(p.hud == &hud);
    p.wave_start();
    CHECK(host.targets == std::vector<std::vector<int>>{{0, 0, 1}});
    CHECK(hud.info().mode() == kModeTarget);
}
