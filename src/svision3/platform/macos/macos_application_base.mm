#include "macos_application_base.hpp"
#include "macos_window.hpp"
#include "svision3/lunasvg_image_loader.hpp"
#include "svision3/stb_image_loader.hpp"

#import <Cocoa/Cocoa.h>
#include <spdlog/spdlog.h>

#include <string>

@interface TKAppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation TKAppDelegate
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    spdlog::debug("Application launched");
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}
@end

namespace svision3::macos {

static auto modal_windows() -> NSMutableArray<NSWindow *> * {
    static NSMutableArray<NSWindow *> *windows = [[NSMutableArray alloc] init];
    return windows;
}

auto modal_remove(NSWindow *window) -> void {
    if (window) {
        [modal_windows() removeObjectIdenticalTo:window];
    }
}

auto modal_push(NSWindow *window) -> void {
    if (window) {
        modal_remove(window);
        [modal_windows() addObject:window];
    }
}

auto modal_top() -> NSWindow * { return modal_windows().lastObject; }

auto create_window(std::string_view title, Size size, WindowOptions const &options) -> TKWindow * {
    NSWindowStyleMask style = NSWindowStyleMaskTitled;
    if (options.closable) {
        style |= NSWindowStyleMaskClosable;
    }
    if (options.minimizable) {
        style |= NSWindowStyleMaskMiniaturizable;
    }
    if (options.resizable) {
        style |= NSWindowStyleMaskResizable;
    }
    TKWindow *window =
        [[TKWindow alloc] initWithContentRect:NSMakeRect(200, 200, size.width, size.height)
                                    styleMask:style
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
    // NSWindow releases itself on close by default, which under ARC is one
    // release too many.
    window.releasedWhenClosed = NO;
    window.movable = options.movable;
    if (!options.maximizable || !options.resizable) {
        [[window standardWindowButton:NSWindowZoomButton] setEnabled:NO];
    }
    auto t = std::string(title);
    window.title = [NSString stringWithUTF8String:t.c_str()];
    return window;
}

auto show_window(NSWindow *window, NSWindow *modal_parent) -> void {
    [window makeKeyAndOrderFront:nil];
    if (modal_parent) {
        if (window.parentWindow != modal_parent) {
            [modal_parent addChildWindow:window ordered:NSWindowAbove];
        }
        modal_push(window);
    }
    [NSApp activateIgnoringOtherApps:YES];
}

auto hide_window(NSWindow *window, NSWindow *modal_parent) -> void {
    auto had_input = modal_top() == window;
    modal_remove(window);
    if (window.parentWindow) {
        [window.parentWindow removeChildWindow:window];
    }
    [window orderOut:nil];
    if (had_input) {
        NSWindow *next = modal_top() ?: modal_parent;
        if (next.visible) {
            [next makeKeyAndOrderFront:nil];
        }
    }
}

auto ns_font(float size, FontFamily family, bool bold, bool italic) -> NSFont * {
    NSFont *font = nil;
    if (family == FontFamily::Monospace) {
        font = [NSFont monospacedSystemFontOfSize:size
                                           weight:bold ? NSFontWeightBold : NSFontWeightRegular];
    } else {
        font = bold ? [NSFont boldSystemFontOfSize:size] : [NSFont systemFontOfSize:size];
    }
    if (italic) {
        font = [[NSFontManager sharedFontManager] convertFont:font toHaveTrait:NSItalicFontMask];
    }
    return font;
}

} // namespace svision3::macos

static auto is_input_event(NSEventType type) -> bool {
    switch (type) {
    case NSEventTypeLeftMouseDown:
    case NSEventTypeLeftMouseUp:
    case NSEventTypeRightMouseDown:
    case NSEventTypeRightMouseUp:
    case NSEventTypeOtherMouseDown:
    case NSEventTypeOtherMouseUp:
    case NSEventTypeMouseMoved:
    case NSEventTypeLeftMouseDragged:
    case NSEventTypeRightMouseDragged:
    case NSEventTypeOtherMouseDragged:
    case NSEventTypeScrollWheel:
    case NSEventTypeKeyDown:
    case NSEventTypeKeyUp:
    case NSEventTypeFlagsChanged:
    case NSEventTypeMagnify:
    case NSEventTypeRotate:
    case NSEventTypeSwipe:
        return true;
    default:
        return false;
    }
}

@implementation TKWindow
- (void)sendEvent:(NSEvent *)event {
    NSWindow *top = svision3::macos::modal_top();
    if (top && top != self && is_input_event(event.type)) {
        auto type = event.type;
        if (type == NSEventTypeLeftMouseDown || type == NSEventTypeRightMouseDown ||
            type == NSEventTypeOtherMouseDown) {
            [top makeKeyAndOrderFront:nil];
            NSBeep();
        }
        return;
    }
    [super sendEvent:event];
}
@end

namespace svision3 {

struct MacOSPlatformApplicationBase::Impl {
    TKAppDelegate *delegate = nil;
    bool launched = false;
};

MacOSPlatformApplicationBase::MacOSPlatformApplicationBase() : impl_(std::make_unique<Impl>()) {
    [NSApplication sharedApplication];
    impl_->delegate = [[TKAppDelegate alloc] init];
    [NSApp setDelegate:impl_->delegate];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
}

MacOSPlatformApplicationBase::~MacOSPlatformApplicationBase() = default;

std::shared_ptr<ImageLoaderInterface> MacOSPlatformApplicationBase::get_image_loader() {
    if (!image_loader_) {
        image_loader_ = std::make_shared<StbImageLoader>();
    }
    return image_loader_;
}

std::shared_ptr<SVGLoaderInterface> MacOSPlatformApplicationBase::get_svg_loader() {
    if (!svg_loader_) {
        svg_loader_ = std::make_shared<LunasvgImageLoader>();
    }
    return svg_loader_;
}

int MacOSPlatformApplicationBase::run() {
    impl_->launched = true;
    [NSApp run];
    return 0;
}

// A nested event loop (a dialog's show_static(), say). It wakes at least every
// 50 ms, so a condition changed by a timer or a block posted to the main queue
// (which run inside nextEventMatchingMask without producing an event) is seen.
void MacOSPlatformApplicationBase::run_until(std::function<bool()> should_exit) {
    if (!impl_->launched && ![NSApp isRunning]) {
        [NSApp finishLaunching];
        impl_->launched = true;
    }
    while (!should_exit()) {
        @autoreleasepool {
            NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                untilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]
                                                   inMode:NSDefaultRunLoopMode
                                                  dequeue:YES];
            if (event) {
                [NSApp sendEvent:event];
                [NSApp updateWindows];
            }
        }
    }
}

