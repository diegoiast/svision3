// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include <chrono>
#include <fmt/format.h>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <regex>
#include <spdlog/spdlog.h>

#include "declarative.hpp"
#include "github_markdown_css.hpp"
#include "i18n/translate.hpp"
#include "svision3/application.hpp"
#include "svision3/directory_dialog.hpp"
#include "svision3/file_dialog.hpp"
#include "svision3/line_input.hpp"
#include "svision3/message_box.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/xdg_icons.hpp"
#include "svision3/xdg_image_loader.hpp"

namespace demo_i18n {
auto register_local_cataglog() -> void;
};

auto LOREM_IPSUM = "Hello שלום مرحبا  世界 — code 你好 नमस्ते "
                   "☆ ✓ ∑ ∞ ★ français Русский 日本語";

auto LOREM_IPSUM_MD = "**Hello** _שלום_ [مرحبا](https://example.com) 世界 — `code` **你好** _नमस्ते_ "
                      "☆ ✓ ∑ ∞ ★ français Русский 日本語";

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

auto EDITOR_DEFAULT_TEXT = R"(#include <stdio.h>

int main() {
    printf("Hello world\n");
    return 0;
}
)";
#include "BeatesSongs.hpp"

static svision3::ThemeStyle current_style = svision3::ThemeStyle::MacOS;
static svision3::ColorScheme current_scheme = svision3::ColorScheme::Light;
static void apply_theme(svision3::Application &app, svision3::Window *window) {
    svision3::Theme::set_current(svision3::ThemeFactory::create(current_style, current_scheme));
    window->request_redraw();
}

int main(int argc, char *argv[]) {
    svision3::Application app;

    demo_i18n::register_local_cataglog();
    app.set_decoration_mode(svision3::DecorationMode::ThemeCsd);

    std::string screenshot_path;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg.starts_with("--screenshot=")) {
            screenshot_path = arg.substr(13);
        }
    }

#if 1
    if (!app.use_xdg_icons()) {
        auto loader = std::make_unique<svision3::XdgImageLoader>();
        loader->set_theme_path("./themes/Faenza");
        app.set_icon_provider(std::move(loader));
    }
#else
    app.set_icon_provider(std::make_unique<svision3::XdgImageLoader>("Faenza"));
    // app.set_icon_provider(std::make_unique<svision3::XdgImageLoader>("breeze-icons-6.4.0/icons"));
    // app.set_icon_provider(std::make_unique<svision3::XdgImageLoader>("WinXPSVG-plasma5up-scalable-icontheme-blackysgate.de"));
