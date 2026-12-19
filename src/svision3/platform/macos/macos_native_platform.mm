#include "macos_native_platform.hpp"
#include "macos_window.hpp"
#include "svision3/pixel_format.hpp"
#include "svision3/theme.hpp"
#include "svision3/window.hpp"

#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>
#import <ImageIO/ImageIO.h>
#include <cmath>
#include <cstring>
#include <string>

// ── CoreGraphicsPainter ─────────────────────────────────────────────────────

namespace svision3 {

class CoreGraphicsPainter : public Painter {
  public:
    explicit CoreGraphicsPainter(CGContextRef ctx, TextRasterizer *rasterizer = nullptr)
        : Painter(rasterizer), ctx_(ctx) {}

    void push_clip(Rect const &r) override {
        CGContextSaveGState(ctx_);
        CGContextClipToRect(ctx_, CGRectMake(r.x, r.y, r.width, r.height));
    }

    void pop_clip() override { CGContextRestoreGState(ctx_); }

    void push_translation(Point p) override {
        CGContextSaveGState(ctx_);
        CGContextTranslateCTM(ctx_, p.x, p.y);
    }

    void pop_translation() override { CGContextRestoreGState(ctx_); }

    // Degrees clockwise on screen, as GLPainter: the context is flipped (y down),
    // so a positive angle turns clockwise.
    void push_rotation(float degrees) override {
        CGContextSaveGState(ctx_);
        CGContextRotateCTM(ctx_, degrees * static_cast<CGFloat>(M_PI) / 180.0);
    }

    void pop_rotation() override { CGContextRestoreGState(ctx_); }

    void set_line_style(Painter::LineStyle style) override { style_ = style; }

    void fill_rect(Rect const &r, Color const &c) override {
        CGContextSetLineDash(ctx_, 0, nullptr, 0);
        CGContextSetRGBFillColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextFillRect(ctx_, CGRectMake(r.x, r.y, r.width, r.height));
    }

    void draw_rect(Rect const &r, Color const &c, float lw) override {
        CGContextSetRGBStrokeColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(ctx_, lw);
        apply_line_style(lw);
        CGContextStrokeRect(ctx_, CGRectMake(r.x, r.y, r.width, r.height));
    }

    void fill_rounded_rect(Rect const &r, Color const &c, float radius) override {
        CGContextSetLineDash(ctx_, 0, nullptr, 0);
        float rad = std::min({radius, r.width / 2.0f, r.height / 2.0f});
        CGPathRef path =
            CGPathCreateWithRoundedRect(CGRectMake(r.x, r.y, r.width, r.height), rad, rad, nullptr);
        CGContextAddPath(ctx_, path);
        CGContextSetRGBFillColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextFillPath(ctx_);
        CGPathRelease(path);
    }

    void draw_rounded_rect(Rect const &r, Color const &c, float radius, float lw) override {
        float rad = std::min({radius, r.width / 2.0f, r.height / 2.0f});
        CGPathRef path =
            CGPathCreateWithRoundedRect(CGRectMake(r.x, r.y, r.width, r.height), rad, rad, nullptr);
        CGContextAddPath(ctx_, path);
        CGContextSetRGBStrokeColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(ctx_, lw);
        apply_line_style(lw);
        CGContextStrokePath(ctx_);
        CGPathRelease(path);
    }

    void fill_triangle(Point a, Point b, Point c, Color const &color) override {
        CGContextSetLineDash(ctx_, 0, nullptr, 0);
        CGContextSetRGBFillColor(ctx_, color.r, color.g, color.b, color.a);
        CGContextBeginPath(ctx_);
        CGContextMoveToPoint(ctx_, a.x, a.y);
        CGContextAddLineToPoint(ctx_, b.x, b.y);
        CGContextAddLineToPoint(ctx_, c.x, c.y);
        CGContextClosePath(ctx_);
        CGContextFillPath(ctx_);
    }

    void fill_polygon(std::vector<Point> const &points, Color const &color) override {
        if (points.size() < 3) {
            return;
        }
        CGContextSetLineDash(ctx_, 0, nullptr, 0);
        CGContextSetRGBFillColor(ctx_, color.r, color.g, color.b, color.a);
        CGContextBeginPath(ctx_);
        CGContextMoveToPoint(ctx_, points[0].x, points[0].y);
        for (size_t i = 1; i < points.size(); i++) {
            CGContextAddLineToPoint(ctx_, points[i].x, points[i].y);
        }
        CGContextClosePath(ctx_);
        CGContextFillPath(ctx_);
    }

