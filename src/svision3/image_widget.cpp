// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/image_widget.hpp"
#include "i18n/translate.hpp"
#include "spdlog/spdlog.h"
#include "svision3/application.hpp"
#include "svision3/painter.hpp"
#include "svision3/platform.hpp"
#include "svision3/theme.hpp"
#include "svision3/xdg_icons.hpp"
#include <algorithm>
#include <nlohmann/json.hpp>

namespace svision3 {

ImageWidget::ImageWidget() {
    state.focusable = true;
    state.non_focus_input = true;
    // Like TextEdit: a document rather than chrome, so it supplies the menus while
    // it has focus.
    set_command_context(true);

    zoom_in_cmd = Command::create(_("Zoom In"), [this] { set_zoom(zoom_ * 1.25f); });
    zoom_in_cmd->set_shortcut("Std+=");
    zoom_in_cmd->set_icon(XDG::IconActions::zoomIn);
    zoom_in_cmd->set_group("view");
    add_command(zoom_in_cmd);

    zoom_out_cmd = Command::create(_("Zoom Out"), [this] { set_zoom(zoom_ / 1.25f); });
    zoom_out_cmd->set_shortcut("Std+-");
    zoom_out_cmd->set_icon(XDG::IconActions::zoomOut);
    zoom_out_cmd->set_group("view");
    add_command(zoom_out_cmd);

    actual_size_cmd = Command::create(_("Actual Size"), [this] { set_zoom(1.0f); });
    actual_size_cmd->set_shortcut("Std+0");
    actual_size_cmd->set_icon(XDG::IconActions::zoomOriginal);
    actual_size_cmd->set_group("view");
    add_command(actual_size_cmd);

    fit_cmd = Command::create(_("Fit to Window"), [this] { fit_to_widget(); });
    fit_cmd->set_icon(XDG::IconActions::zoomFitBest);
    fit_cmd->set_group("view");
    add_command(fit_cmd);

    checkerboard_cmd = Command::create(_("Transparency Grid"), [this] {
        set_show_checkerboard(!show_checkerboard_);
        checkerboard_cmd->set_checked(show_checkerboard_);
    });
    checkerboard_cmd->set_checkable(true);
    checkerboard_cmd->set_checked(show_checkerboard_);
    checkerboard_cmd->set_group("view");
    add_command(checkerboard_cmd);
}

nlohmann::json ImageWidget::to_json() const {
    auto j = Widget::to_json();
    j["checkboard"] = show_checkerboard_;
    j["zoom"] = zoom_;
    j["scroll_x"] = scroll_x();
    j["scroll_y"] = scroll_y();
    return j;
}

void ImageWidget::from_json(nlohmann::json const &j) {
    Widget::from_json(j);
    if (j.contains("checkboard")) {
        show_checkerboard_ = j["checkboard"];
    }
    if (j.contains("zoom")) {
        zoom_ = j["zoom"];
    }
    if (j.contains("scroll_x") && j.contains("scroll_y")) {
        scroll_to(j["scroll_x"], j["scroll_y"]);
    }
}

void ImageWidget::load(std::string_view path) {
    auto loader = detail::current_platform()->get_image_loader();
    // set_image() clears source_path_, since in general it has no idea where the
    // pixels came from. Record it afterwards -- here we do know.
    set_image(loader->load(path));
    source_path_ = std::string(path);
}

void ImageWidget::load(const uint8_t *data, size_t size) {
    auto loader = detail::current_platform()->get_image_loader();
    set_image(loader->load_from_memory(data, size));
}

void ImageWidget::set_image(std::shared_ptr<ImageData> image) {
    image_ = image;
    source_path_.clear();
    update_scrollbars({content_w(), content_h()});
    if (window_) {
        window_->request_redraw("ImageWidget::set_image");
    }
}

void ImageWidget::set_show_checkerboard(bool show) {
    show_checkerboard_ = show;
    if (window_) {
        window_->request_redraw("ImageWidget::set_show_checkerboard");
    }
}

void ImageWidget::set_zoom(float zoom) {
    zoom_ = std::clamp(zoom, 0.1f, 10.0f);
    update_scrollbars({content_w(), content_h()});
    if (window_) {
        window_->request_redraw("ImageWidget::set_zoom");
    }
}

Size ImageWidget::size_hint() const { return {100, 100}; }

float ImageWidget::content_w() const {
    if (!image_) {
        return 0.0f;
    }
    return (float)image_->width * zoom_;
}

float ImageWidget::content_h() const {
    if (!image_) {
        return 0.0f;
    }
    return (float)image_->height * zoom_;
}

void ImageWidget::fit_to_widget() {
    if (!image_) {
        return;
    }
    if (rect_.width <= 0 || rect_.height <= 0) {
        return;
    }

    float aspect = (float)image_->width / image_->height;
    float view_aspect = rect_.width / rect_.height;
    if (aspect > view_aspect) {
        set_zoom(rect_.width / image_->width);
    } else {
        set_zoom(rect_.height / image_->height);
    }
    scroll_to(0, 0);
    if (window_) {
        window_->request_redraw("ImageWidget::fit_to_widget");
    }
}

void ImageWidget::on_scroll(float /*x*/, float /*y*/) {
    if (window_) {
        window_->request_redraw("ImageWidget::on_scroll");
    }
}

void ImageWidget::paint(Painter &painter) {
    if (show_checkerboard_) {
        auto size = 10.0f;
        for (auto y = 0.0f; y < rect_.height; y += size) {
            for (auto x = 0.0f; x < rect_.width; x += size) {
                auto light = ((int)(x / size) + (int)(y / size)) % 2 == 0;
                painter.fill_rect({x, y, size, size},
                                  light ? Color::with_gray(0.9f) : Color::with_gray(0.7f));
            }
        }
    }

    if (image_) {
        auto w = content_w();
        auto h = content_h();
        auto x = -scroll_x();
        auto y = -scroll_y();

        if (w < rect_.width) {
            x = (rect_.width - w) / 2.0f;
        }
        if (h < rect_.height) {
            y = (rect_.height - h) / 2.0f;
        }

        Rect dest = {x, y, w, h};
        painter.draw_image_scaled(*image_, dest);
    }

    draw_scrollbars(painter);
}

bool ImageWidget::handle_mouse(MouseEvent const &event) {
    if (event.type == MouseEvent::Type::Release) {
        dragging_ = false;
    }

    if (handle_scrollbar_mouse(event)) {
        return true;
    }

    if (event.type == MouseEvent::Type::Scroll) {
        auto factor = 1.1f;
        if (event.scroll_dy > 0) {
            set_zoom(zoom_ * factor);
        } else if (event.scroll_dy < 0) {
            set_zoom(zoom_ / factor);
        }
        return true;
    }

    if (event.type == MouseEvent::Type::Press) {
        spdlog::info("Started dragging");
        if (window_) {
            window_->set_focused_widget(this);
        }
        dragging_ = true;
        last_mouse_pos_ = event.position;
        return true;
    }

    if (dragging_) {
        if (event.type == MouseEvent::Type::Drag) {
            scroll_to(scroll_x() - (event.position.x - last_mouse_pos_.x),
                      scroll_y() - (event.position.y - last_mouse_pos_.y));
            last_mouse_pos_ = event.position;
            if (window_) {
                window_->request_redraw("ImageWidget::handle_mouse");
            }
        }
        return true;
    }

    return false;
}

CursorShape ImageWidget::cursor() const {
    return dragging_ ? CursorShape::Move : CursorShape::Arrow;
}

bool ImageWidget::handle_key(KeyEvent const &event) {
    if (event.type == KeyEvent::Type::Press) {
        auto scroll_step = 20.0f;
        if (event.key == Key::Up) {
            scroll_to(scroll_x(), scroll_y() - scroll_step);
        } else if (event.key == Key::Down) {
            scroll_to(scroll_x(), scroll_y() + scroll_step);
        } else if (event.key == Key::Left) {
            scroll_to(scroll_x() - scroll_step, scroll_y());
        } else if (event.key == Key::Right) {
            scroll_to(scroll_x() + scroll_step, scroll_y());
        } else if (event.key == Key::Plus) {
            set_zoom(zoom_ * 1.1f);
            return true;
        } else if (event.key == Key::Minus) {
            set_zoom(zoom_ / 1.1f);
            return true;
        } else if (event.key == Key::Number0) {
            set_zoom(1.0f);
            return true;
        } else {
            return false;
        }
        if (window_) {
            window_->request_redraw("ImageWidget::handle_key");
        }
        return true;
    }
    return false;
}

} // namespace svision3