void MacOSPlatformApplicationBase::quit() { [NSApp terminate:nil]; }

void MacOSPlatformApplicationBase::post_to_main_thread(std::function<void()> fn) {
    auto b = std::make_shared<std::function<void()>>(std::move(fn));
    dispatch_async(dispatch_get_main_queue(), ^{
      (*b)();
    });
}

std::string MacOSPlatformApplicationBase::clipboard_get_text() {
    NSPasteboard *pb = [NSPasteboard generalPasteboard];
    NSString *str = [pb stringForType:NSPasteboardTypeString];
    return str ? std::string([str UTF8String]) : std::string{};
}

void MacOSPlatformApplicationBase::clipboard_set_text(std::string const &text) {
    NSPasteboard *pb = [NSPasteboard generalPasteboard];
    [pb clearContents];
    [pb setString:[NSString stringWithUTF8String:text.c_str()] forType:NSPasteboardTypeString];
}

std::string_view MacOSPlatformApplicationBase::name() const { return "macOS"; }
float MacOSPlatformApplicationBase::scale_factor() const {
    return static_cast<float>([[NSScreen mainScreen] backingScaleFactor]);
}

bool MacOSPlatformApplicationBase::caps_lock_on() const {
    // kVK_CapsLock (0x39) from <Carbon/Carbon.h>, spelled out to avoid pulling
    // Carbon into every translation unit that touches the platform.
    return CGEventSourceKeyState(kCGEventSourceStateHIDSystemState, 0x39) != 0;
}

SystemFonts MacOSPlatformApplicationBase::system_fonts() const {
    NSFont *sys = [NSFont systemFontOfSize:0];
    NSFont *mono = [NSFont userFixedPitchFontOfSize:0];
    return {[[sys familyName] UTF8String],
            [[mono familyName] UTF8String],
            static_cast<float>([sys pointSize])};
}

} // namespace svision3