    void draw_polyline(std::vector<Point> const &points, Color const &color, float lw) override {
        if (points.size() < 2) {
            return;
        }
        CGContextSetLineDash(ctx_, 0, nullptr, 0);
        CGContextSetRGBStrokeColor(ctx_, color.r, color.g, color.b, color.a);
        CGContextSetLineWidth(ctx_, lw);
        apply_line_style(lw);
        CGContextBeginPath(ctx_);
        CGContextMoveToPoint(ctx_, points[0].x, points[0].y);
        for (size_t i = 1; i < points.size(); i++) {
            CGContextAddLineToPoint(ctx_, points[i].x, points[i].y);
        }
        CGContextStrokePath(ctx_);
    }

    void draw_line(Point a, Point b, Color const &c, float lw) override {
        CGContextSetRGBStrokeColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(ctx_, lw);
        apply_line_style(lw);
        CGContextMoveToPoint(ctx_, a.x, a.y);
        CGContextAddLineToPoint(ctx_, b.x, b.y);
        CGContextStrokePath(ctx_);
    }

    void fill_circle(Point center, float radius, Color const &c) override {
        CGContextSetLineDash(ctx_, 0, nullptr, 0);
        CGRect er = CGRectMake(center.x - radius, center.y - radius, radius * 2, radius * 2);
        CGContextSetRGBFillColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextFillEllipseInRect(ctx_, er);
    }

    void draw_circle(Point center, float radius, Color const &c, float lw) override {
        CGRect er = CGRectMake(center.x - radius, center.y - radius, radius * 2, radius * 2);
        CGContextSetRGBStrokeColor(ctx_, c.r, c.g, c.b, c.a);
        CGContextSetLineWidth(ctx_, lw);
        apply_line_style(lw);
        CGContextStrokeEllipseInRect(ctx_, er);
    }

    // At the image's pixel size, as CairoPainter.
    void draw_image(ImageData const &image, Point position) override {
        draw_image_scaled(image, {position.x, position.y, static_cast<float>(image.width),
                                  static_cast<float>(image.height)});
    }

    void draw_image_scaled(ImageData const &image, Rect const &dest) override {
        auto pixel_count = static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
        if (image.width <= 0 || image.height <= 0 || image.pixels.size() < pixel_count * 4) {
            return;
        }
        // ImageData is straight alpha, in `format` order; CGImage takes both as is.
        CGBitmapInfo info = image.format == PixelFormat::BGRA
                                ? (kCGBitmapByteOrder32Little | kCGImageAlphaFirst)
                                : (kCGBitmapByteOrder32Big | kCGImageAlphaLast);
        CGDataProviderRef provider =
            CGDataProviderCreateWithData(nullptr, image.pixels.data(), pixel_count * 4, nullptr);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGImageRef cg_image =
            CGImageCreate(image.width, image.height, 8, 32, image.width * 4, cs, info, provider,
                          nullptr, true, kCGRenderingIntentDefault);
        CGColorSpaceRelease(cs);
        CGDataProviderRelease(provider);
        if (!cg_image) {
            return;
        }
        // The context is flipped (y down) and CGContextDrawImage draws bottom-up:
        // flip back locally so the image is upright.
        CGContextSaveGState(ctx_);
        CGContextTranslateCTM(ctx_, dest.x, dest.y + dest.height);
        CGContextScaleCTM(ctx_, 1.0, -1.0);
        CGContextDrawImage(ctx_, CGRectMake(0, 0, dest.width, dest.height), cg_image);
        CGContextRestoreGState(ctx_);
        CGImageRelease(cg_image);
    }

    std::string_view name() const override { return "Native"; }

    CGContextRef context() const { return ctx_; }

  private:
    CGContextRef ctx_;
    Painter::LineStyle style_ = Painter::LineStyle::Solid;

    void apply_line_style(float lw) {
        switch (style_) {
        case Painter::LineStyle::Dashed: {
            CGFloat dashes[] = {lw * 4.0f, lw * 4.0f};
            CGContextSetLineDash(ctx_, 0, dashes, 2);
            break;
        }
        case Painter::LineStyle::Dotted: {
            CGFloat dashes[] = {lw, lw * 2.0f};
            CGContextSetLineDash(ctx_, 0, dashes, 2);
            break;
        }
        case Painter::LineStyle::Solid:
        default:
            CGContextSetLineDash(ctx_, 0, nullptr, 0);
            break;
        }
    }
};

class CoreGraphicsTextRasterizer : public TextRasterizer {
  public:
    // Not used: CoreGraphicsPainter draws text directly through draw_text().
    RasterizedText rasterize(std::string_view, float, float, Color const &,
                             FontFamily = FontFamily::System, bool = false, bool = false) override {
        return {};
    }

