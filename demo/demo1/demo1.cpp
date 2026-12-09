// SPDX-License-Identifier: MIT
// SPDX-&FileCopyrightText: l2026 Diego Iastrubni <diegoiast@gmail.com>

#include "declarative.hpp"
#include "demo_translations.hpp"
#include "github_markdown_css.hpp"
#include "i18n/catalog.hpp"
#include "i18n/translate.hpp"
#include "svision3/application.hpp"
#include "svision3/button.hpp"
#include "svision3/checkbox.hpp"
#include "svision3/combobox.hpp"
#include "svision3/directory_dialog.hpp"
#include "svision3/file_dialog.hpp"
#include "svision3/html_view.hpp"
#include "svision3/icon_grid.hpp"
#include "svision3/image_widget.hpp"
#include "svision3/label.hpp"
#include "svision3/layout.hpp"
#include "svision3/line_input.hpp"
#include "svision3/list_view.hpp"
#include "svision3/menu.hpp"
#include "svision3/menubar.hpp"
#include "svision3/message_box.hpp"
#include "svision3/progress_bar.hpp"
#include "svision3/radio_button.hpp"
#include "svision3/rich_label.hpp"
#include "svision3/scroll_area.hpp"
#include "svision3/scrollbar.hpp"
#include "svision3/slider.hpp"
#include "svision3/spin_box.hpp"
#include "svision3/splitter.hpp"
#include "svision3/status_bar.hpp"
#include "svision3/tab_widget.hpp"
#include "svision3/table_view.hpp"
#include "svision3/text_edit.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/toolbar.hpp"
#include "svision3/tree_view.hpp"
#include "svision3/window.hpp"
#include "svision3/xdg_image_loader.hpp"

#include <chrono>
#include <fstream>
#include <iterator>
#include <memory>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>

