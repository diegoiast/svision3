# GUI Toolkit – Task List

Legend: [x] done [ ] pending

Implemented: 192
Total: 267
Progress: 192 / 267 ≈ 72%

Version 0.9.x will be polished until version 1.0.0 is marked as "good enough".

## Core Architecture [32/45]

1. [x] Cross-platform GUI toolkit in C++20
2. [x] macOS backend (Cocoa/CoreGraphics)
3. [x] Linux backend (X11/Wayland)
4. [x] Windows backend (Win32)
5. [x] PIMPL for Window and Application
6. [x] PIMPL for platform headers (X11, Win32 text rasterizer)
7. [x] CMake build system
8. [x] Conan package manager (cairo, spdlog)
9. [x] Cairo 2D drawing abstraction (Painter)
10. [x] High DPI / fractional scaling (all platforms)
11. [x] OpenGL rendering backend on Linux/Windows blurry fonts.
12. [x] OpenGL artifacts - specially on buttons on Plasma.
13. [x] Cairo has blurry fonts.
14. [x] Command interfaces for menus/toolbars and app shortcuts.
15. [x] Backends have open/cairo/whatevre backed in. We need to separate them.
16. [x] Paintings inside widgets should start at (0,0) not position at window.
17. [x] Widget has 2 naked pointers `parent` and `window`. Understand when this will fail.
18. [x] Generic timer system (start_timer / stop_timer)
19. [x] Popup/overlay mechanism (used by Combobox)
20. [x] Painter helpers (draw_frame, draw_focus_ring, fill_circle, etc.)
21. [x] Font metrics for consistent text positioning
22. [x] Clipping (push_clip / pop_clip).
23. [x] Screenshot / save_to_png.
24. [x] Clipboard (copy/paste, all platforms).
25. [x] Image loading - using platform APIs.
26. [x] Undo/redo framework.
27. [x] Declarative UI support. - WIP.
28. [x] All setters should return a reference to self - for chainability.
29. [x] Windows should have a `Window::add<T>` template that
        internally creates the shared ptr, and returns a reference.
30. [x] Set window icon.
31. [x] Logging levels configurable at runtime.
32. [x] Implement font caching for measurements.
33. [x] Toast support
34. [x] Rounded frame clip. When drawing a frame, cliping with a radius would be
        nice. However, I am unsure how to clean the clipping at the egnd of function call.
35. [ ] OpenGL uses cairo for painting text. Should use stb_ttf or something.
36. [ ] Drag and drop.
37. [ ] Font selection / custom fonts.
38. [ ] API to read keyboard shortcuts per platform on runtime.
39. [ ] Signals/slots (beyond single std::function) - or alternative.
40. [ ] Animation framework (transitions, easing).
41. [ ] Scroll size - detect at runtime.
42. [ ] Natural scrolling - detect at runtime.
43. [ ] Blinking API - we have a timer, I am unsure what can be done to make it public.
44. [ ] Resource / asset management.
45. [ ] Some way to connect to Appium for GUI testing. Maybe emulate the flutter observatory?
46. [ ] Click events on RichLabel?
47. [ ] Click events on Toasts?
48. [ ] Toast on windows 95 - title is not readable.
49. [ ] Window/Layout - add - should be templated, and return a reference.


## Bugs

1. [x] Files: start dragging inside to select. Release button outside. Move
       mouse inside the grid widget, selection continues even though mouse is released.
2. [x] Hebrew () are reversed.


## Platform

1. [x] File dialogs (open/save) - implemented via NFD internally
2. [x] Non-native file dialogs (open/save) - re-implement them in svision3.
3. [x] Message boxes / alerts.
4. [x] Multi-window.
5. [ ] IME / input method support.
6. [x] RTL / bidirectional text.
7. [ ] Accessibility (screen readers).
8. [x] System tray / notifications.
9. [ ] Native file drag-and-drop.
10. [x] Wayland clipboard (cross-client).X11/OpenGL/
11. [x] Wayland tooltips (xdg_popup)
12. [ ] Date picker API dialog

## CSD : client side decorations