    Size measure(std::string_view text, float font_size, FontFamily family = FontFamily::System,
                 bool bold = false, bool italic = false) override {
        NSFont *font = macos::ns_font(font_size, family, bold, italic);
        NSString *str = [[NSString alloc] initWithBytes:text.data()
                                                 length:text.size()
                                               encoding:NSUTF8StringEncoding];
        if (!str) {
            return {0, 0};
        }
        NSDictionary *attrs = @{NSFontAttributeName : font};
        NSSize sz = [str sizeWithAttributes:attrs];
        return {static_cast<float>(sz.width), static_cast<float>(sz.height)};
    }

    Painter::FontMetrics metrics(float font_size, FontFamily family = FontFamily::System) override {
        NSFont *font = macos::ns_font(font_size, family);
        float ascent = static_cast<float>(font.ascender);
        float descent = static_cast<float>(-font.descender);
        return {ascent, descent, ascent + descent};
    }

    void draw_text(Painter &p, std::string_view text, Point pos, Color const &c, float font_size,
                   FontFamily family, Painter::TextOrientation orientation, bool bold,
                   bool italic) override {
        auto *cgp = dynamic_cast<CoreGraphicsPainter *>(&p);
        if (!cgp) {
            return;
        }

        CGContextRef ctx = cgp->context();
        NSFont *font = macos::ns_font(font_size, family, bold, italic);
        NSString *str = [[NSString alloc] initWithBytes:text.data()
                                                 length:text.size()
                                               encoding:NSUTF8StringEncoding];
        if (!str) {
            return;
        }
        NSDictionary *attrs = @{
            NSFontAttributeName : font,
            NSForegroundColorAttributeName : [NSColor colorWithRed:c.r green:c.g blue:c.b alpha:c.a]
        };
        NSAttributedString *astr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)astr);
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx, pos.x, pos.y);
        if (orientation == Painter::TextOrientation::VerticalCCW) {
            CGContextRotateCTM(ctx, -M_PI / 2.0);
        } else if (orientation == Painter::TextOrientation::VerticalCW) {
            CGContextRotateCTM(ctx, M_PI / 2.0);
        }
        CGContextScaleCTM(ctx, 1.0, -1.0);
        CGContextSetTextPosition(ctx, 0, 0);
        CTLineDraw(line, ctx);
        CGContextRestoreGState(ctx);
        CFRelease(line);
    }
};

static CoreGraphicsTextRasterizer s_mac_rasterizer;

} // namespace svision3

@interface TKNWindowDelegate : NSObject <NSWindowDelegate>
@property(nonatomic, assign) svision3::Window *owner;
@end

@implementation TKNWindowDelegate
// The close button and Cmd+W go through Window::request_close(), which closes
// the NSWindow itself (via -close, which doesn't ask the delegate again) unless
// on_close_requested refuses.
- (BOOL)windowShouldClose:(NSWindow *)sender {
    if (!self.owner) {
        return YES;
    }
    self.owner->request_close();
    return NO;
}
- (NSSize)windowWillResize:(NSWindow *)sender toSize:(NSSize)frameSize {
    if (!self.owner) {
        return frameSize;
    }
    NSRect cr =
        [sender contentRectForFrameRect:NSMakeRect(0, 0, frameSize.width, frameSize.height)];
    auto mn = self.owner->min_size();
    auto mx = self.owner->max_size();
    if (mn.width > 0 && cr.size.width < mn.width) {
        cr.size.width = mn.width;
    }
    if (mn.height > 0 && cr.size.height < mn.height) {
        cr.size.height = mn.height;
    }
    if (mx.width > 0 && cr.size.width > mx.width) {
        cr.size.width = mx.width;
    }
    if (mx.height > 0 && cr.size.height > mx.height) {
        cr.size.height = mx.height;
    }
    return [sender frameRectForContentRect:cr].size;
}
- (void)windowDidBecomeKey:(NSNotification *)notification {
    if (self.owner) {
        self.owner->handle_activate(true);
    }
}
- (void)windowDidResignKey:(NSNotification *)notification {
    if (self.owner) {
        self.owner->hide_tooltip();
        self.owner->handle_activate(false);
    }
}
@end

@interface TKNTooltipWindow : NSWindow
@end
@implementation TKNTooltipWindow
- (BOOL)canBecomeKeyWindow {
    return NO;
}
- (BOOL)canBecomeMainWindow {
    return NO;
}
@end

@interface TKNTooltipView : NSView
@property(nonatomic, copy) NSString *text;
@property(nonatomic) float fontSize;
@property(nonatomic) svision3::Color bgColor;
@property(nonatomic) svision3::Color borderColor;
@property(nonatomic) svision3::Color textColor;
@property(nonatomic) float cornerRadius;
@property(nonatomic) float borderWidth;
@property(nonatomic) float padding;
@end

