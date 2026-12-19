#include <catch2/catch_test_macros.hpp>
#include "svision3/command.hpp"
#include "svision3/context_menu.hpp"
#include <nlohmann/json.hpp>

using namespace svision3;

TEST_CASE("Command execute fires callback", "[command]") {
    int count = 0;
    Command cmd("Test", [&] { count++; });
    cmd.execute();
    REQUIRE(count == 1);
}

TEST_CASE("Command is_enabled defaults to true", "[command]") {
    Command cmd("Test", [] {});
    REQUIRE(cmd.is_enabled());
}

TEST_CASE("Command is_enabled respects set_enabled", "[command]") {
    Command cmd("Test", [] {});
    cmd.set_enabled(false);
    REQUIRE(!cmd.is_enabled());
    cmd.set_enabled(true);
    REQUIRE(cmd.is_enabled());
}

TEST_CASE("Command does not execute when disabled", "[command]") {
    int count = 0;
    Command cmd("Test", [&] { count++; });
    cmd.set_enabled(false);
    cmd.execute();
    REQUIRE(count == 0);
}

TEST_CASE("Command name", "[command]") {
    Command cmd("My Action", [] {});
    REQUIRE(cmd.name() == "My Action");
}

TEST_CASE("MenuItem::action creates item with command", "[command]") {
    auto item = MenuItem::action("Do it", [] {});
    REQUIRE(!item.is_separator());
    REQUIRE(item.command != nullptr);
    REQUIRE(item.command->name() == "Do it");
}

TEST_CASE("MenuItem::sep creates separator", "[command]") {
    auto item = MenuItem::sep();
    REQUIRE(item.is_separator());
    REQUIRE(item.command == nullptr);
}

TEST_CASE("ContextMenu can be constructed with items", "[command]") {
    std::vector<MenuItem> items;
    items.push_back(MenuItem::action("Cut", [] {}));
    items.push_back(MenuItem::sep());
    items.push_back(MenuItem::action("Paste", [] {}));
    ContextMenu menu(std::move(items));
}

TEST_CASE("Shortcut parsing and matching", "[command]") {
    auto cmd = Command::create("Save", [] {});
    cmd->set_shortcut("Ctrl+S");

    KeyEvent ev{};
    ev.type = KeyEvent::Type::Press;
    ev.text = "s";
    ev.ctrl = true;
    REQUIRE(cmd->matches_key_event(ev));

    ev.ctrl = false;
    REQUIRE(!cmd->matches_key_event(ev));

    ev.ctrl = true;
    ev.text = "x";
    REQUIRE(!cmd->matches_key_event(ev));
}

TEST_CASE("Shortcut parsing with special keys", "[command]") {
    auto cmd = Command::create("Return", [] {});
    cmd->set_shortcut("Enter");

    KeyEvent ev{};
    ev.type = KeyEvent::Type::Press;
    ev.key = Key::Enter;
    REQUIRE(cmd->matches_key_event(ev));

    cmd->set_shortcut("Ctrl+Shift+Delete");
    ev.key = Key::Delete;
    ev.ctrl = true;
    ev.shift = true;
    REQUIRE(cmd->matches_key_event(ev));

    ev.shift = false;
    REQUIRE(!cmd->matches_key_event(ev));
}

TEST_CASE("Shortcut case insensitivity", "[command]") {
    auto cmd = Command::create("Test", [] {});
    cmd->set_shortcut("ctrl+a");

    KeyEvent ev{};
    ev.type = KeyEvent::Type::Press;
    ev.text = "A";
    ev.ctrl = true;
    REQUIRE(cmd->matches_key_event(ev));
}

TEST_CASE("Shortcut virtual modifier 'std'", "[command]") {
    auto cmd = Command::create("Test", [] {});
    cmd->set_shortcut("Std+C");

    KeyEvent ev{};
    ev.type = KeyEvent::Type::Press;
    ev.text = "c";

#ifdef APPLE
    ev.super = true;
    ev.ctrl = false;
#else
    ev.ctrl = true;
    ev.super = false;
#endif

    REQUIRE(cmd->matches_key_event(ev));
}

// Following QAction: only a checkable command can be checked, and asking to check
// one that is not is ignored rather than quietly making it checkable. Reserving
// the check mark's column is a layout decision that belongs where the command is
// declared -- a stray set_checked() must not indent a whole menu's labels.
TEST_CASE("Only a checkable command can be checked", "[command]") {
    auto cmd = Command::create("Toggle", [] {});
    REQUIRE_FALSE(cmd->is_checkable());

    cmd->set_checked(true);
    REQUIRE_FALSE(cmd->is_checked());
    REQUIRE_FALSE(cmd->is_checkable());

    cmd->set_checkable(true);
    REQUIRE_FALSE(cmd->is_checked());
    cmd->set_checked(true);
    REQUIRE(cmd->is_checked());

    cmd->set_checked(false);
    REQUIRE_FALSE(cmd->is_checked());
    REQUIRE(cmd->is_checkable()); // stays checkable, so the label does not shift
}

TEST_CASE("checkable and checked both survive a round trip", "[command][serialization]") {
    auto checkable_only = Command::create("Toggle", [] {});
    checkable_only->set_checkable(true);

    auto restored = Command::create("", nullptr);
    restored->from_json(checkable_only->to_json());
    REQUIRE(restored->is_checkable());
    REQUIRE_FALSE(restored->is_checked());
    // And so it can actually be checked, which is the point of carrying the flag.
    restored->set_checked(true);
    REQUIRE(restored->is_checked());

    // A document written before "checkable" existed still restores its state.
    auto legacy = nlohmann::json::object();
    legacy["name"] = "Toggle";
    legacy["checked"] = true;
    auto from_legacy = Command::create("", nullptr);
    from_legacy->from_json(legacy);
    REQUIRE(from_legacy->is_checkable());
    REQUIRE(from_legacy->is_checked());
}

