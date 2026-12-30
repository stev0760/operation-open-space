#include "gfx/gfx.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

#include "assets/asset_store.h"
#include "gfx/guard.h"
#include "shell/geometry.h"

namespace is::gfx {

Gfx::Gfx(const assets::AssetStore* store, Caught caught) : store_(store), caught_(std::move(caught)) {
    // ISPACE.DLL loads ALPHABET inside command 0 while DGROUP:0x1ea2 is 0 and deletes it with
    // the last palette [BYTES ISPACE.DLL seg5:0x3712 seg5:0x3b95].
    palettes_.on_alphabet([this](bool load) {
        if (!load) {
            alphabet_.reset();
            return;
        }
        try {
            const fmt::Dib d = alphabet_dib_ ? *alphabet_dib_
                               : store_      ? store_->bitmap("ALPHABET", assets::kGraphicsDll)
                                             : fmt::Dib{};
            if (d.width > 0) {
                if (is_black_and_white(d))
                    alphabet_ = std::make_shared<Surface>(
                        Surface::mono(d.width, d.height, dib_mono_bits(d)));
                else
                    alphabet_ = image_from_dib(d);
            }
        } catch (const std::exception& x) {
            alphabet_.reset();  // ordinal 33 then draws nothing [DESIGN]
            if (caught_) caught_(std::string("gfx: BITMAP ALPHABET: ") + x.what());
        }
    });
    if (store_) {
        try {
            const fmt::Palette5500 p = store_->palette5500();
            Colours5500 c{};
            for (std::size_t i = 0; i < c.size(); ++i)
                c[i] = {p.colours[i].r, p.colours[i].g, p.colours[i].b};
            palettes_.set_colours_5500(c);
        } catch (const std::exception& x) {
            // Without ISPACE.DLL's table the scheme's entries 11-102 stay black [DESIGN].
            if (caught_) caught_(std::string("gfx: the colours of #5500: ") + x.what());
        }
    }
}

Gfx::~Gfx() = default;

void Gfx::set_client_size(int client_w, int client_h, int scale_key) {
    if (client_w <= 0 || client_h <= 0) return;
    client_w_ = client_w;
    client_h_ = client_h;
    factor_ = shell::scale_factor(scale_key, client_w, client_h);
    const int w = shell::logical_length(client_w, factor_),
              h = shell::logical_length(client_h, factor_);
    if (w == surface_.width() && h == surface_.height()) return;
    Surface s = Surface::index8(w, h);
    if (!surface_.empty()) {
        surface_.flush();
        const int cw = std::min(w, surface_.width()), ch = std::min(h, surface_.height());
        for (int y = 0; y < ch; ++y)
            std::memcpy(s.pixels() + static_cast<std::size_t>(s.stride()) * y,
                        surface_.pixels() + static_cast<std::size_t>(surface_.stride()) * y,
                        static_cast<std::size_t>(cw));
    }
    surface_ = std::move(s);
    invalidate_presenter(presenter_.get());
}

// ---- palette wrappers (INSPACE seg10, ispace.md "Call sites in INSPACE")

void Gfx::palette_create() { hpal_ = palettes_.create(0); }  // seg10:0x6e00 [BYTES seg10:0x6e1c]
void Gfx::palette_delete() {                                   // seg10:0x6e26
    palettes_.destroy(hpal_);
}
void Gfx::palette_animate() { palettes_.animate(hpal_); }  // seg10:0x6e4c
void Gfx::palette_scheme(int c, int mode) {                // seg10:0x6e76 [BYTES seg10:0x6e95]
    palettes_.load_scheme(hpal_, c, mode);
    palettes_.animate(hpal_);
}
void Gfx::palette_save(int set, int blank) {  // seg10:0x6da6 [BYTES seg10:0x6dc9]
    palettes_.save_set(hpal_, set, blank);
    palettes_.animate(hpal_);
}
void Gfx::palette_restore(int set) {  // seg10:0x6dd4 [BYTES seg10:0x6df6]
    palettes_.restore_set(hpal_, set);
    palettes_.animate(hpal_);
}
int Gfx::palette_colour(int r, int g, int b) {  // seg10:0x6d7a
    return palettes_.allocate_colour(hpal_, r, g, b);
}
void Gfx::palette_ramp(int c) { palettes_.allocate_ramp(hpal_, c); }  // seg10:0x6ea0
void Gfx::palette_fade(int mode, int percent) {                         // seg10:0x993a
    palettes_.scale(hpal_, mode, percent);
}

// ---- images

fmt::Dib Gfx::sprite(int id) const {
    if (!store_) throw std::runtime_error("no asset store");
    // seg5:0x1b8e takes 220, 221 and 300 from ISPACE.DLL, the others from IGRAPHIC.DLL
    // [BYTES ISPACE.DLL seg5:0x1c23 seg5:0x1c38].
    const bool own = id == 220 || id == 221 || id == 300;
    return store_->sprite(static_cast<std::uint16_t>(id),
                          own ? assets::kGameDll : assets::kGraphicsDll);
}

// CreateCompatibleBitmap gives a 1 x 1 bitmap for a width or height of 0, and where it fails (a
// negative one) the memory DC keeps the 1 x 1 bitmap it was made with: either way the original's
// draws land on one pixel and the game goes on [REF Win32 SDK CreateCompatibleBitmap,
// CreateCompatibleDC]. The image is one pixel here too. The entry effect asks for such an image
// for a ship of size 0 (seg12:0x2593: a ship whose sheet was kept and whose roster record holds
// no size, met in a game restored after Exit in the same run of the program).
ImagePtr Gfx::create_image(int w, int h) {
    if (w <= 0 || h <= 0) {
        static LogOnce once;
        guard_todo(once, "an image of no size: one pixel, as CreateCompatibleBitmap gives", "seg12:0x2593");
        w = 1;
        h = 1;
    }
    return std::make_shared<Surface>(Surface::index8(w, h));
}

ImagePtr Gfx::image_from_dib(const fmt::Dib& dib) {
    const std::vector<std::uint8_t> idx = dib_indices(dib, palettes_.device());
    Surface s = Surface::index8(dib.width, dib.height);
    for (int y = 0; y < dib.height; ++y)
        std::memcpy(s.pixels() + static_cast<std::size_t>(s.stride()) * y,
                    idx.data() + static_cast<std::size_t>(dib.width) * y,
                    static_cast<std::size_t>(dib.width));
    return std::make_shared<Surface>(std::move(s));
}

fmt::Dib Gfx::graphic_dib(int id, int d, int a, int b, int last, bool ordinal12) {
    fmt::Dib dib = sprite(id);
    // seg5:0x1b8e, then the loader's seg6:0x7fc8 while DGROUP:0x1ea8 is set (ordinal 1 at
    // seg5:0x571-0x57c, ordinal 12 at seg7:0x13aa-0x13b8): graphic 76 of the landing corridor's far
    // boxes takes the fixed set [BYTES ISPACE.DLL seg5:0x571-0x57c seg7:0x13aa-0x13b8].
    if (dib.bpp <= 8 && palettes_.recolour_graphic(hpal_, id, dib.palette, d, a, b, last, ordinal12))
        fixed_set_remap(dib);
    return dib;
}

// seg10:0x6c02 -> ordinal 1 (ISPACE.DLL seg5:0x402). At 8 bpp mode 3 is mode 0 and the call is
// seg5:0x1b8e(hPal, id, name, 3, 12, 12, 0) for a kind-0 palette (ispace.md ordinal 1). The
// separate paths of ids 280 and 650 and the flags below -100 are not ported [OPEN].
ImagePtr Gfx::load_graphic(int id, int mode, int arg) {
    (void)mode;
    (void)arg;
    const int d = palettes_.kind(hpal_) == 0 ? 3 : 2;
    const fmt::Dib dib = graphic_dib(id, d, 12, 12, 0, false);
    graphic_height_ = dib.height;  // ISPACE.DLL DGROUP:0x1c72 for ordinal 5
    return image_from_dib(dib);
}

// seg10:0x6d38 -> ordinal 3 (ISPACE.DLL seg5:0x612): LoadBitmap from IGRAPHIC.DLL, or from
// ISPACE.DLL for SD_LOGO.
ImagePtr Gfx::load_bitmap(const std::string& name) {
    if (!store_) throw std::runtime_error("no asset store");
    const fmt::Dib dib =
        store_->bitmap(name, name == "SD_LOGO" ? assets::kGameDll : assets::kGraphicsDll);
    if (is_black_and_white(dib))
        return std::make_shared<Surface>(Surface::mono(dib.width, dib.height, dib_mono_bits(dib)));
    return image_from_dib(dib);
}

ImagePtr Gfx::mask(const Surface& src) {  // seg10:0x6ec6 -> ordinal 6
    return std::make_shared<Surface>(Surface::mono(src.width(), src.height(), mask_bits(src)));
}

}  // namespace is::gfx