@implementation TKNTooltipView
- (BOOL)isFlipped {
    return YES;
}
- (void)drawRect:(NSRect)dirtyRect {
    NSRect bounds = [self bounds];
    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    svision3::CoreGraphicsPainter painter(ctx, &svision3::s_mac_rasterizer);
    svision3::Rect r{0, 0, static_cast<float>(bounds.size.width),
                    static_cast<float>(bounds.size.height)};
    painter.fill_rounded_rect(r, self.bgColor, self.cornerRadius);
    painter.draw_rounded_rect(r, self.borderColor, self.cornerRadius, self.borderWidth);
    auto fm = painter.font_metrics(self.fontSize);
    painter.draw_text(std::string([self.text UTF8String]), {self.padding, self.padding + fm.ascent},
                      self.textColor, self.fontSize);
}
@end

@interface TKNView : NSView
@property(nonatomic, assign) svision3::Window *owner;
@end

@implementation TKNView

- (BOOL)isFlipped {
    return YES;
}
- (BOOL)acceptsFirstResponder {
    return YES;
}

- (void)drawRect:(NSRect)dirtyRect {
    if (!self.owner) {
        return;
    }
    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    svision3::CoreGraphicsPainter painter(ctx, &svision3::s_mac_rasterizer);
    self.owner->handle_paint(painter);
}

- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    if (self.owner) {
        self.owner->handle_resize(
            {static_cast<float>(newSize.width), static_cast<float>(newSize.height)});
        [self setNeedsDisplay:YES];
    }
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if (self.owner && self.window) {
        self.owner->handle_scale_changed(static_cast<float>(self.window.backingScaleFactor));
    }
}

- (svision3::Point)convertMouseEvent:(NSEvent *)event {
    NSPoint loc = [self convertPoint:[event locationInWindow] fromView:nil];
    return {static_cast<float>(loc.x), static_cast<float>(loc.y)};
}

- (void)mouseDown:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    NSEventModifierFlags mods = [event modifierFlags];
    svision3::MouseEvent e;
    e.type = svision3::MouseEvent::Type::Press;
    e.position = pos;
    e.button = svision3::MouseButton::Left;
    e.click_count = static_cast<int>([event clickCount]);
    e.shift = (mods & NSEventModifierFlagShift) != 0;
    e.ctrl = (mods & NSEventModifierFlagControl) != 0;
    e.alt = (mods & NSEventModifierFlagOption) != 0;
    e.super = (mods & NSEventModifierFlagCommand) != 0;
    self.owner->handle_mouse(e);
}

- (void)rightMouseDown:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Press;
    e.position = pos;
    e.button = svision3::MouseButton::Right;
    e.click_count = static_cast<int>([event clickCount]);
    self.owner->handle_mouse(e);
}

- (void)otherMouseDown:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Press;
    e.position = pos;
    // AppKit numbers other buttons 2 middle, 3 back, 4 forward: the same as MouseButton.
    e.button = static_cast<int>([event buttonNumber]);
    e.click_count = static_cast<int>([event clickCount]);
    self.owner->handle_mouse(e);
}

- (void)mouseUp:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Release;
    e.position = pos;
    e.button = svision3::MouseButton::Left;
    self.owner->handle_mouse(e);
}

- (void)rightMouseUp:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Release;
    e.position = pos;
    e.button = svision3::MouseButton::Right;
    self.owner->handle_mouse(e);
}

- (void)otherMouseUp:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Release;
    e.position = pos;
    e.button = static_cast<int>([event buttonNumber]);
    self.owner->handle_mouse(e);
}

- (void)mouseMoved:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Move;
    e.position = pos;
    self.owner->handle_mouse(e);
}

- (void)mouseExited:(NSEvent *)event {
    // Clear the hovered widget's hover state once the pointer leaves the view; moved events
    // stop at the edge and would otherwise leave it stuck hovered.
    (void)event;
    if (self.owner) {
        self.owner->handle_mouse_leave();
    }
}

- (void)mouseDragged:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Move;
    e.position = pos;
    e.type = svision3::MouseEvent::Type::Drag;
    self.owner->handle_mouse(e);
}

- (void)scrollWheel:(NSEvent *)event {
    auto pos = [self convertMouseEvent:event];
    svision3::MouseEvent e{};
    e.type = svision3::MouseEvent::Type::Scroll;
    e.position = pos;
    e.scroll_dx = static_cast<float>([event scrollingDeltaX]);
    e.scroll_dy = static_cast<float>([event scrollingDeltaY]);
    if ([event hasPreciseScrollingDeltas]) {
        e.scroll_dy *= 0.5f;
        e.scroll_dx *= 0.5f;
    } else {
        e.scroll_dy *= 20.0f;
        e.scroll_dx *= 20.0f;
    }
    self.owner->handle_mouse(e);
}

