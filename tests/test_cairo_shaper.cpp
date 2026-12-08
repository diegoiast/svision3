// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include <catch2/catch_test_macros.hpp>

#ifdef SVISION3_HAS_CAIRO

#include "svision3/painters/cairo_painter.hpp"
#include "svision3/painters/cairo_shaper.hpp"
#include <cairo/cairo.h>

using namespace svision3;

namespace {

// Renders one run through CairoShaper::draw_run onto a fresh image surface
// and returns its pixels. Glyph identity is observable only this way --
// shape_run() reports advances, and '(' and ')' have the same advance in
// most fonts, so a mirrored glyph is invisible in the advances alone.
auto render_run(CairoShaper &shaper, std::string_view text, bool rtl)
    -> std::vector<unsigned char> {
    auto const width = 64;
    auto const height = 32;
    auto *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    auto *cr = cairo_create(surface);
    auto painter = CairoPainter{cr};
    shaper.draw_run(painter, text, rtl, {2.0f, 20.0f}, Color::rgb(0.0f, 0.0f, 0.0f), 20.0f,
                    FontFamily::System);
    cairo_surface_flush(surface);
    auto *data = cairo_image_surface_get_data(surface);
    auto const stride = cairo_image_surface_get_stride(surface);
    auto pixels = std::vector<unsigned char>(data, data + static_cast<size_t>(stride) * height);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return pixels;
}

} // namespace

// UAX #9 L4: a Bidi_Mirrored character in an RTL run must be drawn with its
// mirror glyph. HarfBuzz applies that substitution itself for RTL buffers,
// so pre-substituting the mirrored codepoint in the shaper double-mirrors
// and the brackets come out swapped.
TEST_CASE("CairoShaper mirrors brackets in RTL runs", "[cairo-shaper][bidi]") {
    auto shaper = CairoShaper{};

    auto const open_rtl = render_run(shaper, "(", true);
    auto const close_ltr = render_run(shaper, ")", false);
    auto const close_rtl = render_run(shaper, ")", true);
    auto const open_ltr = render_run(shaper, "(", false);

    // Sanity: the two glyphs really do paint differently.
    REQUIRE(open_ltr != close_ltr);

    // Count-based comparison, so a failure reports a number instead of
    // dumping both pixel buffers.
    auto const differing_bytes = [](std::vector<unsigned char> const &a,
                                    std::vector<unsigned char> const &b) {
        auto count = size_t{0};
        for (auto i = size_t{0}; i < std::min(a.size(), b.size()); ++i) {
            if (a[i] != b[i]) {
                ++count;
            }
        }
        return count;
    };

    // '(' at RTL level paints as the ')' glyph, and vice versa.
    CHECK(differing_bytes(open_rtl, close_ltr) == 0);
    CHECK(differing_bytes(close_rtl, open_ltr) == 0);
}

#endif // SVISION3_HAS_CAIRO
