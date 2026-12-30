// The race and duel boxes, Enter and the demo pilot plugged into the IS_NAV window (parts_win32.h
// EnterParts, nav_win32.h Parts). Win32 only.
#ifdef _WIN32
#include "nav/boxes_win32.h"
#include "nav/parts_win32.h"
#include "nav/nav_win32.h"
#include "nav/pilot.h"

#include <exception>
#include <string>

#include "settings/settings.h"

namespace is::nav {

namespace {

std::string describe(const Handover& h) {
    return "\"" + h.directory + "\" 0x92e8=" + std::to_string(h.demons_gate) +
           " 0x94e=" + std::to_string(h.race) + " 0x950=" + std::to_string(h.duel) +
           " 0x94a8=" + std::to_string(h.difficulty) + " 0x94aa=" + std::to_string(h.opponent) +
           " 0x9ea0=" + std::to_string(h.laps);
}

// The window as the demo pilot sees it.
class WindowTarget final : public PilotTarget {
public:
    explicit WindowTarget(NavWindow& nav) : nav_(nav) {}
    int enter() override { return nav_.enter(); }
    int count() override { return nav_.row_count(); }
    int selection() override { return nav_.selected(); }
    int sub_digit() override {
        Tree* t = nav_.tree();
        return t ? t->sub_digit(nav_.selected()) : 0;
    }
    void expand() override { nav_.expand_or_collapse(); }  // called only for sub digit 1
    void select(int row) override {
        if (nav_.window()) nav_.select_row(row);
    }

private:
    NavWindow& nav_;
};

}  // namespace

// host_(), state_() and pilot_() zero the three members before their initialisers run, as a static
// object's are.
EnterParts::EnterParts(NavWindow& nav)
    : nav_(nav), host_(), state_(), target_(std::make_unique<WindowTarget>(nav)), pilot_() {}

EnterParts::~EnterParts() {
    // The window's Parts point into this object.
    nav_.set_parts({});
}

void EnterParts::log(const std::string& s) {
    if (host_.log) host_.log(s);
}

// The rest of seg6:0x301a after the window's DGROUP:0xd20 and DGROUP:0x90f4 tests.
int EnterParts::enter_part() {
    HWND nav = nav_.window();
    Walker* w = nav_.walker();
    if (!nav || !w) return 0;
    EnterInputs in;
    in.armed = nav_.armed();
    in.state = 0;  // tested by NavWindow::enter()
    in.game = nav_.game();
    in.command_line = host_.command_line && host_.command_line() != 0;
    in.demo = host_.demo && host_.demo() != 0;
    in.demo_type = host_.demo_type ? host_.demo_type() : kDemoTypeDefault;
    in.boxes = read_boxes(nav);
    // DGROUP:0x91f8 and 0x92e4 decide the EnterAction in NavWindow::accept().
    std::string& dir = nav_.directory();
    const EnterResult r = check(state_, dir, in, *w, nav_.strings(), nav_.records(), host_.ini,
                                host_.rand ? host_.rand : std::function<int()>([] { return 0; }));
    if (!r.ini_writes.empty()) {
        std::string keys;
        for (const auto& kv : r.ini_writes) keys += " " + kv.first + "=" + std::to_string(kv.second);
        log("navigation Enter: INI" + keys);
        if (host_.ini_changed) {
            try {
                host_.ini_changed();
            } catch (const std::exception& x) {
                const std::string what = std::string("navigation Enter: INI: ") + x.what();
                log(what);
                if (host_.caught) host_.caught(what);
            }
        }
    }
    if (!r.accepted) {
        log("navigation Enter refused: " + dir);
        return 0;
    }
    if (!nav_.record_room()) {  // accept() would refuse: no hand-over [OPEN]
        log("navigation Enter refused: no room for a directory record of " + dir + " [OPEN]");
        return 0;
    }
    log("navigation Enter: hand-over " + describe(r.handover));
    if (host_.handover) host_.handover(r.handover);
    return nav_.accept(r.handover.directory);  // seg6:0x3686
}

void EnterParts::install(const EnterHost& host) {
    host_ = host;
    Parts p;
    p.create_boxes = [this](HWND nav, int cw, int ch, HFONT font) {
        HINSTANCE inst = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(nav, GWLP_HINSTANCE));
        box_extent_ = create_boxes(nav, inst, font, host_.lang, host_.ini);
        place_boxes(nav, cw, ch, box_extent_);
    };
    p.layout_boxes = [this](HWND nav, int cw, int ch) { place_boxes(nav, cw, ch, box_extent_); };
    p.show_box = [](HWND nav, int kind) {
        show_boxes(nav, kind == 1 ? BoxKind::kRace : kind == 2 ? BoxKind::kDuel
                                                               : BoxKind::kNone);
    };
    p.enter = [this] { return enter_part(); };
    p.demo_pilot = [this](int arg) {
        const std::uint32_t tick = host_.tick ? host_.tick() : 0;
        const std::uint32_t now = host_.now ? host_.now() : tick;
        if (arg) pilot_.open(now, tick);
        else pilot_.frame(tick);
    };
    p.initial = [this](const InitialSelection& s) {
        // seg6:0x37ca clears DGROUP:0x94e and 0x950; DemoType 521 or 522 sets one [BYTES
        // seg6:0x37ca seg6:0x3d00 seg6:0x3d56].
        state_.handover.race = s.race;
        state_.handover.duel = s.duel;
    };
    nav_.set_parts(p);
    pilot_.target = target_.get();
}

}  // namespace is::nav
#endif
