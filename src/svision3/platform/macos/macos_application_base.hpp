#pragma once

#include "svision3/platform.hpp"

namespace svision3 {

class MacOSPlatformApplicationBase : public PlatformApplication {
    detail::LazyShared<ImageLoaderInterface> image_loader_;
    detail::LazyShared<SVGLoaderInterface> svg_loader_;

  public:
    MacOSPlatformApplicationBase();
    ~MacOSPlatformApplicationBase() override;
    std::shared_ptr<ImageLoaderInterface> get_image_loader() override;
    std::shared_ptr<SVGLoaderInterface> get_svg_loader() override;
    int run() override;
    void run_until(std::function<bool()> should_exit) override;
    void quit() override;
    void post_to_main_thread(std::function<void()> fn) override;
    std::string clipboard_get_text() override;
    void clipboard_set_text(std::string const &text) override;
    std::string_view name() const override;
    float scale_factor() const override;
    SystemFonts system_fonts() const override;
    bool caps_lock_on() const override;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace svision3
