// Which paint of the main window draws its screen again, and when: the word DGROUP:0x8f64 with the paint
// routine seg2:0x970 on it, and the choice of WM_PAINT's case seg2:0x7ac. Portable.
#pragma once

#include "shell/game_state.h"

namespace is::shell {

// A repaint draws the whole screen (seg11:0xafe), and its first act seeds rand(). So the count of the
// paints that draw is part of the game (docs/re/rng.md "Seeds").
class RepaintFlag {
public:
    // The paint routine seg2:0x970 in `state`, with `intro_phase` DGROUP:0x95b8 of state 0. True: the screen
    // is to be drawn again, and the flag stays as it is. False: this paint is the one left out, and the next
    // one draws. The title's phases 4 and 5 and the states 6 and 8 leave none out [BYTES seg2:0x97a-0x9b7].
    bool paint(int state, int intro_phase) {
        const bool text_page = state == kIntro && intro_phase >= 4 && intro_phase < 6;
        const bool forced = text_page || state == kAmbulance || state == kJustice;
        const bool draws = set_ || forced;
        set_ = true;
        return draws;
    }
    // The next paint is left out.
    void clear() { set_ = false; }
    // The next paint draws, or not when `draws` is false.
    void set(bool draws = true) { set_ = draws; }
    bool is_set() const { return set_; }

private:
    bool set_ = false;
};

// WM_PAINT runs the paint routine itself in the states 1 and 7 and posts 0x978 for it in the others
// [BYTES seg2:0x7b5-0x7d7].
constexpr bool paints_at_once(int state) { return state == kWave || state == kHelp; }

// The main window at the moment a box or a dialog has closed.
struct WindowAtClose {
    bool owner = false;    // the box was the main window's
    bool running = false;  // the first timer has come, and the program is not being torn down
    bool shown = false;    // visible and not minimised: another window has no paint
    int state = kIntro;
};
// What paint_after_close has the main window do.
class PaintAfterClose {
public:
    virtual ~PaintAfterClose() = default;
    virtual void post_repaint() = 0;  // 0x978, which runs the paint routine when it comes [BYTES seg2:0x7d7]
    virtual bool repaint() = 0;       // the paint routine seg2:0x970; false: this paint is the one left out
    virtual void present() = 0;       // the picture as it stands
    virtual void validate() = 0;      // BeginPaint's part: what the box has uncovered brings no other paint
};
// The activation that goes back to the main window sends it WM_QUERYNEWPALETTE, whose handler invalidates the
// client and has WM_PAINT handled before the box's call returns: one paint for every box or dialog of this
// window, whatever its result, at once in the states 1 and 7 and as one posted 0x978 in the others [BYTES
// seg2:0x5cb-0x607 seg2:0x7ac-0x7dc].
inline void paint_after_close(const WindowAtClose& w, PaintAfterClose& p) {
    if (!w.owner || !w.running || !w.shown) return;
    if (!paints_at_once(w.state)) {
        p.post_repaint();
        return;
    }
    if (!p.repaint()) p.present();
    p.validate();
}

}  // namespace is::shell
