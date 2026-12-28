// The briefing's typewriter seg9:0x8d18 and page typer seg17:0x2c5a, and the CRT flash
// seg15:0x84b0 (briefing.h). Portable.
#include "briefing/briefing.h"

#include <string>

namespace is::briefing {

namespace {

// The byte before the measured word in the two typers' word measure is a never-written stack
// byte (bp - 0x44) [BYTES seg9:0x909b seg17:0x2c5a]. The port measures a space there [OPEN:
// shell.md "Open questions", the stack byte's value].
constexpr char kUnknownByte = ' ';

}  // namespace

// ---- the typewriter seg9:0x8d18
//
// Rate [DESIGN]: both typers run one step on the first frame at or after their gate and re-arm
// it to now + 50 ms (docs/re/shell.md "Screen states", State 3, Page typer, **Rate**). The port
// keeps that gate as the only pace, so a step takes max(50 ms, one frame) on every machine: at
// the port's state-3 cadence of 72 Hz (frame_scheduler.h) a step is the fourth frame after the
// last, 55.6 ms, against the 64 ms of the Wine oracle's 16-ms frames (newgame-0002).

int Typewriter::step(Tick now, int reset, int instant) {
    // DGROUP:0x9460 (the help window) is 0 in state 3: the briefing frame does not run while it
    // is open.
    if (reset) {  // seg9:0x8d26
        x_ = left_ + 25;
        y_ = top_ + 55;
        if (!instant) crt_flash(c_, h_, x_ + 10, y_ + 10);  // [BYTES seg9:0x8d60]
        gate_ = now + 500;
        done_ = 0;
        index_ = 0;
        return 0;
    }
    int count = 2;
    if (!instant) {
        if (now < gate_) return done_;
        gate_ = now + 50;
    } else {
        count = 2000;
        c_.black(left_ + 6, top_ + 55, right_ - left_ - 12, bottom_ - top_ - 61);
    }
    if (done_ != 0) {
        // The blink [BYTES seg9:0x90e7].
        gate_ = now + 400;
        if (blink_ == 0)
            c_.black(x_ + 4, y_ + 2, 12, 15);
        else
            c_.fill(x_ + 4, y_ + 2, 12, 15, kColour);
        blink_ = blink_ == 0;
        return done_;
    }
    for (int n = 0; n < count; ++n) {
        bool wrap = false;
        if (at(index_) == ' ') {
            // seg9:0x8fc4: the next word with its delimiter.
            std::string word;
            int j = index_;
            char ch = '\0';
            do {
                ++j;
                ch = at(j);
                word.push_back(ch);
                if (ch == '\0' || ch == ' ') break;
            } while (ch != '\r');
            const int p3 = static_cast<int>(word.size());
            const std::string measured = kUnknownByte + word.substr(0, word.size() - 1);
            const int w = c_.text_width(kFont, measured);
            const int m = p3 < 6 ? 22 : 9;
            if (edge_ - m < w + x_) wrap = true;
        }
        if (at(index_) == '\r' || wrap) {
            x_ = left_ + 25;
            y_ += 25;
            if (at(index_) == '\r') ++index_;
        } else {
            if (index_ != 0) c_.black(cx_ + 4, cy_ + 2, 12, 15);
            const std::string ch(1, at(index_));
            c_.text(kFont, kColour, kTaLeft, x_, y_, ch);
            x_ += c_.text_width(kFont, ch);
            if (!instant) c_.fill(x_ + 4, y_ + 2, 12, 15, kColour);
            cx_ = x_;
            cy_ = y_;
        }
        ++index_;
        if (!instant) h_.sound_at(0x2b, cx_, cy_, 4);  // seg10:0x754a(0x2b, DGROUP:0x1834, DGROUP:0x1836, 4) (M7)
        if (at(index_) == '\r' && at(index_ - 1) == '\n') {
            gate_ = now + 2000;
            break;
        }
        if (at(index_) == '\0') {
            done_ = 1;
            break;
        }
    }
    return done_;
}

// ---- the page typer seg17:0x2c5a

int PageTyper::step(Tick now, int reset, int instant, int phase) {
    int count = 10;
    if (!reset) {
        if (now < gate_) return 0;  // seg17:0x2ced
        gate_ = now + 50;
    } else {
        if (!instant) crt_flash(c_, h_, ox_ + 15, oy_ + 10);  // [BYTES seg17:0x2c87]
        done_ = 0;
        index_ = 0;
        x_ = ox_;
        y_ = oy_;
        gate_ = now + 500;
        until_ = 0;
        if (!instant) return 0;
        count = 1000;
    }
    if (done_ == 0) {
        for (int n = 0; n < count; ++n) {
            bool wrap = false;
            if (wrap_ && at(index_) == ' ') {
                std::string word;
                bool tab_or_cr = false;
                int j = index_;
                char ch = '\0';
                do {
                    ++j;
                    ch = at(j);
                    word.push_back(ch);
                    if (ch == '\t' || ch == '\r') tab_or_cr = true;
                } while (ch != '\0' && ch != ' ' && ch != '\r');
                if (!tab_or_cr) {
                    const int p3 = static_cast<int>(word.size());
                    const std::string measured = kUnknownByte + word.substr(0, word.size() - 1);
                    const int w = c_.text_width(kFont, measured);
                    const int m = p3 < 6 ? 22 : 9;
                    if (edge_ - m < w + x_) wrap = true;
                }
            }
            if (at(index_) == '\r' || wrap) {
                x_ = ox_;
                y_ += 18;
                if (at(index_) == '\r') ++index_;
            } else if (at(index_) == '\t') {
                // TAB and three digits: x = DGROUP:0x5000 + the number.
                x_ = ((at(index_ + 1) * 10 + at(index_ + 2)) * 10 + at(index_ + 3)) + ox_ - 0x14d0;
                index_ += 3;
            } else {
                if (index_ != 0 && !instant) c_.black(cx_ + 4, cy_ + 2, 12, 18);
                const std::string ch(1, at(index_));
                c_.text(kFont, kColour, kTaLeft, x_, y_, ch);
                x_ += c_.text_width(kFont, ch);
                if (!instant) {
                    c_.fill(x_ + 4, y_ + 2, 12, 12, kColour);
                    cx_ = x_;
                    cy_ = y_;
                }
            }
            ++index_;
            if (!instant) {
                h_.sound(0x2b);  // seg10:0x744c(0x2b)
                if (at(index_) == '\r' && at(index_ - 1) == '\n' && phase != 15 && phase != 17) {
                    gate_ = now + 900;
                    break;
                }
            }
            if (at(index_) == '\0') {
                done_ = 1;
                break;
            }
        }
        if (done_ == 0) return 0;
    } else {
        gate_ = now + 400;
        if (until_ == 0) {
            until_ = hold_ + now;
            if (!instant) c_.black(x_ + 4, y_ + 2, 12, 12);
        }
    }
    return (until_ == 0 || now <= until_) ? 1 : 2;
}

void crt_flash(Canvas& c, Host& h, int x, int y) {
    h.sound_at(0x14, x, y, 4);  // seg10:0x754a(0x14, x, y, 4) [BYTES seg15:0x84d5] (M7)
    constexpr Colour kWhitePen = 0x00FFFFFF;
    // MoveTo/LineTo with the stock WHITE_PEN; LineTo stops before the end point.
    for (int i = 2; i < 200; ++i) {
        const int r = i / 10;
        c.line(kWhitePen, x, y - r, x, y + r);
        c.line(kWhitePen, x - r, y, x + r, y);
    }
    for (int i = 200; i > 0; --i) {
        const int r = i / 10;
        c.set_pixel(x, y - r, 0);
        c.set_pixel(x, y + r, 0);
        c.set_pixel(x - r, y, 0);
        c.set_pixel(x + r, y, 0);
        c.black(x - 1, y - 1, 2, 2);
    }
}

}  // namespace is::briefing
