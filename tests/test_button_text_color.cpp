// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// Button::set_text_color: a status button (a file manager's "job needs your
// attention" indicator) shows its text in the palette's warning color.

#include "svision3/button.hpp"
#include "svision3/painter.hpp"
#include "svision3/text_rasterizer.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/theme_win11.hpp"
#include <catch2/catch_test_macros.hpp>
#include <optional>

using namespace svision3;

namespace {

class RecordingRasterizer : public DummyRasterizer {
  public:
    std::optional<Color> last_color;
    void draw_text(Painter &, std::string_view, Point, Color const &color, float, FontFamily,
                   Painter::TextOrientation, bool, bool) override {
        last_color = color;
    }
};

auto same(Color a, Color b) -> bool {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// The color the button's label is drawn in.
auto text_color_of(Button &button) -> Color {
    auto rasterizer = RecordingRasterizer{};
    auto painter = MockPainter{&rasterizer};
    button.set_rect({0, 0, 120, 30});
    button.paint(painter);
    REQUIRE(rasterizer.last_color);
    return *rasterizer.last_color;
}

} // namespace

TEST_CASE("Button draws its text in the color it is given", "[button]") {
    Theme::set_current(std::make_unique<Win11Theme>(ColorScheme::Light));
    auto const &palette = Theme::current().palette;
    auto button = Button{"Copy 28%"};

    REQUIRE(same(text_color_of(button), palette.text));

    button.set_text_color(palette.warning);
    REQUIRE(button.text_color());
    REQUIRE(same(text_color_of(button), palette.warning));

    button.set_flat(true);
    REQUIRE(same(text_color_of(button), palette.warning));

    button.set_text_color(std::nullopt);
    REQUIRE(same(text_color_of(button), palette.text));
}

TEST_CASE("A disabled button fades its custom text color", "[button]") {
    Theme::set_current(std::make_unique<Win11Theme>(ColorScheme::Light));
    auto const &palette = Theme::current().palette;
    auto button = Button{"Copy"};
    button.set_text_color(palette.warning);
    button.set_enabled(false);

    auto color = text_color_of(button);
    REQUIRE(same(color, palette.warning.with_alpha(0.5f)));
}

TEST_CASE("A custom text color wins over the background's contrast color", "[button]") {
    Theme::set_current(std::make_unique<Win11Theme>(ColorScheme::Light));
    auto red = Color::rgb(0.8f, 0.0f, 0.0f);
    auto button = Button{"Stop"};
    button.set_background_color(Color::rgb(0.1f, 0.1f, 0.1f));

    // Without one, a dark face gets white text.
    REQUIRE(same(text_color_of(button), Color::rgb(1.0f, 1.0f, 1.0f)));

    button.set_text_color(red);
    REQUIRE(same(text_color_of(button), red));
}

TEST_CASE("Theme::is_dark follows the palette in use", "[theme]") {
    auto light = Win11Theme{ColorScheme::Light};
    auto dark = Win11Theme{ColorScheme::Dark};
    REQUIRE_FALSE(light.is_dark());
    REQUIRE(dark.is_dark());

    // A dark custom palette is dark even when the scheme argument says Light.
    auto custom = Win11Theme{ColorScheme::Light, dark.palette};
    REQUIRE(custom.is_dark());

    for (auto style : {ThemeStyle::Win95, ThemeStyle::Win11, ThemeStyle::Plasma6,
                       ThemeStyle::MacOS, ThemeStyle::Material}) {
        REQUIRE_FALSE(ThemeFactory::create(style, ColorScheme::Light)->is_dark());
        REQUIRE(ThemeFactory::create(style, ColorScheme::Dark)->is_dark());
    }
}