- (void)sendTabKey:(BOOL)shift {
    if (!self.owner) {
        return;
    }
    svision3::KeyEvent ke;
    ke.type = svision3::KeyEvent::Type::Press;
    ke.key = svision3::Key::Tab;
    ke.shift = shift;
    self.owner->handle_key(ke);
}
- (void)insertTab:(id)sender {
    [self sendTabKey:NO];
}
- (void)insertBacktab:(id)sender {
    [self sendTabKey:YES];
}

// macOS 15+ delivers the user's "Show contextual menu" shortcut (Ctrl+Return
// by default, configurable in System Settings) here instead of to keyDown:.
// It becomes the Menu key, without the shortcut's own modifiers, so widgets
// open their context menu at the focused item, as they do for a PC keyboard's
// menu key. Unhandled, AppKit would fake a click in the middle of the window.
- (void)contextMenuKeyDown:(NSEvent *)event {
    if (!self.owner) {
        return;
    }
    svision3::KeyEvent ke;
    ke.type = svision3::KeyEvent::Type::Press;
    ke.key = svision3::Key::Menu;
    self.owner->handle_key(ke);
}

- (void)keyDown:(NSEvent *)event {
    if (!self.owner) {
        return;
    }
    if ([event keyCode] == 48) {
        [self interpretKeyEvents:@[ event ]];
        return;
    }
    svision3::KeyEvent ke;
    ke.type = svision3::KeyEvent::Type::Press;
    NSEventModifierFlags mods = [event modifierFlags];
    ke.shift = (mods & NSEventModifierFlagShift) != 0;
    ke.ctrl = (mods & NSEventModifierFlagControl) != 0;
    ke.alt = (mods & NSEventModifierFlagOption) != 0;
    ke.super = (mods & NSEventModifierFlagCommand) != 0;
    switch ([event keyCode]) {
    case 57:
        ke.key = svision3::Key::CapsLock;
        break;
    case 49:
        ke.key = svision3::Key::Space;
        break;
    case 51:
        ke.key = svision3::Key::Backspace;
        break;
    case 117:
        ke.key = svision3::Key::Delete;
        break;
    // kVK_Help: what a PC keyboard's Insert key reports on macOS.
    case 114:
        ke.key = svision3::Key::Insert;
        break;
    // kVK_ContextualMenu
    case 110:
        ke.key = svision3::Key::Menu;
        break;
    case 123:
        ke.key = svision3::Key::Left;
        break;
    case 124:
        ke.key = svision3::Key::Right;
        break;
    case 125:
        ke.key = svision3::Key::Down;
        break;
    case 126:
        ke.key = svision3::Key::Up;
        break;
    case 115:
        ke.key = svision3::Key::Home;
        break;
    case 119:
        ke.key = svision3::Key::End;
        break;
    case 116:
        ke.key = svision3::Key::PageUp;
        break;
    case 121:
        ke.key = svision3::Key::PageDown;
        break;
    case 36:
        ke.key = svision3::Key::Enter;
        break;
    case 53:
        ke.key = svision3::Key::Escape;
        break;
    case 122:
        ke.key = svision3::Key::F1;
        break;
    case 120:
        ke.key = svision3::Key::F2;
        break;
    case 99:
        ke.key = svision3::Key::F3;
        break;
    case 118:
        ke.key = svision3::Key::F4;
        break;
    case 96:
        ke.key = svision3::Key::F5;
        break;
    case 97:
        ke.key = svision3::Key::F6;
        break;
    case 98:
        ke.key = svision3::Key::F7;
        break;
    case 100:
        ke.key = svision3::Key::F8;
        break;
    case 101:
        ke.key = svision3::Key::F9;
        break;
    case 109:
        ke.key = svision3::Key::F10;
        break;
    case 103:
        ke.key = svision3::Key::F11;
        break;
    case 111:
        ke.key = svision3::Key::F12;
        break;
    // FIXME: add missing keys
    default:
        break;
    }
    bool has_mod = ke.alt || ke.super || ke.ctrl;
    NSString *chars = has_mod ? [event charactersIgnoringModifiers] : [event characters];
    if (chars.length > 0 && ke.key == svision3::Key::NoKey) {
        unichar c = [chars characterAtIndex:0];
        if (c >= 32 && c < 127) {
            ke.text = [chars UTF8String];
        }
    }
    if (ke.super && ke.key == svision3::Key::Left) {
        ke.key = svision3::Key::Home;
    }
    if (ke.super && ke.key == svision3::Key::Right) {
        ke.key = svision3::Key::End;
    }
    self.owner->handle_key(ke);
}