TEST_CASE("Shortcut parses Insert, Menu, Pause and PrintScreen", "[command]") {
    auto paste = Shortcut::parse("Shift+Insert");
    REQUIRE(paste.key == Key::Insert);
    REQUIRE(paste.shift);
    REQUIRE_FALSE(paste.ctrl);

    REQUIRE(Shortcut::parse("Ctrl+Ins").key == Key::Insert);
    REQUIRE(Shortcut::parse("Ctrl+Ins").ctrl);
    REQUIRE(Shortcut::parse("Menu").key == Key::Menu);
    REQUIRE(Shortcut::parse("Pause").key == Key::Pause);
    REQUIRE(Shortcut::parse("PrintScreen").key == Key::PrintScreen);
    REQUIRE(Shortcut::parse("Print").key == Key::PrintScreen);
    REQUIRE(Shortcut::parse("Shift+Del").key == Key::Delete);

    auto event = KeyEvent{};
    event.type = KeyEvent::Type::Press;
    event.key = Key::Insert;
    event.shift = true;
    REQUIRE(paste.matches(event));
    event.shift = false;
    REQUIRE_FALSE(paste.matches(event));
}

TEST_CASE("Shortcut Std maps to the platform accelerator", "[command]") {
    auto shortcut = Shortcut::parse("Std+S");
#ifdef __APPLE__
    REQUIRE(shortcut.super);
    REQUIRE_FALSE(shortcut.ctrl);
#else
    REQUIRE(shortcut.ctrl);
    REQUIRE_FALSE(shortcut.super);
#endif
}

namespace {
auto press(Key key, bool ctrl = false, bool shift = false, bool alt = false) -> KeyEvent {
    auto e = KeyEvent{};
    e.type = KeyEvent::Type::Press;
    e.key = key;
    e.ctrl = ctrl;
    e.shift = shift;
    e.alt = alt;
    return e;
}
} // namespace

TEST_CASE("A command runs on any of its shortcuts", "[command][shortcuts]") {
    auto cmd = Command::create("Next tab", [] {});
    cmd->set_shortcut("Ctrl+Tab");
    cmd->add_shortcut("Ctrl+PageDown");

    REQUIRE(cmd->matches_key_event(press(Key::Tab, true)));
    REQUIRE(cmd->matches_key_event(press(Key::PageDown, true)));
    REQUIRE_FALSE(cmd->matches_key_event(press(Key::PageDown)));
    REQUIRE_FALSE(cmd->matches_key_event(press(Key::Tab, true, true)));
}

TEST_CASE("The first shortcut is the one shown", "[command][shortcuts]") {
    auto cmd = Command::create("Quit", [] {});
    cmd->set_shortcut("F10");
    cmd->add_shortcut("Alt+F4");

    REQUIRE(cmd->shortcut_string() == "F10");
    REQUIRE(cmd->printable_shortcut() == "F10");
    REQUIRE(cmd->shortcut().key == Key::F10);
    REQUIRE(cmd->shortcut_strings() == std::vector<std::string>{"F10", "Alt+F4"});
    REQUIRE(cmd->matches_key_event(press(Key::F4, false, false, true)));
}

TEST_CASE("set_shortcut replaces every shortcut", "[command][shortcuts]") {
    auto cmd = Command::create("Mark", [] {});
    cmd->set_shortcuts({"Insert", "Space"});
    REQUIRE(cmd->matches_key_event(press(Key::Space)));

    cmd->set_shortcut("Insert");
    REQUIRE(cmd->shortcut_strings() == std::vector<std::string>{"Insert"});
    REQUIRE_FALSE(cmd->matches_key_event(press(Key::Space)));

    cmd->set_shortcut("");
    REQUIRE(cmd->shortcut_strings().empty());
    REQUIRE(cmd->shortcut_string().empty());
    REQUIRE(cmd->shortcut().is_empty());
    REQUIRE_FALSE(cmd->matches_key_event(press(Key::Insert)));

    cmd->add_shortcut("");
    REQUIRE(cmd->shortcut_strings().empty());
}

TEST_CASE("Shortcuts survive a JSON round trip", "[command][shortcuts][serialization]") {
    auto one = Command::create("Copy", [] {});
    one->set_shortcut("F5");
    auto j1 = one->to_json();
    REQUIRE(j1["shortcut"] == "F5");
    REQUIRE_FALSE(j1.contains("shortcuts"));

    auto several = Command::create("Next tab", [] {});
    several->set_shortcuts({"Ctrl+Tab", "Ctrl+PageDown"});
    auto j2 = several->to_json();
    REQUIRE(j2["shortcut"] == "Ctrl+Tab");
    REQUIRE(j2["shortcuts"].size() == 2);

    auto back = Command::create("", [] {});
    back->from_json(j2);
    REQUIRE(back->shortcut_strings() == std::vector<std::string>{"Ctrl+Tab", "Ctrl+PageDown"});
    REQUIRE(back->matches_key_event(press(Key::PageDown, true)));

    // A file written before alternates existed still reads.
    auto old = Command::create("", [] {});
    old->from_json(nlohmann::json{{"name", "Copy"}, {"shortcut", "F5"}});
    REQUIRE(old->shortcut_strings() == std::vector<std::string>{"F5"});
}
