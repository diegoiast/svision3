#pragma once

#include "svision3/platform.hpp"
#include <memory>

namespace svision3 {

class DummyPlatformWindow : public PlatformWindow {
  public:
    void show() override {}
    void hide() override {}
    void close() override {}
    void minimize() override {}
    void maximize() override {}
    void restore() override {}
    void set_size(Size) override {}
    void request_redraw() override {}
    void set_min_size(Size) override {}
    void set_max_size(Size) override {}
    int start_timer(float, std::function<void()>, bool) override { return 0; }
    void stop_timer(int) override {}
    void set_cursor(CursorShape) override {}
    void show_tooltip_window(std::string const &, Point) override {}
    void hide_tooltip_window() override {}
    void start_system_move(uint32_t) override {}
    void start_system_resize(WindowEdge, uint32_t) override {}
    void set_modal_for(PlatformWindow *) override {}
    void grab_pointer() override {}
    void ungrab_pointer() override {}
    Icon capture() override { return nullptr; }
    float scale_factor() const override { return 1.0f; }
    std::string_view painter_name() const override { return "none"; }
    void set_icon(Icon const &) override {}
    Icon get_icon() override { return nullptr; }
    void show_system_menu(Point) override {}
};

class DummyPlatformApplication : public PlatformApplication {
  public:
    std::unique_ptr<PlatformWindow> create_window(std::string_view title, Size size, Window *owner,
                                                  WindowOptions options) override;
    std::shared_ptr<ImageLoaderInterface> get_image_loader() override;
    std::shared_ptr<SVGLoaderInterface> get_svg_loader() override;
    // Doesn't actually render anything -- BGRA to match the majority/default convention.
    PixelFormat native_pixel_format() const override { return PixelFormat::BGRA; }
    int run() override { return 0; }
    void run_until(std::function<bool()>) override {}
    void quit() override {}
    void post_to_main_thread(std::function<void()> fn) override { fn(); }
    std::string clipboard_get_text() override { return ""; }
    void clipboard_set_text(std::string const &text) override {}
    std::string_view name() const override { return "dummy"; }
    float scale_factor() const override { return 1.0f; }
    SystemFonts system_fonts() const override { return {"sans", "mono", 14.0f}; }

  private:
    detail::LazyShared<ImageLoaderInterface> image_loader_;
    detail::LazyShared<SVGLoaderInterface> svg_loader_;
};

struct DummyPlatformGuard {
    DummyPlatformApplication dummy;
    DummyPlatformGuard() { detail::set_current_platform(&dummy); }
    ~DummyPlatformGuard() { detail::set_current_platform(nullptr); }
};

} // namespace svision3