- (BOOL)performKeyEquivalent:(NSEvent *)event {
    if (!self.owner) {
        return NO;
    }
    NSEventModifierFlags mods = [event modifierFlags];
    if ((mods & (NSEventModifierFlagCommand | NSEventModifierFlagControl))) {
        [self keyDown:event];
        return YES;
    }
    return [super performKeyEquivalent:event];
}

@end

namespace svision3 {

std::unique_ptr<PlatformWindow>
MacOSNativePlatformApplication::create_window(std::string_view title, Size size, Window *owner,
                                              WindowOptions options) {
    return std::make_unique<MacOSNativePlatformWindow>(title, size, owner, options);
}

// ── MacOSNativePlatformWindow ───────────────────────────────────────────────

struct MacOSNativePlatformWindow::Impl {
    TKWindow *ns_window = nil;
    TKNView *view = nil;
    TKNWindowDelegate *delegate = nil;
    NSMutableDictionary<NSNumber *, NSTimer *> *timers = nil;
    int next_timer_id = 1;
    TKNTooltipWindow *tooltip_window = nil;
    // Set by set_modal_for(): the window this one blocks while shown.
    __weak NSWindow *modal_parent = nil;
    Icon icon;
};

MacOSNativePlatformWindow::MacOSNativePlatformWindow(std::string_view title, Size size,
                                                     Window *owner, WindowOptions options)
    : impl_(std::make_unique<Impl>()), owner_(owner) {
    NSRect frame = NSMakeRect(0, 0, size.width, size.height);
    impl_->ns_window = macos::create_window(title, size, options);
    impl_->timers = [[NSMutableDictionary alloc] init];
    impl_->delegate = [[TKNWindowDelegate alloc] init];
    impl_->delegate.owner = owner;
    [impl_->ns_window setDelegate:impl_->delegate];
    impl_->view = [[TKNView alloc] initWithFrame:frame];
    impl_->view.owner = owner;
    [impl_->ns_window setContentView:impl_->view];
    NSTrackingArea *tracking = [[NSTrackingArea alloc]
        initWithRect:NSZeroRect
             options:(NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                      NSTrackingActiveAlways | NSTrackingInVisibleRect)
               owner:impl_->view
            userInfo:nil];
    [impl_->view addTrackingArea:tracking];
}

MacOSNativePlatformWindow::~MacOSNativePlatformWindow() {
    for (NSTimer *t in impl_->timers.allValues) {
        [t invalidate];
    }
    [impl_->timers removeAllObjects];
    // AppKit may still deliver an event or a delegate call; the Window is gone.
    impl_->view.owner = nullptr;
    impl_->delegate.owner = nullptr;
    macos::hide_window(impl_->ns_window, impl_->modal_parent);
}

void MacOSNativePlatformWindow::show() {
    macos::show_window(impl_->ns_window, impl_->modal_parent);
}

void MacOSNativePlatformWindow::hide() {
    macos::hide_window(impl_->ns_window, impl_->modal_parent);
}

void MacOSNativePlatformWindow::close() {
    macos::hide_window(impl_->ns_window, impl_->modal_parent);
    [impl_->ns_window close];
}

void MacOSNativePlatformWindow::set_modal_for(PlatformWindow *parent) {
    auto *p = dynamic_cast<MacOSNativePlatformWindow *>(parent);
    impl_->modal_parent = p ? p->impl_->ns_window : nil;
    if (impl_->ns_window.visible) {
        macos::show_window(impl_->ns_window, impl_->modal_parent);
    }
}

// AppKit already sends drag and mouse-up events to the view that got the
// mouse-down, also outside the window, which is what the grab is for.
void MacOSNativePlatformWindow::grab_pointer() {}
void MacOSNativePlatformWindow::ungrab_pointer() {}

void MacOSNativePlatformWindow::set_size(Size s) {
    [impl_->ns_window setContentSize:NSMakeSize(s.width, s.height)];
}

// Cocoa's screen space has its origin at the bottom-left with y growing upward, while the toolkit
// uses top-left/y-down everywhere else. Both accessors flip through the window's own screen.
static CGFloat macos_screen_height(NSWindow *window) {
    NSScreen *screen = [window screen];
    if (!screen) {
        screen = [NSScreen mainScreen];
    }
    return [screen frame].size.height;
}

Point MacOSNativePlatformWindow::position() const {
    auto frame = [impl_->ns_window frame];
    auto screen_height = macos_screen_height(impl_->ns_window);
    return {static_cast<float>(frame.origin.x),
            static_cast<float>(screen_height - frame.origin.y - frame.size.height)};
}

void MacOSNativePlatformWindow::set_position(Point p) {
    auto frame = [impl_->ns_window frame];
    auto screen_height = macos_screen_height(impl_->ns_window);
    [impl_->ns_window setFrameOrigin:NSMakePoint(p.x, screen_height - p.y - frame.size.height)];
}

void MacOSNativePlatformWindow::request_redraw() { [impl_->view setNeedsDisplay:YES]; }

void MacOSNativePlatformWindow::set_min_size(Size s) {
    [impl_->ns_window setContentMinSize:NSMakeSize(s.width, s.height)];
}

void MacOSNativePlatformWindow::set_max_size(Size s) {
    if (s.width > 0 && s.height > 0) {
        [impl_->ns_window setContentMaxSize:NSMakeSize(s.width, s.height)];
    }
}

void MacOSNativePlatformWindow::minimize() {}
void MacOSNativePlatformWindow::maximize() {}
void MacOSNativePlatformWindow::restore() {}

void MacOSNativePlatformWindow::start_system_move(uint32_t /*serial*/) {}
void MacOSNativePlatformWindow::start_system_resize(WindowEdge edge, uint32_t /*serial*/) {}

// macOS windows have no icon of their own: this sets the application's Dock
// icon, which is the closest equivalent.
void MacOSNativePlatformWindow::set_icon(Icon const &icon) {
    impl_->icon = icon;
    if (!icon || icon->pixels.empty()) {
        return;
    }
    NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                                                                    pixelsWide:icon->width
                                                                    pixelsHigh:icon->height
                                                                 bitsPerSample:8
                                                               samplesPerPixel:4
                                                                      hasAlpha:YES
                                                                      isPlanar:NO
                                                                colorSpaceName:NSDeviceRGBColorSpace
                                                                   bytesPerRow:icon->width * 4
                                                                  bitsPerPixel:32];