#endif
    current_style = svision3::Theme::detect_system_style();

    auto style_names = std::vector<std::string>{};
    for (int i = 0; i < svision3::theme_style_count; i++) {
        style_names.push_back(svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i)));
    }
    style_names.push_back(_("Other"));
    // Raw pointer for the callbacks below -- see demo1.cpp: several land on
    // Commands the window owns, where a shared capture would be a cycle.
    auto window_owner = app.create_window(_("Declarative Kitchen sink"), {600, 400});
    auto *window = window_owner.get();
    auto platformText = fmt::format(fmt::runtime(_("Platform: {} | Painter: {}")),
                                    app.platform_name(), window->painter_name());
    auto group = ui::radio_group().on_change([&app, window](int index) {
        current_scheme = (index == 0) ? svision3::ColorScheme::Light : svision3::ColorScheme::Dark;
        apply_theme(app, window);
    });
    auto rb_light = ui::radio_button(_("&Light"), group).selected(true);
    auto rb_dark = ui::radio_button(_("&Dark"), group);

    auto toolbar_theme_combo = ui::combobox(style_names).on_change([&app, window](int index) {
        if (index < svision3::theme_style_count) {
            current_style = static_cast<svision3::ThemeStyle>(index);
            apply_theme(app, window);
        }
    });
    auto toolbar_theme_toggle =
        ui::checkbox(_("Light Theme")).on_toggle([&app, window](bool checked) {
            current_scheme = checked ? svision3::ColorScheme::Light : svision3::ColorScheme::Dark;
            apply_theme(app, window);
        });

    auto main_theme_combo = ui::combobox(style_names).on_change([&app, window](int index) {
        if (index < svision3::theme_style_count) {
            current_style = static_cast<svision3::ThemeStyle>(index);
            apply_theme(app, window);
        }
    });

    auto status_bar_elem = ui::status_bar();
    // fixme: naked pointer
    auto status_bar_ptr = status_bar_elem.get();
    status_bar_ptr->add_section("status", _("Ready"));
    status_bar_ptr->add_section("progress", _("Connecting...")).appear(350);
    status_bar_ptr->add_section("work", _("Processing")).spinner(350);
    status_bar_ptr->add_section("pulse", _("Scanning")).pulse(350);

    // Initial state and observer. Element::ref() outlives the .add() that moves
    // each Element into its container -- the container takes over the shared
    // ownership, so these weak_ptrs keep tracking the same widgets.
    auto sync_ui = [t_combo_ref = toolbar_theme_combo.ref(),
                    t_toggle_ref = toolbar_theme_toggle.ref(), m_combo_ref = main_theme_combo.ref(),
                    group, rb_light_ref = rb_light.ref(),
                    rb_dark_ref = rb_dark.ref()](const svision3::Theme &theme) {
        auto t_combo_ptr = t_combo_ref.lock();
        auto t_toggle_ptr = t_toggle_ref.lock();
        auto m_combo_ptr = m_combo_ref.lock();
        auto rb_light_ptr = rb_light_ref.lock();
        auto rb_dark_ptr = rb_dark_ref.lock();
        if (!t_combo_ptr || !t_toggle_ptr || !m_combo_ptr || !rb_light_ptr || !rb_dark_ptr) {
            return;
        }

        auto selected = -1;
        for (auto i = 0; i < svision3::theme_style_count; i++) {
            if (theme.name == svision3::Theme::style_name(static_cast<svision3::ThemeStyle>(i))) {
                selected = i;
                break;
            }
        }
        if (selected == -1) {
            selected = svision3::theme_style_count; // "Other"
        }

        t_combo_ptr->set_selected(selected);
        m_combo_ptr->set_selected(selected);

        auto light = theme.palette.window.luma() > 0.5f;
        t_toggle_ptr->set_checked(light);
        group.group->select(light ? rb_light_ptr.get() : rb_dark_ptr.get());
    };

    sync_ui(svision3::Theme::current());
    svision3::Theme::add_theme_observer(sync_ui);

    // Progress bar needs to be accesed from the lambda, and inserted into the root widget
    // If you move this to be bellow the root widget, code will crash
    auto progressBar = ui::progress_bar();
    auto auto_progress_timer = window->start_timer(0.25f, [progressBar = progressBar.get()] {
        auto v = progressBar->value() + 0.01f;
        if (v > 1.0f) {
            v = 0.0f;
        }
        progressBar->set_value(v);
        progressBar->set_tooltip(std::to_string(static_cast<int>(v * 100)) + "%");
    });

    auto editor = ui::text_edit(EDITOR_DEFAULT_TEXT);
    auto use_native_cb = ui::checkbox(_("Use native dialogs")).checked(true);

    // FIXME: remove this weak reference
    auto use_native_cb_ptr = use_native_cb.get();

    auto table_model = std::make_shared<svision3::StringTableModel>(
        std::vector<std::string>{_("Song"), _("Album"), _("Year"), _("Duration")},
        beatlesSongsLength);

    auto songs_adapter = std::make_shared<svision3::StringListModel>(beatlesSongs);
    auto filter_adapter = std::make_shared<svision3::FilterAdapter>(songs_adapter);
    auto email_stats_label = ui::label(_("Empty"));
    auto filter_progress = ui::progress_bar();
    filter_adapter->set_simulated_delay_ms(10);
    filter_adapter->on_progress = [filter_progress_ptr = filter_progress.get(),
                                   &window](float progress) {
        if (progress < 0.0f) {
            filter_progress_ptr->set_visible(false);
        } else {
            filter_progress_ptr->set_visible(true);
            filter_progress_ptr->set_value(progress);
        }
        window->request_redraw();
    };

    // Just to make the code prettier after clang-format :)
    using STM = svision3::SimpleTreeModel;
    auto tree_model = std::make_shared<STM>(std::vector<svision3::TreeNode>{
        {.text = "Documents",
         .children =
             {
                 {.text = "resume.pdf"},
                 {.text = "cover_letter.pdf"},
                 {.text = "Projects",
                  .children =
                      {
                          {.text = "svision"},
                          {.text = "toolkit"},
                          {.text = "web"},
                      },
                  .expanded = true},
             },
         .expanded = true},
        {.text = "Music",
         .children =
             {
                 {.text = "Beatles",
                  .children =
                      {
                          {.text = "Abbey Road"},
                          {.text = "Revolver"},
                          {.text = "Sgt. Pepper's"},
                      }},
                 {.text = "Pink Floyd"},
                 {.text = "Queen"},
             }},
        {.text = "Pictures",
         .children =
             {
                 {.text = "2024",
                  .children =
                      {
                          {.text = "vacation.jpg"}, {.text = "family.png"},
                          {.text = "cats 1.png"},   {.text = "cats 2.png"},
                          {.text = "cats 3.png"},   {.text = "cats 4.png"},
                          {.text = "cats 5.png"},   {.text = "cats 6.png"},
                          {.text = "cats 7.png"},   {.text = "cats 8.png"},
                          {.text = "cats 9.png"},   {.text = "cats 10.png"},
                          {.text = "cats 11.png"},  {.text = "cats 12.png"},
                          {.text = "cats 13.png"},  {.text = "cats 14.png"},
                          {.text = "cats 15.png"},  {.text = "cats 16.png"},
                          {.text = "cats 17.png"},  {.text = "cats 18.png"},
                          {.text = "cats 19.png"},
                      }},
                 {.text = "2025"},
             }},
        {.text = "Downloads",
         .children =
             {
                 {.text = "archive.tar.gz"},
                 {.text = "installer.dmg"},
             }},
    });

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

    auto repeat_label = ui::label(_("Count: 0"));
    auto repeat_action = [l = repeat_label.get()]() {
        static int count = 0;
        count++;
        l->set_text(fmt::format(fmt::runtime(_("Count: {}")), count));
    };

    auto open_icon = app.load_icon(XDG::IconActions::documentOpen, 16);
    auto directory_icon = app.load_icon(XDG::IconMimeTypes::inodeDirectory, 16);

    // Pointer set after rootWidget is built; safe to capture by ref since both
    // live in main(). The editor tab is always at index 6 in rootWidget.
    static constexpr int editor_tab_index = 6;
    svision3::TabWidget *root_tab_ptr = nullptr;

    auto open_action = [editor = editor.get(), window, &root_tab_ptr]() {
        svision3::FileDialog(window)
            .title(_("Open File"))
            .open()
            .then([editor, &root_tab_ptr](auto path) {
                if (path) {
                    std::ifstream f(*path);
                    if (f) {
                        std::string contents((std::istreambuf_iterator<char>(f)),
                                             std::istreambuf_iterator<char>());
                        editor->set_text(contents);
                        if (root_tab_ptr) {
                            root_tab_ptr->set_tab_tooltip(editor_tab_index, *path);
                        }
                    }
                }
            });
    };

    auto new_cmd = ui::command(_("New"), [] { spdlog::info("Menu: New"); }).shortcut("Std+N");
    auto open_cmd =
        ui::command(_("Open..."), open_action).shortcut("F3").icon(XDG::IconActions::documentOpen);
    auto save_cmd = ui::command(_("Save"), [] { spdlog::info("Menu: Save"); }).shortcut("Std+S");
    auto exit_cmd = ui::command(_("Exit"), [&window] {
                        window->close();
                    }).icon(XDG::IconActions::applicationExit);
    auto export_cmd = ui::command(_("Export JSON"), [window, use_native_cb_ptr] {
        svision3::FileDialog(window)
            .title(_("Export Window to JSON"))
            .use_native(use_native_cb_ptr->checked())
            .save()
            .then([window](auto path) {
                if (path) {
                    std::ofstream f(*path);
                    if (f) {
                        f << window->to_json().dump(4);
                    }
                }
            });
    });
    auto undo_cmd = ui::command(_("Undo"), [] { spdlog::info("Menu: Undo"); }).shortcut("Std+Z");
    auto redo_cmd = ui::command(_("Redo"), [] { spdlog::info("Menu: Redo"); }).shortcut("Std+Y");

    window->add_command(new_cmd);
    window->add_command(open_cmd);
    window->add_command(save_cmd);
    window->add_command(export_cmd);
    window->add_command(exit_cmd);
    window->add_command(undo_cmd);
    window->add_command(redo_cmd);

    auto make_plus = []() {
        return ui::button("+").flat(true).focusable(false).padding({2, 8, 2, 8});
    };
    auto make_close = []() {
        return ui::button("x")
            .flat(true)
            .focusable(false)
            .padding({2, 8, 2, 8})
            .background_color(svision3::Color::rgb(1.0f, 0.8f, 0.8f));
    };

    // ── Preview tab setup ─────────────────────────────────────────────
    static constexpr float PREVIEW_DELAY_SEC = 5.0f;

    auto preview_html_elem = ui::html_view().frame(false);
    auto *preview_html_ptr = preview_html_elem.get();
    preview_html_ptr->set_css(GITHUB_MARKDOWN_CSS_LIGHT, GITHUB_MARKDOWN_CSS_DARK);
    preview_html_ptr->set_markdown(PREVIEW_DEFAULT_MD);
    preview_html_ptr->on_link_click = [](std::string const &url) {
        spdlog::info("Preview link: {}", url);
    };

    auto preview_editor_elem = ui::text_edit(PREVIEW_DEFAULT_MD).frame(false);
    auto *preview_editor_ptr = preview_editor_elem.get();

    auto preview_progress_elem = ui::progress_bar();
    auto *preview_progress_ptr = preview_progress_elem.get();
    preview_progress_ptr->set_visible(false);

    auto preview_is_markdown = std::make_shared<bool>(true);
    auto preview_pending = std::make_shared<bool>(false);
    auto preview_last_edit =
        std::make_shared<std::chrono::steady_clock::time_point>(std::chrono::steady_clock::now());

    auto apply_preview = [preview_html_ptr, preview_editor_ptr, preview_is_markdown]() {
        if (*preview_is_markdown) {
            preview_html_ptr->set_markdown(preview_editor_ptr->text());
        } else {
            preview_html_ptr->set_html(preview_editor_ptr->text());
        }
    };

    preview_editor_ptr->on_change = [preview_pending, preview_last_edit, preview_progress_ptr,
                                     window]() {
        *preview_last_edit = std::chrono::steady_clock::now();
        if (!*preview_pending) {
            *preview_pending = true;
            preview_progress_ptr->set_visible(true);
            preview_progress_ptr->set_value(0.0f);
            window->request_redraw("preview pending");
        }
    };

    window->start_timer(
        0.25f, [preview_pending, preview_last_edit, preview_progress_ptr, apply_preview, window]() {
            if (!*preview_pending) {
                return;
            }
            auto elapsed =
                std::chrono::duration<float>(std::chrono::steady_clock::now() - *preview_last_edit)
                    .count();
            preview_progress_ptr->set_value(std::min(elapsed / PREVIEW_DELAY_SEC, 1.0f));
            if (elapsed >= PREVIEW_DELAY_SEC) {
                *preview_pending = false;
                preview_progress_ptr->set_visible(false);
                apply_preview();
                window->request_redraw("preview done");
            }
        });

    auto preview_mode_group =
        ui::radio_group().on_change([preview_is_markdown, preview_pending, preview_progress_ptr,
                                     preview_editor_ptr, apply_preview](int index) {
            *preview_is_markdown = (index == 0);
            *preview_pending = false;
            preview_progress_ptr->set_visible(false);
            preview_editor_ptr->set_text(*preview_is_markdown ? PREVIEW_DEFAULT_MD
                                                              : PREVIEW_DEFAULT_HTML);
            apply_preview();
        });

    auto preview_md_btn = ui::radio_button(_("Markdown"), preview_mode_group);
    auto *preview_md_btn_ptr = preview_md_btn.get();
    auto preview_html_mode_btn = ui::radio_button(_("HTML"), preview_mode_group);
    preview_mode_group.group->select(preview_md_btn_ptr);

    auto github_css_cb =
        ui::checkbox(_("Use GitHub CSS"))
            .checked(true)
            .on_toggle([preview_html_ptr, apply_preview](bool checked) {
                if (checked) {
                    preview_html_ptr->set_css(GITHUB_MARKDOWN_CSS_LIGHT, GITHUB_MARKDOWN_CSS_DARK);
                } else {
                    preview_html_ptr->set_css("", "");
                }
                apply_preview();
            });

    auto preview_tab = ui::vbox()
                           .margins(ui::no_margins())
                           .spacing(ui::no_spacing)
                           .add(ui::hsplit(std::move(preview_editor_elem),
                                           ui::scroll_area(std::move(preview_html_elem))),
                                ui::expand)
                           .add(preview_progress_elem)
                           .add(ui::hbox()
                                    .margins({4, 8, 4, 8})
                                    .spacing(16)
                                    .add(preview_md_btn)
                                    .add(preview_html_mode_btn)
                                    .add(github_css_cb));

    auto debug_stats_widget = [&window]() {
        return ui::vbox()
            .add(ui::checkbox(_("Show debug frames")).on_toggle([&window](auto checked) {
                svision3::Widget::debug_show_frames = checked;
                window->request_redraw();
            }))
            .add(ui::checkbox(_("Show performance stats")).on_toggle([&window](auto checked) {
                if (checked) {
                    window->reset_statistics();
                    spdlog::set_level(spdlog::level::trace);
                } else {
                    spdlog::set_level(spdlog::level::info);
                }
                window->set_statistics_logging_enabled(checked);
            }))
            .add(ui::checkbox(_("Show widget inspector")).on_toggle([&window](auto checked) {
                svision3::Widget::debug_show_inspector = checked;
                window->request_redraw();
            }));
    };

    auto rootWidget =
        ui::tab_widget()
            .orientation(svision3::TabOrientation::WestVertical)
            .trailing_widget(debug_stats_widget())
            .min_tab_width(100)
            .tabs_closable(false)
            .tabs_movable(false)
            .add_tab(
                _("Main"),
                ui::vbox()
                    .add(ui::label(LOREM_IPSUM).tooltip(LOREM_IPSUM).shrinkable(true))
                    .add(ui::rich_label_md(LOREM_IPSUM_MD).markdownToolTip(LOREM_IPSUM_MD))
                    .add(ui::checkbox(_("Enable &notifications"))
                             .tooltip(_("Toggle desktop notifications (Alt+N)"))
                             .checked(true))
                    .add(ui::checkbox(_("Tri-&state option"))
                             .tri_state(true)
                             .tooltip(_("This checkbox cycles through 3 states (Alt+S)"))
                             .checked(true))
                    .add(main_theme_combo)
                    .add(rb_light)
                    .add(rb_dark)
                    .add(progressBar)
                    .add([&]() {
                        return ui::hbox()
                            .margins(ui::no_margins())
                            .add(ui::button(_("Auto &repeat"))
                                     .auto_repeat(true)
                                     .on_click(repeat_action))
                            .add(ui::button(_("Open"))
                                     .icon(open_icon)
                                     .on_click(open_action)
                                     .menu(
                                         ui::menu()
                                             .action(ui::command(_("Open File"), open_action)
                                                         .icon(XDG::IconActions::documentOpen))
                                             .action(
                                                 ui::command(_("Open Document"),
                                                             [] { spdlog::info("Open Document"); })
                                                     .icon(XDG::IconActions::documentOpen))
                                             .action(ui::command(_("Open Image"),
                                                                 [] { spdlog::info("Open Image"); })
                                                         .icon(XDG::IconMimeTypes::imageXGeneric))))
                            .add(ui::button(_("Toggle me"))
                                     .checkable(true)
                                     .on_toggle([](bool checked) {
                                         spdlog::info("Button toggled (declarative): {}", checked);
                                     }))
                            .add(repeat_label);
                    }())
                    .add([&]() {
                        auto l =
                            ui::label(fmt::format(fmt::runtime(_("Platform: {} | Painter: {}")),
                                                  app.platform_name(), window->painter_name()));
                        window->on_scale_changed = [&app, window, lp = l.get()](float scale) {
                            lp->set_text(fmt::format(
                                fmt::runtime(_("Platform: {} | Painter: {} | DPI scale: {:.3f}")),
                                app.platform_name(), window->painter_name(), scale));
                        };
                        return l;
                    }()))
            .add_tab(
                _("Inputs"),
                ui::vbox()
                    .add([&]() {
                        // Label buddy: Alt+U focuses the username input
                        auto username_input = ui::line_input(_("Enter username"));
                        auto *input_ptr = username_input.get();
                        return ui::hbox()
                            .margins(ui::no_margins())
                            .add(ui::label(_("&Username:")).buddy(input_ptr))
                            .add(std::move(username_input), ui::expand);
                    }())
                    .add(ui::line_input(_("Regular input")).show_caps_lock(false))
                    .add(ui::line_input(_("Password")).password_mode(true))
                    .add(ui::line_input().text(_("This text cannot be edited")).read_only(true))
                    .add(ui::line_input(_("Numbers only (blocking)"))
                             .validation_mode(svision3::LineInput::ValidationMode::Block)
                             .validator([](auto &text, auto &) {
                                 return std::regex_match(text, std::regex("[0-9]*"));
                             }))
                    .add(ui::hbox()
                             .margins(ui::no_margins())
                             .add(ui::line_input(_("Email address (visual)"))
                                      .validation_mode(svision3::LineInput::ValidationMode::Notify)
                                      .validator([](auto &text, auto &) {
                                          auto static email_regex = std::regex(
                                              R"([a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,})");
                                          if (text.empty()) {
                                              return true;
                                          }
                                          return std::regex_match(text, email_regex);
                                      })
                                      .on_change([l = email_stats_label.get()](auto &s, auto &w) {
                                          auto const &palette = svision3::Theme::current().palette;
                                          if (s.empty()) {
                                              l->set_text(_("Empty"));
                                              l->set_background_color(palette.warning);
                                          } else if (w.is_valid()) {
                                              l->set_text(_("Valid"));
                                              l->set_background_color(palette.success);
                                          } else {
                                              l->set_text(_("Invalid"));
                                              l->set_background_color(palette.error);
                                          }
                                      }),
                                  ui::expand)
                             .add(email_stats_label))
                    .add([&]() {
                        auto val = ui::label("0");
                        return ui::hbox()
                            .add(ui::slider().on_change([l = val.get()](float v) {
                                l->set_text(fmt::format("{:.0f}", v));
                            }),
                                 ui::expand)
                            .add(val);
                    }()))
            .add_tab(_("Songs"),
                     ui::vbox()
                         .margins(ui::default_margins_no_bottom())
                         .add([filter_adapter]() {
                             auto spin =
                                 ui::spin_box(10).on_change([filter_adapter](auto v, auto &) {
                                     filter_adapter->set_simulated_delay_ms(v);
                                 });
                             auto *spin_ptr = spin.get();
                             return ui::hbox()
                                 .margins(ui::no_margins())
                                 .add(ui::line_input(_("Filter songs..."))
                                          .on_change([filter_adapter](auto &text, auto &) {
                                              filter_adapter->set_filter(text);
                                          }),
                                      ui::expand)
                                 .add(ui::label(_("Delay (ms):"))
                                          .tooltip(_("Simulated delay per item (ms)"))
                                          .buddy(spin_ptr))
                                 .add(std::move(spin));
                         }())
                         .add(filter_progress)
                         .add(ui::list_view(filter_adapter).alternate_row_colors(true), ui::expand))
            .add_tab(_("Table"),
                     ui::vbox()
                         .margins(ui::default_margins_no_bottom())
                         .add(ui::table_view(table_model).alternate_row_colors(true), ui::expand))
            .add_tab(_("Image"),
                     [&]() {
                         auto iw = ui::image_widget();
                         auto *iw_ptr = iw.get();
                         return ui::vbox()
                             .margins(ui::default_margins_no_bottom())
                             .add(ui::button(_("Open Image"))
                                      .icon(open_icon)
                                      .on_click([window, iw_ptr]() {
                                          svision3::FileDialog(window)
                                              .title(_("Open Image"))
                                              .open()
                                              .then([iw_ptr, window](auto path) {
                                                  if (path) {
                                                      iw_ptr->load(*path);
                                                      window->start_timer(
                                                          0.01f,
                                                          [iw_ptr, window] {
                                                              iw_ptr->fit_to_widget();
                                                              window->request_redraw("fit");
                                                          },
                                                          false);
                                                  }
                                              });
                                      }))
                             .add(std::move(iw), ui::expand);
                     }())
            .add_tab(_("Grid"),
                     [&]() {
                         auto iconGrid = ui::icon_grid(grid_model);
                         auto sizeLabel = ui::label("48px");
                         return ui::vbox()
                             .margins(ui::default_margins_no_bottom())
                             .add(ui::hbox()
                                      .margins(ui::no_margins())
                                      .add(ui::label(_("Icon Size:")))
                                      .add(ui::slider(48, 16, 256)
                                               .on_change([g = iconGrid.get(),
                                                           l = sizeLabel.get()](auto v) {
                                                   int size = static_cast<int>(v);
                                                   g->set_icon_size(size);
                                                   l->set_text(
                                                       fmt::format(fmt::runtime(_("{}px")), size));
                                               }),
                                           ui::expand)
                                      .add(sizeLabel)
                                      .add(ui::checkbox(_("Scale Icons"))
                                               .on_toggle([g = iconGrid.get()](auto checked) {
                                                   g->set_scale_icons(checked);
                                               })))
                             .add(iconGrid, ui::expand);
                     }())
            .add_tab(
                _("Editor"), _("[none]"),
                ui::vbox()
                    .margins(ui::default_margins_no_bottom())
                    .add(ui::hbox()
                             .spacing(8)
                             .margins({0, 0, 0, 0})
                             .add(ui::button(_("Open...")).icon(open_icon).on_click(open_action))
                             .add(ui::button(_("Save As..."))
                                      .on_click([&window, editor_ptr = editor.get(),
                                                 use_native_cb_ptr]() {
                                          svision3::FileDialog(window)
                                              .title(_("Save File"))
                                              .use_native(use_native_cb_ptr->checked())
                                              .save()
                                              .then([editor_ptr](auto path) {
                                                  if (path) {
                                                      std::ofstream f(*path);
                                                      if (f) {
                                                          f << editor_ptr->text();
                                                      }
                                                  }
                                              });
                                      }))
                             .add(ui::button(_("Choose Directory..."))
                                      .icon(directory_icon)
                                      .on_click([&window, use_native_cb_ptr]() {
                                          svision3::DirectoryDialog(window)
                                              .title(_("Choose Directory"))
                                              .use_native(use_native_cb_ptr->checked())
                                              .choose()
                                              .then([](auto path) {
                                                  if (path) {
                                                      spdlog::info("Directory chosen: {}", *path);
                                                  } else {
                                                      spdlog::info("Directory dialog cancelled");
                                                  }
                                              });
                                      }))
                             .add(use_native_cb)
                             .add(ui::spacer(), ui::expand))
                    .add(editor, ui::expand))
            .add_tab(_("Tree"),
                     ui::vbox()
                         .margins(ui::default_margins_no_bottom())
                         .add(ui::tree_view(tree_model).alternate_row_colors(true), ui::expand))
            .add_tab(_("Preview"), preview_tab)
            .add_tab(
                _("Tabs"),
                ui::vbox()
                    .margins(ui::no_margins())
                    .spacing(0)
                    .add(
                        ui::hbox()
                            .margins(ui::no_margins())
                            .spacing(0)
                            .add(ui::tab_widget()
                                     .orientation(svision3::TabOrientation::West)
                                     .leading_widget(make_plus())
                                     .trailing_widget(make_close())
                                     .add_tab(_("West 1"),
                                              ui::label(_("West 1 Content"))
                                                  .alignment(svision3::Alignment::Center))
                                     .add_tab(
                                         _("West 2"),
                                         ui::label(_("West 2 Content"))
                                             .alignment(svision3::Alignment::Center)
                                             .background_color(svision3::Color::rgb(0.8, 1.0, 0.8)))
                                     .add_tab(
                                         _("West 3"),
                                         ui::label(_("West 3 Content"))
                                             .alignment(svision3::Alignment::Center)
                                             .background_color(svision3::Color::rgb(0.7, 1.0, 0.7)))
                                     .add_tab(
                                         _("West 4"),
                                         ui::label(_("West 4 Content"))
                                             .alignment(svision3::Alignment::Center)
                                             .background_color(svision3::Color::rgb(0.6, 1.0, 0.6)))
                                     .add_tab(_("West 5"),
                                              ui::label(_("West 5 Content"))
                                                  .alignment(svision3::Alignment::Center)
                                                  .background_color(
                                                      svision3::Color::rgb(0.5, 1.0, 0.5))),
                                 ui::expand)
                            .add(ui::tab_widget()
                                     .orientation(svision3::TabOrientation::East)
                                     .leading_widget(make_plus())
                                     .trailing_widget(make_close())
                                     .add_tab(_("East 1"),
                                              ui::label(_("East 1 Content"))
                                                  .alignment(svision3::Alignment::Center))
                                     .add_tab(
                                         _("East 2"),
                                         ui::label(_("East 2 Content"))
                                             .alignment(svision3::Alignment::Center)
                                             .background_color(svision3::Color::rgb(0.8, 0.8, 1.0)))
                                     .add_tab(
                                         _("East 3"),
                                         ui::label(_("East 3 Content"))
                                             .alignment(svision3::Alignment::Center)
                                             .background_color(svision3::Color::rgb(0.7, 0.7, 1.0)))
                                     .add_tab(
                                         _("East 4"),
                                         ui::label(_("East 4 Content"))
                                             .alignment(svision3::Alignment::Center)
                                             .background_color(svision3::Color::rgb(0.6, 0.6, 1.0)))
                                     .add_tab(_("East 5"),
                                              ui::label(_("East 5 Content"))
                                                  .alignment(svision3::Alignment::Center)
                                                  .background_color(
                                                      svision3::Color::rgb(0.5, 0.5, 1.0))),
                                 ui::expand),
                        ui::expand)
                    .add(ui::tab_widget()
                             .orientation(svision3::TabOrientation::South)
                             .leading_widget(make_plus())
                             .trailing_widget(make_close())
                             .add_tab(_("South 1"), ui::label(_("South 1 Content"))
                                                        .alignment(svision3::Alignment::Center))
                             .add_tab(_("South 2"),
                                      ui::label(_("South 2 Content"))
                                          .alignment(svision3::Alignment::Center)
                                          .background_color(svision3::Color::rgb(1.0, 0.8, 0.8)))
                             .add_tab(_("South 3"),
                                      ui::label(_("South 3 Content"))
                                          .alignment(svision3::Alignment::Center)
                                          .background_color(svision3::Color::rgb(1.0, 0.7, 0.7)))
                             .add_tab(_("South 4"),
                                      ui::label(_("South 4 Content"))
                                          .alignment(svision3::Alignment::Center)
                                          .background_color(svision3::Color::rgb(1.0, 0.6, 0.6)))
                             .add_tab(_("South 5"),
                                      ui::label(_("South 5 Content"))
                                          .alignment(svision3::Alignment::Center)
                                          .background_color(svision3::Color::rgb(1.0, 0.5, 0.5)))));

    root_tab_ptr = rootWidget.get();

    window->set_root(
        ui::vbox()
            .margins(ui::no_margins())
            .spacing(ui::no_spacing)
            .add(ui::menubar()
                     .add_menu(
                         ui::menu(_("&File"))
                             .action(new_cmd)
                             .action(open_cmd)
                             .action(save_cmd)
                             .action(export_cmd)
                             .separator()
                             .submenu(
                                 _("Recent &Files"),
                                 ui::menu()
                                     .action("&File1.txt", [] { spdlog::info("Opening File1"); })
                                     .action("&File2.txt", [] { spdlog::info("Opening File2"); }))
                             .separator()
                             .action(exit_cmd))
                     .add_menu(ui::menu(_("&Edit"))
                                   .action(undo_cmd)
                                   .action(redo_cmd)
                                   .separator()
                                   .action(_("Cut"), [] { spdlog::info("Menu: Cut"); })
                                   .action(_("Copy"), [] { spdlog::info("Menu: Copy"); })
                                   .action(_("Paste"), [] { spdlog::info("Menu: Paste"); }))
                     .add_menu(ui::menu(_("&Help"))
                                   .action(_("About"),
                                           [&window] {
                                               svision3::MessageBox(window)
                                                   .title(_("About SVision3"))
                                                   .markdown()
                                                   .message(
                                                       _("## SVision3\n\n"
                                                         "Declarative API demo application.\n\n"
                                                         "Demo of a C++ **cross-platform** UI "
                                                         "toolkit."))
                                                   .show();
                                           })))
            .add(ui::toolbar()
                     .command(_("OK"), [] { spdlog::info("Toolbar: OK"); })
                     .command(exit_cmd)
                     .separator()
                     .command(_("Disabled"), _("This command is disabled"))
                     .disable()
                     .command(_("Increase count"), _("Increase the counter"), {}, repeat_action)
                     .add(ui::spacer(), ui::expand)
                     .add(toolbar_theme_toggle)
                     .add(toolbar_theme_combo))
            .add(rootWidget, ui::expand)
            .add(ui::hbox()
                     .add(ui::button(_("About")).disable())
                     .add(ui::spacer(), ui::expand)
                     .add(ui::button(_("Toast")).on_click([window] {
                         static const std::optional<svision3::Color> colors[] = {
                             svision3::Color::rgb(1.0f, 0.85f, 0.85f),
                             svision3::Color::rgb(0.85f, 1.0f, 0.85f),
                             svision3::Color::rgb(0.85f, 0.85f, 1.0f),
                             svision3::Color::rgb(1.0f, 1.0f, 0.85f),
                             svision3::Color::rgb(1.0f, 0.85f, 1.0f),
                             std::nullopt,
                         };
                         static int count = 0;
                         auto title = fmt::format(fmt::runtime(_("Toast #{}")), count++);
                         auto builder = ui::toast().title(title).timeout(7);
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
                     }))
                     .add(ui::button(_("Export to JSON")).command(export_cmd))
                     .add(ui::button(_("&Quit")).on_click([&window] { window->close(); })))
            .add(std::move(status_bar_elem)));

    window->resize_to_fit();
    window->relayout();

    if (!screenshot_path.empty()) {
        bool ok = window->save_to_png(screenshot_path);
        spdlog::info("Screenshot saved to '{}': {}", screenshot_path, ok ? "success" : "failed");
        return ok ? 0 : 1;
    }

    window->show();
    return app.run();
}