static constexpr auto PREVIEW_DEFAULT_HTML = R"(<!DOCTYPE html>
<html>
<head>
<style>
  body { font-family: sans-serif; margin: 16px; background: #f9f9f9; color: #222; }
  h1 { color: #336699; border-bottom: 2px solid #336699; padding-bottom: 4px; }
  h2 { color: #558833; }
  p  { line-height: 1.6; }
  a  { color: #0066cc; }
  ul { padding-left: 24px; }
  li { margin-bottom: 4px; }
  code { background: #eee; padding: 1px 4px; font-family: monospace; }
</style>
</head>
<body>
  <h1>svision3 HTML Viewer</h1>
  <p>Edit this HTML and switch to <strong>Markdown</strong> mode to try the Markdown renderer.</p>
  <ul>
    <li>Text decoration: <u>underline</u>, <s>strikethrough</s></li>
    <li><strong>Bold</strong> and <em>italic</em> text</li>
    <li><code>Monospace</code> code snippets</li>
    <li><a href="https://github.com/litehtml/litehtml">litehtml on GitHub</a></li>
  </ul>
</body>
</html>)";

static constexpr auto PREVIEW_DEFAULT_MD = R"(# Hello from svision3

This is a **live preview** tab. Edit the text on the left and the
rendered output updates automatically.

## Markdown features

- *Italic* and **bold** text
- ~~Strikethrough~~
- `inline code`
- [Links](https://github.com/litehtml/litehtml)

## Code block

```cpp
int main() {
    return 0;
}
```

> Blockquotes work too.
)";

static svision3::RadioGroup scheme_group;
static svision3::ThemeStyle current_style = svision3::ThemeStyle::MacOS; // Placeholder, set in main
static svision3::ColorScheme current_scheme = svision3::ColorScheme::Light;

#include "BeatesSongs.hpp"

static void apply_theme(svision3::Application &app, svision3::Window *window) {
    svision3::Theme::set_current(svision3::ThemeFactory::create(current_style, current_scheme));
    window->request_redraw("theme apply");
}

static constexpr auto LOREM_IPSUM = "Hello שלום مرحبا  世界 — code 你好 नमस्ते "
                                    "☆ ✓ ∑ ∞ ★ français Русский 日本語";
static constexpr auto LOREM_IPSUM_MD =
    "**Hello** _שלום_ [مرحبا](https://example.com) 世界 — `code` **你好** _नमस्ते_ "
    "☆ ✓ ∑ ∞ ★ français Русский 日本語";

namespace demo_i18n {
auto register_local_cataglog() -> void;
};

int main(int argc, char *argv[]) {
    spdlog::set_level(spdlog::level::debug);

    svision3::Application app;
    demo_i18n::register_local_cataglog();
    app.set_icon_provider(std::make_unique<svision3::XdgImageLoader>("Faenza"));

    std::string screenshot_path;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg.starts_with("--screenshot=")) {
            screenshot_path = arg.substr(13);
        }
    }
    current_style = svision3::Theme::detect_system_style();
    svision3::Theme::set_current(svision3::ThemeFactory::create(current_style, current_scheme));

    // Application owns the window for the process lifetime, so calling straight
    // through `window` here is fine. The callbacks below each capture their own
    // `weak_window = std::weak_ptr(window)` instead: most of them end up on
    // something the window itself owns (a Command, a widget, a timer), where
    // capturing the shared_ptr would be a cycle that never frees.
    auto window = app.create_window(_("Demo"), {600, 400});

    auto root = std::make_unique<svision3::VBoxLayout>();
    root->set_margins({0, 0, 0, 0});
    root->set_spacing(0);

    // This needs to be acessible by the menu and the editor tab
    auto editor = new svision3::TextEdit();
    editor->set_text("#include <iostream>\n"
                     "\n"
                     "int main() {\n"
                     "    std::cout << \"Hello, world!\" << std::endl;\n"
                     "    return 0;\n"
                     "}\n");

    auto *use_native_cb = new svision3::Checkbox(_("Use native dialogs"));
    use_native_cb->set_checked(true);

    auto open_action = [editor, use_native_cb, weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        svision3::FileDialog(window.get())
            .title(_("Open File"))
            .use_native(use_native_cb->checked())
            .open()
            .then([editor](auto path) {
                if (path) {
                    std::ifstream f(*path);
                    if (f) {
                        std::string contents((std::istreambuf_iterator<char>(f)),
                                             std::istreambuf_iterator<char>());
                        editor->set_text(contents);
                    }
                }
            });
    };

    // ── MenuBar ─────────────────────────────────────────────────────────
    auto menubar = std::make_unique<svision3::MenuBar>();
    auto *menubar_ptr = menubar.get();

    auto file_menu = menubar->add_menu(_("&File"));
    auto new_cmd = svision3::Command::create(_("New"), [] { spdlog::info("Menu: New"); });
    new_cmd->set_shortcut("Std+N");
    file_menu->add_action(new_cmd);

    auto open_menu_cmd = svision3::Command::create(_("Open..."), open_action);
    open_menu_cmd->set_shortcut("F3");
    open_menu_cmd->set_icon(XDG::IconActions::documentOpen);
    file_menu->add_action(open_menu_cmd);

    auto save_action = [editor, use_native_cb, weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        svision3::FileDialog(window.get())
            .title(_("Save File"))
            .use_native(use_native_cb->checked())
            .save()
            .then([editor](auto path) {
                if (path) {
                    std::ofstream f(*path);
                    if (f) {
                        f << editor->text();
                    }
                }
            });
    };
    auto save_cmd = svision3::Command::create(_("Save As..."), save_action);
    save_cmd->set_shortcut("Std+S");
    save_cmd->set_icon(XDG::IconActions::documentSaveAs);
    file_menu->add_action(save_cmd);

    file_menu->add_separator();

    // Nested menu example
    auto recent_files_menu = std::make_shared<svision3::Menu>(_("Recent &Files"));
    recent_files_menu->add_action("&File1.txt", [] { spdlog::info("Opening &File1.txt"); });
    recent_files_menu->add_action("&File2.txt", [] { spdlog::info("Opening &File2.txt"); });
    file_menu->add_submenu(_("Recent &Files"), recent_files_menu);

    file_menu->add_separator();
    auto exit_cmd = svision3::Command::create(_("Exit"), [weak_window = std::weak_ptr(window)] {
        if (auto window = weak_window.lock()) {
            window->close();
        }
    });
    exit_cmd->set_icon(XDG::IconActions::applicationExit);
    file_menu->add_action(exit_cmd);

    auto edit_menu = menubar->add_menu(_("&Edit"));
    auto undo_cmd = svision3::Command::create(_("Undo"), [] { spdlog::info("Menu: Undo"); });
    undo_cmd->set_shortcut("Std+Z");
    edit_menu->add_action(undo_cmd);

    auto redo_cmd = svision3::Command::create(_("Redo"), [] { spdlog::info("Menu: Redo"); });
    redo_cmd->set_shortcut("Std+Y");
    edit_menu->add_action(redo_cmd);

    edit_menu->add_separator();
    edit_menu->add_action(_("Cut"), [] { spdlog::info("Menu: Cut"); });
    edit_menu->add_action(_("Copy"), [] { spdlog::info("Menu: Copy"); });
    edit_menu->add_action(_("Paste"), [] { spdlog::info("Menu: Paste"); });

    menubar->add_menu(_("&Help"))->add_action(_("About"), [weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        svision3::MessageBox(window.get())
            .title(_("About Demo"))
            .markdown()
            .message(_("## SVision3\n\n"
                       "Imperative API demo application.\n\n"
                       "Demo of a C++ **cross-platform** UI toolkit."))
            .icon(svision3::MessageBoxIcon::Information)
            .show();
    });

    // Add shortcuts to the window globally so they are always active
    window->add_command(new_cmd);
    window->add_command(open_menu_cmd);
    window->add_command(save_cmd);
    window->add_command(undo_cmd);
    window->add_command(redo_cmd);

    root->add_widget(std::move(menubar));

    // ── Toolbar ──────────────────────────────────────────────────────────
    auto toolbar = std::make_unique<svision3::Toolbar>();

    auto ok_action = [] { spdlog::info("Toolbar: OK triggered"); };
    auto ok_cmd = svision3::Command::create(_("OK"), ok_action);
    ok_cmd->set_tooltip(_("Trigger the OK action"));
    ok_cmd->set_icon(XDG::IconActions::dialogApply);
    toolbar->add_command(ok_cmd);

    exit_cmd->set_tooltip(_("Close the application"));
    toolbar->add_command(exit_cmd);

    toolbar->add_separator();

    auto disabled_cmd = svision3::Command::create(_("Disabled"), [] {});
    disabled_cmd->set_enabled(false);
    disabled_cmd->set_tooltip(_("This command is disabled"));
    toolbar->add_command(disabled_cmd);

    auto autoclick_cmd = svision3::Command::create(_("Increase count"), [] {});
    autoclick_cmd->set_tooltip(_("Increase the counter"));
    toolbar->add_command(autoclick_cmd);

    std::vector<std::string> style_names;
    for (int i = 0; i < svision3::theme_style_count; i++) {
        style_names.push_back(svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i)));
    }
    style_names.push_back(_("Other"));

    auto theme_combo = std::make_shared<svision3::Combobox>(style_names);
    {
        int initial_selected = -1;
        auto const &theme = svision3::Theme::current();
        for (int i = 0; i < svision3::theme_style_count; i++) {
            if (theme.name == svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i))) {
                initial_selected = i;
                break;
            }
        }
        if (initial_selected == -1) {
            initial_selected = svision3::theme_style_count;
        }
        theme_combo->set_selected(initial_selected);
    }

    auto theme_toggle = std::make_shared<svision3::Checkbox>(_("Light Theme"));
    theme_toggle->set_checked(svision3::Theme::current().palette.window.luma() > 0.5f);

    // UI sync function
    auto sync_theme_ui = [combo_ref = std::weak_ptr(theme_combo),
                          toggle_ref = std::weak_ptr(theme_toggle)](const svision3::Theme &theme) {
        auto theme_combo = combo_ref.lock();
        auto theme_toggle = toggle_ref.lock();
        if (!theme_combo || !theme_toggle) {
            return;
        }

        int selected = -1;
        for (int i = 0; i < svision3::theme_style_count; i++) {
            if (theme.name == svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i))) {
                selected = i;
                break;
            }
        }
        if (selected == -1) {
            selected = svision3::theme_style_count; // "Other"
        }

        theme_combo->set_selected(selected);
        theme_toggle->set_checked(theme.palette.window.luma() > 0.5f);
    };
    svision3::Theme::add_theme_observer(sync_theme_ui);

    theme_combo->on_change = [weak_window = std::weak_ptr(window)](int index) {
        auto scheme = svision3::Theme::current().palette.window.luma() < 0.5f
                          ? svision3::ColorScheme::Dark
                          : svision3::ColorScheme::Light;
        auto style = (index < svision3::theme_style_count)
                         ? static_cast<svision3::ThemeStyle>(index)
                         : svision3::ThemeStyle::Material;
        auto new_theme = svision3::ThemeFactory::create(style, scheme);
        svision3::Theme::set_current(std::move(new_theme));
        if (auto window = weak_window.lock()) {
            window->request_redraw("theme changed");
        }
    };

    theme_toggle->on_toggle = [weak_window = std::weak_ptr(window),
                               combo_ref = std::weak_ptr(theme_combo)](bool checked) {
        auto theme_combo = combo_ref.lock();
        if (!theme_combo) {
            return;
        }
        auto scheme = checked ? svision3::ColorScheme::Light : svision3::ColorScheme::Dark;
        int index = theme_combo->selected();
        auto style =
            (index == 0) ? svision3::ThemeStyle::System : static_cast<svision3::ThemeStyle>(index);
        auto new_theme = svision3::ThemeFactory::create(style, scheme);
        svision3::Theme::set_current(std::move(new_theme));
        if (auto window = weak_window.lock()) {
            window->request_redraw("scheme changed");
        }
    };

    auto spacer = std::make_unique<svision3::Label>("");
    toolbar->add_widget(std::move(spacer), 1.0f);
    toolbar->add_widget(std::move(theme_toggle));
    toolbar->add_widget(std::move(theme_combo));

    root->add_widget(std::move(toolbar));

    auto debug_stats_widget = [weak_window = std::weak_ptr(window)]() {
        return ui::vbox()
            .add(ui::checkbox(_("Show Debug Frames")).on_toggle([weak_window](bool checked) {
                svision3::Widget::debug_show_frames = checked;
                if (auto window = weak_window.lock()) {
                    window->request_redraw();
                }
            }))
            .add(ui::checkbox(_("Show Performance Stats")).on_toggle([weak_window](bool checked) {
                auto window = weak_window.lock();
                if (!window) {
                    return;
                }
                if (checked) {
                    window->reset_statistics();
                    spdlog::set_level(spdlog::level::trace);
                } else {
                    spdlog::set_level(spdlog::level::info);
                }
                window->set_statistics_logging_enabled(checked);
            }))
            .add(ui::checkbox(_("Show Widget Inspector")).on_toggle([weak_window](bool checked) {
                svision3::Widget::debug_show_inspector = checked;
                if (auto window = weak_window.lock()) {
                    window->request_redraw();
                }
            }));
    };

    auto tabs = std::make_unique<svision3::TabWidget>();
    tabs->set_tabs_closable(false);
    tabs->set_tabs_movable(false);
    tabs->set_orientation(svision3::TabOrientation::WestVertical);
    tabs->set_trailing_widget(debug_stats_widget());
    tabs->set_min_tab_width(200.0f);
    auto *tabs_ptr = tabs.get();

    // ── Tab: Main ──────────────────────────────────────────────────────
    auto tab_main = std::make_unique<svision3::VBoxLayout>();
    tab_main->set_margins({20, 20, 20, 20});
    tab_main->set_spacing(12);

    auto plain_label = std::make_unique<svision3::Label>(LOREM_IPSUM);
    plain_label->set_elide(true);
    plain_label->set_shrinkable(true);
    tab_main->add_widget(std::move(plain_label));

    auto rich_label = std::make_unique<svision3::RichLabel>(LOREM_IPSUM_MD);
    rich_label->set_markdown_tooltip(rich_label->text());
    tab_main->add_widget(std::move(rich_label));

    auto cb1 = std::make_unique<svision3::Checkbox>(_("Enable &notifications"));
    cb1->set_checked(true);
    cb1->set_tooltip(_("Toggle desktop notifications (Alt+N)"));
    tab_main->add_widget(std::move(cb1));

    auto cb2 = std::make_unique<svision3::Checkbox>(_("Tri-&state option"));
    cb2->set_tri_state(true);
    cb2->set_check_state(svision3::CheckState::Partial);
    cb2->set_tooltip(_("This checkbox cycles through three states (Alt+S)"));
    tab_main->add_widget(std::move(cb2));

    std::vector<std::string> main_page_style_names;
    for (int i = 0; i < svision3::theme_style_count; i++) {
        main_page_style_names.push_back(
            svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i)));
    }

    auto combo = std::make_shared<svision3::Combobox>(main_page_style_names);
    combo->set_selected(static_cast<int>(current_style));
    combo->set_tooltip(_("Select a theme style"));
    combo->on_change = [&app, weak_window = std::weak_ptr(window)](int index) {
        current_style = static_cast<svision3::ThemeStyle>(index);
        if (auto window = weak_window.lock()) {
            apply_theme(app, window.get());
        }
    };
    svision3::Theme::add_theme_observer([combo_ref =
                                             std::weak_ptr(combo)](const svision3::Theme &theme) {
        auto combo = combo_ref.lock();
        if (!combo) {
            return;
        }
        int selected = -1;
        for (int i = 0; i < svision3::theme_style_count; i++) {
            if (theme.name == svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i))) {
                selected = i;
                break;
            }
        }
        if (selected != -1) {
            combo->set_selected(selected);
        } else {
            combo->set_selected(svision3::theme_style_count); // "Other"
        }
    });
    tab_main->add_widget(std::move(combo));

    auto rb_light = std::make_unique<svision3::RadioButton>(_("&Light"), scheme_group);
    rb_light->set_tooltip(_("Light color scheme (Alt+L)"));
    auto rb_dark = std::make_unique<svision3::RadioButton>(_("&Dark"), scheme_group);
    rb_dark->set_tooltip(_("Dark color scheme (Alt+D)"));
    scheme_group.select(rb_light.get());
    scheme_group.on_change = [&app, weak_window = std::weak_ptr(window)](int index) {
        constexpr svision3::ColorScheme schemes[] = {svision3::ColorScheme::Light,
                                                     svision3::ColorScheme::Dark};
        current_scheme = schemes[index];
        if (auto window = weak_window.lock()) {
            apply_theme(app, window.get());
        }
    };
    tab_main->add_widget(std::move(rb_light));
    tab_main->add_widget(std::move(rb_dark));

    auto progress = std::make_unique<svision3::ProgressBar>();
    auto *progress_ptr = progress.get();
    progress->set_value(0.0f);
    progress->set_tooltip("0%");
    tab_main->add_widget(std::move(progress));

    auto repeat_row = std::make_unique<svision3::HBoxLayout>();
    repeat_row->set_spacing(10);
    auto repeat_btn = std::make_unique<svision3::Button>(_("Auto &repeat"));
    repeat_btn->set_auto_repeat(true, 1.0f, 0.2f);
    repeat_btn->set_markdown_tooltip(_("Auto repeat button, every _second_"));
    auto repeat_label = std::make_unique<svision3::Label>(_("Count: 0"));
    auto *repeat_label_ptr = repeat_label.get();
    static int repeat_count = 0;
    auto repeat_action = [repeat_label_ptr] {
        repeat_count++;
        repeat_label_ptr->set_text(fmt::format(fmt::runtime(_("Count: {}")), repeat_count));
    };
    repeat_btn->set_command(autoclick_cmd);

    auto open_icon_btn = std::make_unique<svision3::Button>(_("&Open"));
    auto icon = app.load_icon(XDG::IconActions::documentOpen, 16);
    auto directory_icon = app.load_icon(XDG::IconMimeTypes::inodeDirectory, 16);
    if (icon) {
        open_icon_btn->set_icon(icon);
    }
    open_icon_btn->set_tooltip(_("Open file"));

    auto open_menu = std::make_shared<svision3::Menu>();
    auto open_file_cmd = svision3::Command::create(_("Open File"), open_action);
    open_file_cmd->set_icon(XDG::IconActions::documentOpen);
    open_menu->add_action(open_file_cmd);
    auto open_document_cmd =
        svision3::Command::create(_("Open Document"), [] { spdlog::info("Menu: Open Document"); });
    open_document_cmd->set_icon(XDG::IconActions::documentOpen);
    open_menu->add_action(open_document_cmd);
    auto open_image_cmd =
        svision3::Command::create(_("Open Image"), [] { spdlog::info("Menu: Open Image"); });
    open_image_cmd->set_icon(XDG::IconMimeTypes::imageXGeneric);
    open_menu->add_action(open_image_cmd);
    open_icon_btn->set_menu(open_menu);

    auto toggle_btn = std::make_unique<svision3::Button>(_("Toggle me"));
    toggle_btn->set_checkable(true);
    toggle_btn->on_toggle = [](bool checked) { spdlog::info("Button toggled: {}", checked); };

    autoclick_cmd->set_execute_func(repeat_action);
    autoclick_cmd->set_shortcut("F4");
    autoclick_cmd->set_tooltip(_("Press F4"));
    repeat_btn->add_command(autoclick_cmd);

    repeat_row->add_widget(std::move(repeat_btn));
    repeat_row->add_widget(std::move(open_icon_btn));
    repeat_row->add_widget(std::move(toggle_btn));
    repeat_row->add_widget(std::move(repeat_label), 1);
    tab_main->add_widget(std::move(repeat_row));

    auto scrollbar = std::make_unique<svision3::Scrollbar>();
    scrollbar->set_range(0, 100);
    scrollbar->set_step_small(5);
    scrollbar->set_step_page(20);
    scrollbar->set_value(50);
    auto *scrollbar_ptr = scrollbar.get();
    auto scrollbar_label = std::make_unique<svision3::Label>(_("Scroll: 50"));
    auto *scrollbar_label_ptr = scrollbar_label.get();
    scrollbar->on_change = [scrollbar_label_ptr](float v) {
        scrollbar_label_ptr->set_text(fmt::format(fmt::runtime(_("Scroll: {:.0f}")), v));
    };
    tab_main->add_widget(std::move(scrollbar));
    tab_main->add_widget(std::move(scrollbar_label));

    auto platform_label =
        std::make_unique<svision3::Label>(fmt::format(fmt::runtime(_("Platform: {} | Painter: {}")),
                                                      app.platform_name(), window->painter_name()));
    // Capture the raw pointer while platform_label still owns the Label; the move
    // into the layout must come AFTER, or .get() would return a moved-from pointer.
    window->on_scale_changed = [&app, weak_window = std::weak_ptr(window),
                                platform_label = platform_label.get()](float scale) {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        auto text = fmt::format(fmt::runtime(_("Platform: {} | Painter: {} | DPI scale: {:.3f}")),
                                app.platform_name(), window->painter_name(), scale);
        platform_label->set_text(text);
    };
    tab_main->add_widget(std::move(platform_label));

    // ── Tab: Inputs ────────────────────────────────────────────────────
    auto tab_inputs = std::make_unique<svision3::VBoxLayout>();
    tab_inputs->set_margins({20, 20, 20, 20});
    tab_inputs->set_spacing(12);

    // Label buddy: Alt+U focuses the username input
    auto username_row = std::make_unique<svision3::HBoxLayout>();
    username_row->set_spacing(8);
    auto *username_input = new svision3::LineInput(_("Enter username"));
    auto username_label = std::make_unique<svision3::Label>(_("&Username:"));
    username_label->set_buddy(username_input);
    username_row->add_widget(std::move(username_label));
    username_row->add_widget(std::unique_ptr<svision3::LineInput>(username_input), 1);
    tab_inputs->add_widget(std::move(username_row));

    auto input1 = std::make_unique<svision3::LineInput>(_("Regular input"));
    tab_inputs->add_widget(std::move(input1));

    auto input2 = std::make_unique<svision3::LineInput>(_("Password input"));
    input2->set_password_mode(true);
    tab_inputs->add_widget(std::move(input2));

    auto input3 = std::make_unique<svision3::LineInput>(_("Read-only input"));
    input3->set_text(_("This text cannot be edited"));
    input3->set_read_only(true);
    tab_inputs->add_widget(std::move(input3));

    auto input4 = std::make_unique<svision3::LineInput>(_("Numbers only (Blocking)"));
    input4->set_validator([](std::string const &text, auto &) {
        return std::regex_match(text, std::regex("[0-9]*"));
    });
    input4->set_validation_mode(svision3::LineInput::ValidationMode::Block);
    tab_inputs->add_widget(std::move(input4));

    auto email_row = std::make_unique<svision3::HBoxLayout>();
    email_row->set_spacing(10);

    auto input5 = std::make_unique<svision3::LineInput>(_("Email address (Visual)"));
    auto *input5_ptr = input5.get();
    input5->set_validator([](std::string const &text, auto &) {
        if (text.empty()) {
            return true;
        }
        static const std::regex email_regex(R"([a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,})");
        return std::regex_match(text, email_regex);
    });
    input5->set_validation_mode(svision3::LineInput::ValidationMode::Notify);

    auto status_label = std::make_unique<svision3::Label>(_("Empty"));
    auto *status_ptr = status_label.get();
    status_ptr->set_background_color(svision3::Theme::current().palette.warning);

    input5->on_change = [input5_ptr, status_ptr](std::string const &s, auto &input) {
        auto const &palette = svision3::Theme::current().palette;
        if (s.empty()) {
            status_ptr->set_text(_("Empty"));
            status_ptr->set_background_color(palette.warning);
        } else if (input.is_valid()) {
            status_ptr->set_text(_("Valid"));
            status_ptr->set_background_color(palette.success);
        } else {
            status_ptr->set_text(_("Invalid"));
            status_ptr->set_background_color(palette.error);
        }
    };

    email_row->add_widget(std::move(input5), 1);
    email_row->add_widget(std::move(status_label));
    tab_inputs->add_widget(std::move(email_row));

    auto slider_row = std::make_unique<svision3::HBoxLayout>();
    slider_row->set_spacing(10);

    static int auto_progress_timer = 0;

    // add<T>() hands back a weak_ptr. lock() it for the immediate setup, but
    // capture the weak_ptr itself in the callback below: that callback lives on
    // the slider, which the same layout owns alongside the label, so a shared
    // capture of either would be a cycle.
    auto slider_ref = slider_row->add<svision3::Slider>(1);
    auto slider_val_ref = slider_row->add<svision3::Label>();

    auto slider = slider_ref.lock();
    slider->set_range(0, 100);
    slider_val_ref.lock()->set_text(fmt::format("{:.0f}%", slider->value()));

    slider->set_on_change([progress_ptr, slider_val_ref,
                           weak_window = std::weak_ptr(window)](svision3::Slider &, float v) {
        if (auto_progress_timer != 0) {
            if (auto window = weak_window.lock()) {
                window->stop_timer(auto_progress_timer);
            }
            auto_progress_timer = 0;
        }
        progress_ptr->set_value(v / 100.0f);
        progress_ptr->set_tooltip(fmt::format("{:.0f}%", v));
        if (auto slider_val = slider_val_ref.lock()) {
            slider_val->set_text(fmt::format("{:.0f}%", v));
        }
    });

    // We need to capture the timer ID to stop it if the user interacts with the slider

    tab_inputs->add_widget(std::move(slider_row));

    auto inputs_spacer = std::make_unique<svision3::Label>("");
    tab_inputs->add_widget(std::move(inputs_spacer), 1);

    // ── Tab: Icon Grid ──────────────────────────────────────────────────
    auto tab_grid = std::make_unique<svision3::VBoxLayout>();
    tab_grid->set_margins({20, 20, 20, 20});
    tab_grid->set_spacing(12);

    auto grid_model =
        std::make_shared<svision3::StandardIconModel>(std::vector<svision3::StandardIconItem>{
            {.text = _("Folder"), .icon_name = XDG::IconMimeTypes::inodeDirectory},
            {.text = _("Document"), .icon_name = XDG::IconMimeTypes::textXGeneric},
            {.text = _("Image"), .icon_name = XDG::IconMimeTypes::imageXGeneric},
            {.text = _("Audio"), .icon_name = XDG::IconMimeTypes::audioXGeneric},
            {.text = _("Video"), .icon_name = XDG::IconMimeTypes::videoXGeneric},
            {.text = _("Archive"), .icon_name = XDG::IconMimeTypes::applicationXArchive},
            {.text = _("Executable"), .icon_name = XDG::IconMimeTypes::applicationXExecutable},
            {.text = _("Computer"), .icon_name = XDG::IconDevices::computer},
            {.text = _("Harddisk"), .icon_name = XDG::IconDevices::driveHarddisk},
            {.text = _("Removable"), .icon_name = XDG::IconDevices::driveRemovableMedia},
            {.text = _("Keyboard"), .icon_name = XDG::IconDevices::inputKeyboard},
            {.text = _("Mouse"), .icon_name = XDG::IconDevices::inputMouse},
            {.text = _("Game"), .icon_name = XDG::IconDevices::inputGaming},
            {.text = _("Calculator"), .icon_name = XDG::IconApplications::accessoriesCalculator},
            {.text = _("Editor"), .icon_name = XDG::IconApplications::accessoriesTextEditor},
            {.text = _("Terminal"), .icon_name = XDG::IconApplications::utilitiesTerminal},
            {.text = _("Browser"), .icon_name = XDG::IconApplications::internetWebBrowser},
            {.text = _("System"), .icon_name = XDG::IconApplications::preferencesSystem},
            {.text = _("Error"), .icon_name = XDG::IconStatus::dialogError},
            {.text = _("Warning"), .icon_name = XDG::IconStatus::dialogWarning},
            {.text = _("Info"), .icon_name = XDG::IconStatus::dialogInformation},
            {.text = _("Question"), .icon_name = XDG::IconStatus::dialogQuestion},
        });

    auto grid = std::make_unique<svision3::IconGrid>(grid_model);
    auto *grid_ptr = grid.get();
    grid->on_selection_changed = [](std::set<size_t> const &indices) {
        if (indices.empty()) {
            spdlog::info("Icon Grid selection cleared");
        } else {
            spdlog::info("Icon Grid selected: {} item(s)", indices.size());
            for (auto i : indices) {
                spdlog::info("  - index {}", i);
            }
        }
    };

    auto grid_controls = std::make_unique<svision3::HBoxLayout>();
    grid_controls->set_spacing(10);
    grid_controls->add<svision3::Label>().lock()->set_text(_("Icon Size:"));

    auto size_slider_ref = grid_controls->add<svision3::Slider>(1);
    auto size_label_ref = grid_controls->add<svision3::Label>();

    size_slider_ref.lock()->set_range(16, 256).set_value(48);
    size_label_ref.lock()->set_text("48px");

    size_slider_ref.lock()->set_on_change([grid_ptr, size_label_ref](svision3::Slider &, float v) {
        auto size = static_cast<int>(v);
        grid_ptr->set_icon_size(size);
        if (auto size_label = size_label_ref.lock()) {
            size_label->set_text(fmt::format(fmt::runtime(_("{}px")), size));
        }
    });

    auto scaling_cb = std::make_unique<svision3::Checkbox>(_("Scale Icons"));
    scaling_cb->on_toggle = [grid_ptr](bool checked) { grid_ptr->set_scale_icons(checked); };
    grid_controls->add_widget(std::move(scaling_cb));

    tab_grid->add_widget(std::move(grid_controls));
    tab_grid->add_widget(std::move(grid), 1);

    // ── Tab: Songs ─────────────────────────────────────────────────────
    auto tab3 = std::make_unique<svision3::VBoxLayout>();
    tab3->set_margins({20, 20, 20, 20});
    tab3->set_spacing(12);

    auto songs_adapter = std::make_shared<svision3::StringListModel>(beatlesSongs);

    auto filter_adapter = std::make_shared<svision3::FilterAdapter>(songs_adapter);
    filter_adapter->set_simulated_delay_ms(10);

    auto filter_row = std::make_unique<svision3::HBoxLayout>();
    filter_row->set_spacing(8);

    auto filter_input = std::make_unique<svision3::LineInput>(_("Filter songs..."));
    filter_input->set_tooltip(_("Type to filter the song list"));
    filter_input->on_change = [filter_adapter](std::string const &text, auto &) {
        filter_adapter->set_filter(text);
    };
    filter_row->add_widget(std::move(filter_input), 1);

    auto delay_spin = std::make_unique<svision3::SpinBox>(10, 0, 200, 5);
    delay_spin->on_change = [filter_adapter](int val, svision3::SpinBox &) {
        filter_adapter->set_simulated_delay_ms(val);
    };
    delay_spin->set_tooltip(_("Simulated delay per item (ms)"));
    auto delay_label = std::make_unique<svision3::Label>(_("Delay (ms):"));
    delay_label->set_buddy(delay_spin.get());
    filter_row->add_widget(std::move(delay_label));
    filter_row->add_widget(std::move(delay_spin));

    tab3->add_widget(std::move(filter_row));

    auto filter_progress = std::make_unique<svision3::ProgressBar>();
    auto *filter_progress_ptr = filter_progress.get();
    filter_progress->set_visible(false);
    tab3->add_widget(std::move(filter_progress));

    filter_adapter->on_progress = [filter_progress_ptr,
                                   weak_window = std::weak_ptr(window)](float progress) {
        if (progress < 0.0f) {
            filter_progress_ptr->set_visible(false);
        } else {
            filter_progress_ptr->set_visible(true);
            filter_progress_ptr->set_value(progress);
        }
        if (auto window = weak_window.lock()) {
            window->request_redraw();
        }
    };

    auto songs_list = std::make_unique<svision3::ListView>(filter_adapter);
    songs_list->set_alternating_row_colors(true);
    songs_list->set_multi_select(true);
    songs_list->on_selection_changed = [filter_adapter](std::optional<size_t> idx) {
        if (idx) {
            auto src = filter_adapter->source_index(*idx);
            spdlog::info("Selected: [{}] {}", src ? *src : SIZE_MAX,
                         filter_adapter->cell_text(*idx, 0));
        }
    };
    tab3->add_widget(std::move(songs_list), 1);

    // ── Tab: Table ──────────────────────────────────────────────────────
    auto tab4 = std::make_unique<svision3::VBoxLayout>();
    tab4->set_margins({20, 20, 20, 20});
    tab4->set_spacing(12);

    auto table_model = std::make_shared<svision3::StringTableModel>(
        std::vector<std::string>{_("Song"), _("Album"), _("Year"), _("Duration")},
        beatlesSongsLength);

    auto table = std::make_unique<svision3::TableView>(table_model);
    auto *table_ptr = table.get();
    table->set_alternating_row_colors(true);
    table->set_multi_select(true);
    table->set_column_width(0, 220.0f);
    table->set_column_width(1, 140.0f);
    table->set_column_width(2, 60.0f);
    table->set_column_width(3, 80.0f);
    table->on_selection_changed = [table_model](std::optional<size_t> row) {
        if (row) {
            spdlog::info("Table: {} - {}", table_model->cell_text(*row, 0),
                         table_model->cell_text(*row, 1));
        }
    };

    auto table_toggle_row = std::make_unique<svision3::HBoxLayout>();
    auto header_toggle = std::make_unique<svision3::Checkbox>(_("Show Header"));
    header_toggle->set_checked(true);
    header_toggle->on_toggle = [table_ptr](bool checked) { table_ptr->set_show_header(checked); };
    table_toggle_row->add_widget(std::move(header_toggle));
    tab4->add_widget(std::move(table_toggle_row));

    tab4->add_widget(std::move(table), 1);

    // ── Tab: Editor ─────────────────────────────────────────────────────
    auto tab5 = std::make_unique<svision3::VBoxLayout>();
    tab5->set_margins({20, 20, 20, 20});
    tab5->set_spacing(12);

    auto editor_toolbar = std::make_unique<svision3::HBoxLayout>();
    editor_toolbar->set_spacing(8);

    auto open_btn = std::make_unique<svision3::Button>(_("Open..."));
    open_btn->set_tooltip(_("Open a text file (F3)"));
    open_btn->set_command(open_menu_cmd);
    editor_toolbar->add_widget(std::move(open_btn));

    auto save_btn = std::make_unique<svision3::Button>(_("Save As..."));
    save_btn->set_tooltip(_("Save the file (Ctrl+S)"));
    save_btn->set_command(save_cmd);
    editor_toolbar->add_widget(std::move(save_btn));

    auto choose_dir_btn = std::make_unique<svision3::Button>(_("Choose Directory..."));
    if (directory_icon) {
        choose_dir_btn->set_icon(directory_icon);
    }
    choose_dir_btn->set_tooltip(_("Choose a directory"));
    choose_dir_btn->on_click = [use_native_cb, weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        svision3::DirectoryDialog(window.get())
            .title(_("Choose Directory"))
            .use_native(use_native_cb->checked())
            .choose()
            .then([](auto path) {
                if (path) {
                    spdlog::info("Directory chosen: {}", *path);
                } else {
                    spdlog::info("Directory dialog cancelled");
                }
            });
    };
    editor_toolbar->add_widget(std::move(choose_dir_btn));

    editor_toolbar->add_widget(std::unique_ptr<svision3::Checkbox>(use_native_cb));

    auto toolbar_spacer = std::make_unique<svision3::Label>("");
    editor_toolbar->add_widget(std::move(toolbar_spacer), 1);

    tab5->add_widget(std::move(editor_toolbar));
    tab5->add_widget(std::unique_ptr<svision3::TextEdit>(editor), 1);

    // ── Tab 6: Tree ───────────────────────────────────────────────────────
    auto tab_tree = std::make_unique<svision3::VBoxLayout>();
    tab_tree->set_margins({20, 20, 20, 20});
    tab_tree->set_spacing(12);

    auto tree_data = std::vector<svision3::TreeNode>{
        svision3::TreeNode{
            .text = "Documents",
            .children =
                {
                    svision3::TreeNode{.text = "resume.pdf"},
                    svision3::TreeNode{.text = "cover_letter.pdf"},
                    svision3::TreeNode{
                        .text = "Projects",
                        .children =
                            {
                                svision3::TreeNode{.text = "svision"},
                                svision3::TreeNode{.text = "toolkit"},
                                svision3::TreeNode{.text = "web"},
                            },
                        .expanded = true,
                    },
                },
            .expanded = true,
        },
        svision3::TreeNode{
            .text = "Music",
            .children =
                {
                    svision3::TreeNode{
                        .text = "Beatles",
                        .children =
                            {
                                svision3::TreeNode{.text = "Abbey Road"},
                                svision3::TreeNode{.text = "Revolver"},
                                svision3::TreeNode{.text = "Sgt. Pepper's"},
                            },
                    },
                    svision3::TreeNode{.text = "Pink Floyd"},
                    svision3::TreeNode{.text = "Queen"},
                },
        },
        svision3::TreeNode{
            .text = "Pictures",
            .children =
                {
                    svision3::TreeNode{
                        .text = "2024",
                        .children =
                            {
                                svision3::TreeNode{.text = "vacation.jpg"},
                                svision3::TreeNode{.text = "family.png"},
                            },
                    },
                    svision3::TreeNode{.text = "2025"},
                },
        },
        svision3::TreeNode{
            .text = "Downloads",
            .children =
                {
                    svision3::TreeNode{.text = "archive.tar.gz"},
                    svision3::TreeNode{.text = "installer.dmg"},
                },
        },
    };

    auto tree_model = std::make_shared<svision3::SimpleTreeModel>(tree_data);
    auto tree = std::make_unique<svision3::TreeView>(tree_model);
    tree->set_alternating_row_colors(true);
    tree->set_multi_select(true);
    tree->on_selection_changed = [tree_model](int idx) {
        if (idx >= 0 && idx < tree_model->root_count()) {
            spdlog::info("Tree selected: {}", tree_model->root_at(idx).text);
        }
    };
    tab_tree->add_widget(std::move(tree), 1);

    // ── Tab: Preview (Markdown / HTML live editor) ─────────────────────
    static constexpr float PREVIEW_DELAY_SEC = 5.0f;

    auto preview_html = new svision3::HtmlView();
    preview_html->set_draw_frame(false);
    preview_html->set_css(GITHUB_MARKDOWN_CSS_LIGHT, GITHUB_MARKDOWN_CSS_DARK);
    preview_html->set_markdown(PREVIEW_DEFAULT_MD);
    preview_html->on_link_click = [](std::string const &url) {
        spdlog::info("Preview link clicked: {}", url);
    };

    auto preview_scroll = std::make_unique<svision3::ScrollArea>();
    preview_scroll->set_content(std::unique_ptr<svision3::HtmlView>(preview_html));

    auto preview_editor = new svision3::TextEdit();
    preview_editor->set_frame(false);
    preview_editor->set_text(PREVIEW_DEFAULT_MD);

    auto preview_columns = std::make_unique<svision3::Splitter>(svision3::Orientation::Horizontal);
    preview_columns->add_child(std::unique_ptr<svision3::TextEdit>(preview_editor));
    preview_columns->add_child(std::move(preview_scroll));

    auto preview_progress = new svision3::ProgressBar();
    preview_progress->set_visible(false);

    auto preview_mode_group = std::make_shared<svision3::RadioGroup>();
    auto preview_is_markdown = std::make_shared<bool>(true);
    auto preview_pending = std::make_shared<bool>(false);
    auto preview_last_edit =
        std::make_shared<std::chrono::steady_clock::time_point>(std::chrono::steady_clock::now());

    auto apply_preview = [preview_html, preview_editor, preview_is_markdown]() {
        if (*preview_is_markdown) {
            preview_html->set_markdown(preview_editor->text());
        } else {
            preview_html->set_html(preview_editor->text());
        }
    };

    preview_editor->on_change = [preview_pending, preview_last_edit, preview_progress,
                                 weak_window = std::weak_ptr(window)]() {
        *preview_last_edit = std::chrono::steady_clock::now();
        if (!*preview_pending) {
            *preview_pending = true;
            preview_progress->set_visible(true);
            preview_progress->set_value(0.0f);
            if (auto window = weak_window.lock()) {
                window->request_redraw("preview pending");
            }
        }
    };

    window->start_timer(0.25f, [preview_pending, preview_last_edit, preview_progress, apply_preview,
                                weak_window = std::weak_ptr(window)]() {
        if (!*preview_pending) {
            return;
        }
        auto elapsed =
            std::chrono::duration<float>(std::chrono::steady_clock::now() - *preview_last_edit)
                .count();
        preview_progress->set_value(std::min(elapsed / PREVIEW_DELAY_SEC, 1.0f));
        if (elapsed >= PREVIEW_DELAY_SEC) {
            *preview_pending = false;
            preview_progress->set_visible(false);
            apply_preview();
            if (auto window = weak_window.lock()) {
                window->request_redraw("preview done");
            }
        }
    });

    preview_mode_group->on_change = [preview_is_markdown, preview_pending, preview_progress,
                                     preview_editor, apply_preview](int index) {
        *preview_is_markdown = (index == 0);
        *preview_pending = false;
        preview_progress->set_visible(false);
        preview_editor->set_text(*preview_is_markdown ? PREVIEW_DEFAULT_MD : PREVIEW_DEFAULT_HTML);
        apply_preview();
    };

    auto rb_md = std::make_unique<svision3::RadioButton>(_("Markdown"), *preview_mode_group);
    auto rb_html_mode = std::make_unique<svision3::RadioButton>(_("HTML"), *preview_mode_group);
    preview_mode_group->select(rb_md.get());

    auto github_css_cb = std::make_unique<svision3::Checkbox>(_("Use GitHub CSS"));
    github_css_cb->set_checked(true);
    github_css_cb->on_toggle = [preview_html, apply_preview](bool checked) {
        if (checked) {
            preview_html->set_css(GITHUB_MARKDOWN_CSS_LIGHT, GITHUB_MARKDOWN_CSS_DARK);
        } else {
            preview_html->set_css("", "");
        }
        apply_preview();
    };

    auto preview_bottom = std::make_unique<svision3::HBoxLayout>();
    preview_bottom->set_margins({4, 8, 4, 8});
    preview_bottom->set_spacing(16);
    preview_bottom->add_widget(std::move(rb_md));
    preview_bottom->add_widget(std::move(rb_html_mode));
    preview_bottom->add_widget(std::move(github_css_cb));

    auto tab_preview = std::make_unique<svision3::VBoxLayout>();
    tab_preview->set_margins({0, 0, 0, 0});
    tab_preview->set_spacing(0);
    tab_preview->add_widget(std::move(preview_columns), 1);
    tab_preview->add_widget(std::unique_ptr<svision3::ProgressBar>(preview_progress));
    tab_preview->add_widget(std::move(preview_bottom));
    // ── Tab: Tabs (Orientations) ────────────────────────────────────────
    auto tab6 = std::make_unique<svision3::VBoxLayout>();
    tab6->set_margins({0, 0, 0, 0});
    tab6->set_spacing(0);
    auto make_plus = []() {
        auto b = std::make_unique<svision3::Button>("+");
        b->set_flat(true);
        b->set_focusable(false);
        b->set_padding({2, 8, 2, 8});
        return b;
    };
    auto make_close = []() {
        auto b = std::make_unique<svision3::Button>("x");
        b->set_flat(true);
        b->set_focusable(false);
        b->set_padding({2, 8, 2, 8});
        b->set_background_color(svision3::Color::rgb(1.0f, 0.8f, 0.8f));
        return b;
    };

    auto south_tabs = std::make_unique<svision3::TabWidget>();
    south_tabs->set_orientation(svision3::TabOrientation::South);
    south_tabs->set_leading_widget(make_plus());
    south_tabs->set_trailing_widget(make_close());
    for (int i = 1; i <= 5; ++i) {
        auto label = std::make_unique<svision3::Label>(
            fmt::format(fmt::runtime(_("South Tab {} Content")), i));
        label->set_alignment(svision3::Alignment::Center);
        label->set_background_color(svision3::Color::rgb(1.0f, 1.0f - i * 0.1f, 1.0f - i * 0.1f));
        south_tabs->add_tab(fmt::format(fmt::runtime(_("South {}")), i), std::move(label));
    }

    auto side_row = std::make_unique<svision3::HBoxLayout>();
    side_row->set_margins({0, 0, 0, 0});
    side_row->set_spacing(0);

    auto west_tabs = std::make_unique<svision3::TabWidget>();
    west_tabs->set_orientation(svision3::TabOrientation::West);
    west_tabs->set_leading_widget(make_plus());
    west_tabs->set_trailing_widget(make_close());
    for (int i = 1; i <= 5; ++i) {
        auto label = std::make_unique<svision3::Label>(
            fmt::format(fmt::runtime(_("West Tab {} Content")), i));
        label->set_alignment(svision3::Alignment::Center);
        label->set_background_color(svision3::Color::rgb(1.0f - i * 0.1f, 1.0f, 1.0f - i * 0.1f));
        west_tabs->add_tab(fmt::format(fmt::runtime(_("West {}")), i), std::move(label));
    }

    auto east_tabs = std::make_unique<svision3::TabWidget>();
    east_tabs->set_orientation(svision3::TabOrientation::East);
    east_tabs->set_leading_widget(make_plus());
    east_tabs->set_trailing_widget(make_close());
    for (int i = 1; i <= 5; ++i) {
        auto label = std::make_unique<svision3::Label>(
            fmt::format(fmt::runtime(_("East Tab {} Content")), i));
        label->set_alignment(svision3::Alignment::Center);
        label->set_background_color(svision3::Color::rgb(1.0f - i * 0.1f, 1.0f - i * 0.1f, 1.0f));
        east_tabs->add_tab(fmt::format(fmt::runtime(_("East {}")), i), std::move(label));
    }

    side_row->add_widget(std::move(west_tabs), 1, svision3::Alignment::Fill);
    side_row->add_widget(std::move(east_tabs), 1, svision3::Alignment::Fill);

    tab6->add_widget(std::move(side_row), 1);
    tab6->add_widget(std::move(south_tabs), 0);

    // ── Tab: Image ───────────────────────────────────────────────────────
    auto tab_image = std::make_unique<svision3::VBoxLayout>();
    tab_image->set_margins({20, 20, 20, 20});

    auto img_widget = std::make_unique<svision3::ImageWidget>();
    img_widget->set_show_checkerboard(true);
    img_widget->load("vampire-riding-a-dinozaur.png");
    auto *img_widget_ptr = img_widget.get();

    auto load_btn = std::make_unique<svision3::Button>(_("Load Image..."));
    if (icon) {
        load_btn->set_icon(icon);
    }
    load_btn->on_click = [img_widget_ptr, use_native_cb, weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        svision3::FileDialog(window.get())
            .title(_("Load Image"))
            .use_native(use_native_cb->checked())
            .open()
            .then([img_widget_ptr](auto path) {
                if (path) {
                    img_widget_ptr->load(*path);
                }
            });
    };
    tab_image->add_widget(std::move(load_btn));

    /*auto scroll = std::make_unique<svision3::ScrollArea>();
    scroll->set_content(std::move(img_widget));
    tab_image->add_widget(std::move(scroll), 1); // Expand to fill tab*/
    tab_image->add_widget(std::move(img_widget), 1);

    tabs->add_tab(_("Main"), std::move(tab_main));
    tabs->add_tab(_("Inputs"), std::move(tab_inputs));
    tabs->add_tab(_("Songs"), std::move(tab3));
    tabs->add_tab(_("Table"), std::move(tab4));
    tabs->add_tab(_("Image"), std::move(tab_image));
    tabs->add_tab(_("Grid"), std::move(tab_grid));
    tabs->add_tab(_("Editor"), std::move(tab5));
    tabs->add_tab(_("Tree"), std::move(tab_tree));
    tabs->add_tab(_("Preview"), std::move(tab_preview));
    tabs->add_tab(_("Tabs"), std::move(tab6));

    root->add_widget(std::move(tabs), 1);

    // ── Button bar ───────────────────────────────────────────────────────
    auto button_bar = std::make_unique<svision3::HBoxLayout>();
    button_bar->set_margins({20, 10, 20, 10});
    button_bar->set_spacing(10);

    auto about_btn = std::make_unique<svision3::Button>(_("About"));
    about_btn->set_enabled(false);
    button_bar->add_widget(std::move(about_btn));

    auto btn_spacer = std::make_unique<svision3::Label>("");
    button_bar->add_widget(std::move(btn_spacer), 1);

    auto toast_btn = std::make_unique<svision3::Button>(_("Toast"));
    toast_btn->on_click = [weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        static const std::optional<svision3::Color> colors[] = {
            svision3::Color::rgb(1.0f, 0.85f, 0.85f), svision3::Color::rgb(0.85f, 1.0f, 0.85f),
            svision3::Color::rgb(0.85f, 0.85f, 1.0f), svision3::Color::rgb(1.0f, 1.0f, 0.85f),
            svision3::Color::rgb(1.0f, 0.85f, 1.0f),  std::nullopt,
        };
        static int count = 0;
        auto title = fmt::format(fmt::runtime(_("Toast #{}")), count++);
        auto builder = svision3::ToastBuilder().title(title).timeout(7);
        auto bg = colors[count % 6];
        if (count % 2 == 0) {
            builder.text(LOREM_IPSUM);
        } else {
            builder.rich_text(LOREM_IPSUM_MD);
        }
        if (bg) {
            builder.background(*bg);
        }
        window->show_toast(builder);
    };
    button_bar->add_widget(std::move(toast_btn));

    auto export_btn = std::make_unique<svision3::Button>(_("Export to JSON"));
    export_btn->on_click = [use_native_cb, weak_window = std::weak_ptr(window)] {
        auto window = weak_window.lock();
        if (!window) {
            return;
        }
        svision3::FileDialog(window.get())
            .title(_("Export Window to JSON"))
            .use_native(use_native_cb->checked())
            .save()
            .then([weak_window](auto path) {
                // The dialog is async, so re-lock rather than reusing the
                // shared_ptr above -- holding that one across the .then would
                // keep the window alive just to serialize it.
                auto window = weak_window.lock();
                if (path && window) {
                    std::ofstream f(*path);
                    if (f) {
                        f << window->to_json().dump(4);
                    }
                }
            });
    };
    button_bar->add_widget(std::move(export_btn));

    auto quit_btn = std::make_unique<svision3::Button>(_("&Quit"));
    quit_btn->on_click = [weak_window = std::weak_ptr(window)] {
        if (auto window = weak_window.lock()) {
            window->close();
        }
    };
    quit_btn->set_tooltip(_("Close the application (Cmd+Q)"));
    button_bar->add_widget(std::move(quit_btn));

    root->add_widget(std::move(button_bar));

    auto status_bar = std::make_unique<svision3::StatusBar>();
    status_bar->add_section("status", _("Ready"));
    status_bar->add_section("progress", _("Connecting...")).appear(250);
    status_bar->add_section("work", _("Processing")).spinner(100);
    status_bar->add_section("pulse", _("Scanning")).pulse(100);
    root->add_widget(std::move(status_bar));

    window->set_root(std::move(root));
    window->resize_to_fit();
    window->relayout();

    if (!screenshot_path.empty()) {
        bool ok = window->save_to_png(screenshot_path);
        spdlog::info("Screenshot saved to '{}': {}", screenshot_path, ok ? "success" : "failed");
        return ok ? 0 : 1;
    }

    window->show();

    auto_progress_timer = window->start_timer(0.25f, [progress_ptr] {
        float v = progress_ptr->value() + 0.01f;
        if (v > 1.0f) {
            v = 0.0f;
        }
        progress_ptr->set_value(v);
        progress_ptr->set_tooltip(std::to_string(static_cast<int>(v * 100)) + "%");
    });

    return app.run();
}