    // NSBitmapImageRep with NSDeviceRGBColorSpace and 4 samples per pixel wants
    // R,G,B,A; swap if the icon is B,G,R,A.
    unsigned char *bitmap_data = [rep bitmapData];
    std::memcpy(bitmap_data, icon->pixels.data(), icon->pixels.size());
    if (icon->format == PixelFormat::BGRA) {
        pixel::swap_rb(bitmap_data, static_cast<size_t>(icon->width) * icon->height);
    }

    NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(icon->width, icon->height)];
    [image addRepresentation:rep];
    NSApp.applicationIconImage = image;
}

Icon MacOSNativePlatformWindow::get_icon() { return impl_->icon; }

int MacOSNativePlatformWindow::start_timer(float interval_sec, std::function<void()> callback,

                                           bool repeats) {
    int tid = impl_->next_timer_id++;
    auto cb = std::make_shared<std::function<void()>>(std::move(callback));
    TKNView *view = impl_->view;
    NSMutableDictionary *timers = impl_->timers;
    NSNumber *key = @(tid);
    NSTimer *timer = [NSTimer scheduledTimerWithTimeInterval:interval_sec
                                                     repeats:repeats
                                                       block:^(NSTimer *t) {
                                                         (*cb)();
                                                         [view setNeedsDisplay:YES];
                                                         if (!repeats) {
                                                             [timers removeObjectForKey:key];
                                                         }
                                                       }];
    [impl_->timers setObject:timer forKey:key];
    return tid;
}

void MacOSNativePlatformWindow::stop_timer(int timer_id) {
    NSNumber *key = @(timer_id);
    NSTimer *timer = [impl_->timers objectForKey:key];
    if (timer) {
        [timer invalidate];
        [impl_->timers removeObjectForKey:key];
    }
}

void MacOSNativePlatformWindow::set_cursor(CursorShape shape) {
    NSCursor *nc;
    switch (shape) {
    case CursorShape::IBeam:
        nc = [NSCursor IBeamCursor];
        break;
    case CursorShape::Hand:
        nc = [NSCursor pointingHandCursor];
        break;
    case CursorShape::NotAllowed:
        nc = [NSCursor operationNotAllowedCursor];
        break;
    case CursorShape::ResizeEW:
        nc = [NSCursor resizeLeftRightCursor];
        break;
    case CursorShape::ResizeNS:
        nc = [NSCursor resizeUpDownCursor];
        break;
    default:
        nc = [NSCursor arrowCursor];
        break;
    }
    [nc set];
}