1. [x] Basic infra
1. [x] Make a general window title, instead of copying class for each theme (using theme buttons)
1. [x] Test on mutter
1. [x] Option: use title from theme, or native desktop
1. [x] Window menu popup (system menu on windows terms)
1. [x] Add support for Window icon at platform level
1. [?] Use window icon in CSD (WIP, need iconset(
1. [x] Shadow: "needsShadow" - implement in CSD on wayland.
1. [ ] Plasma: "show on all desktops"
1. [ ] macOS: verify against actual apps.
1. [x] Windows 11: implement
1. [x] GNome: implement
1. [x] Windows95: implement
1. [ ] Material: implement
1. [x] Disable close/max/min buttons when needed.
1. [x] Do not support resize or move (on popups for example, under mutter).
1. [x] Always use local decorations
    1. [x] Flag to choose to follow theme or platform for CSD
    2. [x] Theme palette should follow theme or platform?
    3. [x] API to hook into the CSD and add new widgets,
    4. [ ] API to replace the titlebar (tabbar on the titlebar like chrome).

## Widgets [34/39]

1. [x] Button (click callback, hover/pressed states).
2. [x] Label (text display, shrinkable/clippable)
3. [x] LineInput (text editing, cursor, blinking, placeholder).
4. [x] Checkbox (toggle, on_toggle callback).
5. [x] Checkbox - tristate.
6. [x] Checkbox - paint using the theme, not hardcoded drawing.
7. [x] RadioButton + RadioGroup (mutual exclusivity).
8. [x] Combobox (dropdown, keyboard nav, selection).
9. [x] ProgressBar (themed, value 0-1).
10. [x] TabWidget (tab bar, close button, drag reorder).
11. [x] ListView: MVC (ListAdapter / StringListAdapter / FilterAdapter).
12. [x] ListView: display widgets instead of simple text.
13. [x] SpinBox (int value, min/max/step, arrow buttons).
14. [x] SpinBox: auto repeat (use regular buttons?)
15. [x] Tooltip.
16. [x] Slider (horizontal, vertical, range).
17. [x] ScrollArea.
18. [x] ScrollBar: API for theme/app to tell widgets "have an inline scrollbar" or external.
19. [x] TextArea (multi-line input).
20. [x] TreeView.
21. [x] TableView / DataGrid.
22. [x] MenuBar / Menu / ContextMenu.
23. [x] Toolbar.
24. [x] Toolbar + images.
25. [x] Icon grid (tooltips, selection, rubber band)
26. [x] Toolbar + custom widgets.
27. [x] Dialog (modal/modeles).
28. [x] Save UI state.
29. [x] Load UI state.
30. [x] StatusBar.
31. [ ] GroupBox / Frame.
32. [x] Splitter.
33. [x] Image widget.
34. [x] Markdown tooltip.
35. [x] Undo/redo system (text area + LineInput).
36. [ ] Client side decorations with theme.
37. [ ] Proper filter API for listview and table view.
38. [x] MainWindow with docking widgets on the sides.
39. [ ] Text cursor drawing: input, text and and spinbox use use it. Maybe use a shared class?
40. [ ] Color picker

## Layout System [11/14]

1. [x] VBoxLayout (vertical stacking, stretch factors, alignment).
2. [x] HBoxLayout (horizontal stacking, stretch factors, alignment).
3. [x] Margins and spacing.
4. [x] Buttons don't stretch vertically.
5. [x] Layouts skip hidden widgets.
6. [x] Min/max size constraints respected in layout.
7. [x] Make an abstract layout class
8. [x] HBoxLayout, VBoxLayout: make them return "self"
9. [x] GridLayout.
10. [x] FormLayout (label + field pairs).
11. [x] StackedLayout (one visible child at a time).
12. [ ] RTL layout direction switch (right-to-left mirroring).
13. [ ] Method to center point inside rect.
14. [ ] Paddings/margins should be defined by the theme (unless overriden in the widget).

## Theming & Styling [14/19]

1. [x] Theme/style abstraction (WidgetStyle base struct).
2. [x] Palette-based theme derivation (Theme::from_palette).
3. [ ] Applications can load custom palette.
4. [x] Color schemes: Light, Dark, Pink.
5. [x] ThemeStyle + ColorScheme enums for structured selection.
6. [x] Custom palette override support.
7. [x] Theme simplification (reduced duplication, dynamic hover/pressed).
8. [x] Win95 progress bar: taller, chunked blocks.
9. [x] Native theme/font support.
10. [ ] Tint support.
11. [x] Scrollbar theming (overlay vs classic per theme).
12. [x] XDG Icon theme support (PNG).
13. [x] SVG XDG icon theme support.
14. [x] Simplify and minimize the theme structs.
15. [ ] Theme should be in application, then window then widget, in all but app - optional.
16. [ ] Load theme from config file (which theme?).
17. [x] Themes should not be an enum, but virtual classes.
18. [x] Draw premetives from theme.
19. [ ] Ring focus using theme.

### Windows 11 Theme

1. [ ] Use for reference Notepad and Paint.
2. [x] Palette is the palette of background window. Not foreground (should be blueish)
3. Tabs:
    1. [ ] Bottom part should be rounded.
    2. [x] ~~No accent.~~
    3. [ ] Active tab should have the color of window background.
    4. [x] ~~Backgroun + non-active tabs should be darker.~~
    5. [x] Separation of non-active tabs is just a line.
4. Menus:
    1. [ ] Popup menus should be rounded.
5. Buttons:
    1. [x] Rounded 2px radius
6. Radio buttons
    1. [ ] Active: center is white, and filled with accent.
    2. [ ] Circle should be bigger
7. Fonts (not really a theme... but...)
    1. [ ] Fonts are too small. Claude says:

    ```text
    Found it. In draw_text, rast.width/height are in physical pixels (rasterized at scale), but
    draw_image passes them as logical units to GDI+ — which then multiplies by ScaleTransform(scale)
    again. The text is rendered at scale² the intended size, gets clipped by widget bounds, and
    appears smaller than expected.
    The fix: draw the physical-pixel bitmap at width/scale × height/scale logical so the
    ScaleTransform maps it back to exactly the right physical pixels.
    ```

8. Frames of objects are not the same. Button has a lighter border than line.

### Plasma theme

1. Tabs:
    1. [x] Background of non-selected tabs should be darker.
    2. [x] Selected item background should "window".
    3. [x] No round corners.
    4. [x] Width of selected tab should be full tab.
    5. [x] Ideally - the sides of the tabs should be rounded.
2. Progress bar:
    1. [ ] Should have rounded border.
3. Checkbox
    1. [ ] When checked - background should be tint.
4. Input
    1. [ ] When selected - border should be tinted.
    2. [ ] Hoever - border should be slightly tinted.
5. Button
    1. [ ] Hoever should have tinted border, but no background.
    2. [ ] Double lower border is missing.
6. Radio button
    1. [ ] When selected - use tint background, black center
7. Window
    1. [x] Default color should be darker.

### Gnome theme

1. Use proper gradient.
2. Dark colors... are... not.
3. Buttons on toolbars should not be flat.

### Material

1. Tree:
    Lines are not properly aligned.

### macOS

1. Fix

## Windows 95 theme

1. IconGrid seelction should be squared.

## Menus

1. [ ] If any command has an icon - all text should be shifted.
       now - only commands with icons are shifted.
2. [x] Text can be drawed outside a popup.
3. [ ] Popups should not be overlays, but proper windows

## Event Handling [11/12]

1. [x] Mouse events (Press, Release, Move, Drag, Scroll).
2. [x] Keyboard events (key codes, modifiers, text input).
3. [x] Scroll wheel support (macOS scrollWheel:).
4. [x] Focus management (Tab / Shift+Tab navigation).
5. [x] Mnemonic shortcuts (& prefix, Alt/Cmd/Ctrl activation - button.
6. [x] Mnemonic shortcuts for readio buttons
7. [x] Mnemonic shortcuts for checkbox
8. [x] Mnemonic shortcuts selecting a label's buddy
9. [x] Cmd+Q / Ctrl+Q triggers Quit mnemonic.
10. [x] Mouse enter/leave events on widgets.
11. [x] Better handle of mnemonic: I don't like current implementation.
12. [ ] Global keyboard shortcuts / accelerators.

## Button features [7/7]

1. [x] Background color defintion.
2. [x] Flat display (borders on hover only).
3. [x] Auto repeat.
4. [x] Icon support (image + text)
5. [x] Toggle buttton - on/off.
6. [x] Attach a menu (long click, or sub-button).
7. [x] Button group (mutually exclusive toggles).

## ScrollArea

1. [ ] Review code

## Image Widget

1. [x] Scrollbar drag is not working, instead it acts as dragging inside the main widget
2. [x] We got round corners on the left side only
3. [ ] double click to full screen

## LineInput Features [15/15]

1. [x] Text cursor with blinking (NSTimer + steady_clock).
2. [x] Cursor navigation (arrows, Home, End).
3. [x] Word-by-word navigation (Alt+Left/Right).
4. [x] Space key advances cursor.
5. [x] Text selection (Shift+Arrow, Shift+Home/End, Shift+Alt+Arrow).
6. [x] Cmd+A select all.
7. [x] Mouse click positioning, double-click word select, triple-click.
8. [x] Mouse drag selection.
9. [x] Typing/delete replaces selection.
10. [x] Text scrolling when content exceeds frame.
11. [x] Clipping (text doesn't draw over frame).
12. [x] Password mode (masked characters).
13. [x] Read-only mode.
14. [x] Input validation / formatting.
15. [x] Undo/redo.

## Widget State & Interaction [DONE]

1. [x] Widget enable/disable (grayed rendering, non-interactive)
2. [x] Widget show/hide (hidden widgets skipped in layout/events)
3. [x] Custom mouse cursors (IBeam for LineInput, Hand for Combobox, NotAllowed for disabled)
4. [x] Min/max size constraints on widgets
5. [x] Min/max size constraints on window
6. [x] Window min size auto-computed from root content

## TabWidget / TabHeader Features [11/15]

1. [x] Clickable tab bar with active/inactive/hover states.
2. [x] Close button on tabs (logs, doesn't close).
3. [x] on_tab_close callback.
4. [x] Drag-to-reorder tabs.
5. [x] Dragged tab renders on top of siblings.
6. [ ] Separate TabHeader from TabWidget (standalone tab bar widget).
7. [x] TabHeader placement: North, South, East, West.
8. [x] Support for south/west east.
9. [x] Support for trailing/leading button.
10. [x] Tab bar overflow (scroll when too many tabs).
11. [x] When tab bar is selected, it has a ring around it.
13. [x] If you add an editor to a tab widget, focus another widget and then
        window->set_foused_widget(tab) - tab becomes active, and text arrives to
        the editor, but it will have not cursor and not be "focused".
14. [ ] Tabs should have frame/border
15. [ ] Event to notify when a user requests to close a tab, with option to prevent it
12. [ ] Tabs can have several icons at the title

## ListView Features [15/18]

1. [x] ListAdapter abstract interface (count, text_at)
2. [x] StringListAdapter (`vector<string>`, append, remove, set_items)
3. [x] FilterAdapter (async filtering with progress callback)
4. [x] on_data_changed notification from adapter to view
5. [x] Mouse click to select, hover highlight
6. [x] Scroll wheel support
7. [x] Keyboard navigation (Up/Down/Home/End) with auto-scroll
8. [x] Overlay scrollbar
9. [x] Focus ring
10. [x] on_selection_changed callback
11. [x] Virtual rendering (only visible items drawn)
12. [x] Alternating row colors (boolean toggle)
13. [x] Multi-selection (Shift+Click range, Shift+Arrow, Cmd+A)
14. [x] Selection API (selection(), set_selection(), select_all(), clear_selection())
15. [x] Column headers: TableView.
16. [ ] Drag to reorder items.
17. [ ] Inline editing using model.
18. [ ] Inline widgets, should be recycled. Currently - it needs
        `n` widgets, while it needs in theory only `k` (the height of the list widget).
19. [ ] Make ItemModel::on_data_changed multicast (e.g. subscribe returning an RAII 
        Subscription, the pattern Window already uses for focus changes), and have 
        TableView/IconGrid/ListView subscribe instead of assign. This fixes the 
        root cause everywhere — any two views sharing a model currently break each 
        other the same way — and resurrects the IconGrid handler. Cost: touches 
        every view, FilterAdapter, and existing tests that assign the callback 
        directly. I'd treat this as a separate follow-up.

## Slider

1. [ ] Mouse wheel support.
1. [ ] Add support for "clicks".
1. [ ] Add support for custom labels,

## Label Features [4/5]

1. [x] Text alignment (left / center / right).
2. [ ] Word wrap / multi-line.
3. [x] Rich text / markdown.
4. [x] Buddy support - when clicking a label, mark the buddy active.
5. [x] Markdown label using litehtml+(markdown processor for C++).

## Combobox Features [0/2]

1. [ ] Editable / searchable mode
2. [ ] Grouped items / separators
3. [ ] When clicking the main widget and sub menu is opened - close the menu.
4. [ ] Use a model for items.

## HTML View

1. [x] Monospaced fonts are not used in code block.
5. [x] Tooltips do not use the rich view, only plain text.
2. [ ] Monospaced blocks spacing is not ideal.
3. [ ] Dark mode is broken - text is still black, on changing theme.
4. [ ] Fonts are too dark/bold on Cairo.
6. [ ] Rich tooltips do not elide, no shrinkable option.
7. [ ] Spacing on text is bad (# aaa1 bbb) - shows the bbb near the first word.

## Testing [0/3]

1. [ ] Visual regression tests (screenshot comparison)
1. [ ] Widget interaction tests (simulated input)
1. [ ] Appium test - using a dummy platform

## Sqlite_viewer - WIP

1. [ ] Pretty ++
1. [ ] Synatx highlighter for the query