void MacOSNativePlatformWindow::show_tooltip_window(std::string const &text, Point local_pos) {
    auto const &theme = Theme::current();
    float pad = theme.style.tooltip.padding, fs = theme.palette.fonts.size;
    auto tsz = s_mac_rasterizer.measure(text, fs);
    auto fm = s_mac_rasterizer.metrics(fs);
    float w = tsz.width + pad * 2, h = fm.height + pad * 2;
    NSPoint vp = NSMakePoint(local_pos.x, local_pos.y);
    NSPoint wp = [impl_->view convertPoint:vp toView:nil];
    NSPoint sp = [impl_->ns_window convertPointToScreen:wp];
    float sx = static_cast<float>(sp.x);
    float sy = static_cast<float>(sp.y) - h - 4.0f;
    NSScreen *scr = [impl_->ns_window screen] ?: [NSScreen mainScreen];
    NSRect vis = [scr visibleFrame];
    if (sx + w > vis.origin.x + vis.size.width) {
        sx = static_cast<float>(vis.origin.x + vis.size.width) - w - 2.0f;
    }
    if (sx < vis.origin.x) {
        sx = static_cast<float>(vis.origin.x) + 2.0f;
    }
    if (sy < vis.origin.y) {
        sy = static_cast<float>(sp.y) + 20.0f;
    }
    NSRect tipFrame = NSMakeRect(sx, sy, w, h);
    if (!impl_->tooltip_window) {
        impl_->tooltip_window =
            [[TKNTooltipWindow alloc] initWithContentRect:tipFrame
                                                styleMask:NSWindowStyleMaskBorderless
                                                  backing:NSBackingStoreBuffered
                                                    defer:YES];
        [impl_->tooltip_window setOpaque:NO];
        [impl_->tooltip_window setBackgroundColor:[NSColor clearColor]];
        [impl_->tooltip_window setLevel:NSStatusWindowLevel];
        [impl_->tooltip_window setIgnoresMouseEvents:YES];
        [impl_->tooltip_window setHasShadow:YES];
    }
    [impl_->tooltip_window setFrame:tipFrame display:NO];
    TKNTooltipView *tv = [[TKNTooltipView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
    tv.text = [NSString stringWithUTF8String:text.c_str()];
    tv.fontSize = fs;
    tv.bgColor = theme.palette.tooltip;
    tv.borderColor = theme.palette.border;
    tv.textColor = theme.palette.text;
    tv.cornerRadius = theme.style.corner_radius;
    tv.borderWidth = theme.style.border_width;
    tv.padding = pad;
    [impl_->tooltip_window setContentView:tv];
    [impl_->tooltip_window orderFront:nil];
}

void MacOSNativePlatformWindow::hide_tooltip_window() {
    if (impl_->tooltip_window) {
        [impl_->tooltip_window orderOut:nil];
    }
}

// UNVERIFIED: not compile-checked on macOS, please build-check before trusting. ImageData::pixels
// is now B,G,R,A straight alpha (see image.hpp). kCGBitmapByteOrder32Little |
// kCGImageAlphaPremultipliedFirst is the same "BGRA, premultiplied, little-endian" combination
// already used successfully elsewhere in this codebase for a *source* CGImage (see the tooltip
// rendering path in macos_opengl_platform.mm); CGBitmapContextCreate additionally accepts
// PremultipliedFirst/Last for a *destination* context (unlike plain, non-premultiplied
// First/Last, which it rejects), so this should be valid here too. Only the final unpremultiply
// step is new.
Icon MacOSNativePlatformWindow::capture() {
    float scale = scale_factor();
    int lw = static_cast<int>(owner_->size().width);
    int lh = static_cast<int>(owner_->size().height);
    if (lw <= 0 || lh <= 0) {
        return nullptr;
    }
    int pw = static_cast<int>(std::ceil(lw * scale));
    int ph = static_cast<int>(std::ceil(lh * scale));

    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    auto result = std::make_shared<ImageData>();
    result->width = pw;
    result->height = ph;
    result->channels = 4;
    result->pixels.resize(pw * ph * 4);

    CGContextRef ctx = CGBitmapContextCreate(
        result->pixels.data(), pw, ph, 8, pw * 4, cs,
        kCGImageAlphaPremultipliedFirst | static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Little));
    CGColorSpaceRelease(cs);
    if (!ctx) {
        return nullptr;
    }

    CGContextScaleCTM(ctx, scale, scale);
    CGContextTranslateCTM(ctx, 0, lh);
    CGContextScaleCTM(ctx, 1.0, -1.0);

    CoreGraphicsPainter painter(ctx, &s_mac_rasterizer);
    owner_->handle_paint(painter);
    CGContextRelease(ctx);

    pixel::unpremultiply(result->pixels.data(), static_cast<size_t>(pw) * ph);
    return result;
}

float MacOSNativePlatformWindow::scale_factor() const {
    return static_cast<float>(impl_->ns_window.backingScaleFactor);
}

} // namespace svision3
