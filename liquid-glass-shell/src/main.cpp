// Windows, input and the frame loop.
//
//   LiquidGlassShell.exe                 the shell, over your desktop
//   LiquidGlassShell.exe --demo          everything inside one ordinary window
//   LiquidGlassShell.exe --restore       put the Windows taskbar back
//   ... --demo --shot out.bmp [--open files|search|control|settings|menu]
//                             [--look 0-4] [--dark|--light] [--backdrop 1-3]
#include "app.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <timeapi.h>
#include <objbase.h>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

namespace {
const wchar_t* kClass = L"LiquidGlassShell";
HINSTANCE inst;
HMONITOR monitor;
RECT mon{};                      // primary monitor, screen pixels
HWND keysWnd = nullptr;          // takes the keyboard while Spotlight is open
HWND shadowWnd = nullptr;        // soft shadow under the Files window
std::vector<HWND> catchers;      // invisible windows that take the mouse where there is glass
std::vector<RECT> catcherAt;
struct Bar { HWND hwnd = nullptr; UINT edge = 0; RECT want{}; bool on = false; } bars[2];
UINT barMessage = 0, taskbarCreated = 0;
bool overlayHidden = false, tracking = false, restart = false;
Hit pressed;                     // copy of the control under the mouse button
Surface* pressedOn = nullptr;
LARGE_INTEGER freq, start;
double lastFrame = 0;
wstring shotPath, openWhat;

double seconds() { LARGE_INTEGER n; QueryPerformanceCounter(&n); return double(n.QuadPart - start.QuadPart) / freq.QuadPart; }
void fail(const wstring& m) { MessageBoxW(nullptr, m.c_str(), L"Liquid Glass Shell", MB_ICONERROR); }

// ------------------------------------------------------------------- input
void drag(const Hit& h, float x, float y) { if (h.drag) h.drag((x - h.r.x) / h.r.w, (y - h.r.y) / h.r.h); }

// x, y in pixels inside the surface.
void mouse(Surface& s, UINT msg, float px, float py, int wheel = 0) {
    float x = px / s.scale, y = py / s.scale;
    const Hit* h = s.hitAt(x, y);
    if (&s == &g.overlay && shell::modal()) {   // only the popover itself is live
        bool inside = !s.panels.empty() && h && h->id.compare(0, 2, "m.") != 0 && h->id.compare(0, 2, "d.") != 0;
        if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
            if (!inside) {
                bool bar = h && h->id.compare(0, 2, "m.") == 0 && msg == WM_LBUTTONDOWN;
                auto click = bar ? h->click : std::function<void()>();
                bool wasMenu = g.pop == Pop::Menu;
                shell::setPop(Pop::None);
                if (click && wasMenu) click();   // slide from one menu to the next
                return;
            }
        } else if (!inside && msg == WM_MOUSEMOVE) h = nullptr;
    }
    switch (msg) {
        case WM_MOUSEMOVE: {
            if (pressedOn == &s && pressed.drag) { g.dragStart = false; drag(pressed, x, y); }
            std::string id = h ? h->id : "";
            if (id != g.hoverId) { g.hoverId = id; g.redraw(); }
            break;
        }
        case WM_LBUTTONDBLCLK:
            if (h && h->dbl) { auto f = h->dbl; f(); break; }
            [[fallthrough]];
        case WM_LBUTTONDOWN:
            if (!h) break;
            pressed = *h;
            pressedOn = &s;
            g.activeId = h->id;
            g.dragStart = true;
            drag(pressed, x, y);
            g.redraw();
            break;
        case WM_LBUTTONUP: {
            Hit p = pressed;
            bool same = pressedOn == &s && h && h->id == p.id;
            pressedOn = nullptr;
            pressed = {};
            g.activeId.clear();
            g.redraw();
            if (same && p.click) p.click();
            break;
        }
        case WM_RBUTTONUP:
            if (h && h->right) { auto f = h->right; f(); }
            break;
        case WM_MOUSEWHEEL:
            for (size_t i = s.hits.size(); i-- > 0;)
                if (s.hits[i].wheel && s.hits[i].r.has(x, y)) { auto f = s.hits[i].wheel; f(wheel / 120.f); break; }
            break;
    }
}
bool isMouse(UINT m) { return m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDOWN || m == WM_RBUTTONUP || m == WM_MOUSEWHEEL; }

void track(HWND h) {
    if (tracking) return;
    TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
    tracking = TrackMouseEvent(&t);
}
void capture(HWND h, UINT m) { if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) SetCapture(h); else if (m == WM_LBUTTONUP) ReleaseCapture(); }
void leave() { tracking = false; if (!pressedOn) { g.hoverId.clear(); g.redraw(); } }

void keyDown(WPARAM vk) {
    if (g.pop != Pop::None) shell::onKey(vk);
    else if (files::isOpen()) files::onKey(vk);
}
void charIn(wchar_t c) { if (g.pop == Pop::Spotlight) shell::onChar(c); else if (g.pop == Pop::None && files::isOpen()) files::onChar(c); }

// ------------------------------------------------------------ Files shadow
void updateShadow() {
    static int lastW = 0, lastH = 0;
    HWND f = g.files.hwnd;
    if (!f) return;
    if (!IsWindowVisible(f) || IsIconic(f) || IsZoomed(f)) { ShowWindow(shadowWnd, SW_HIDE); return; }
    RECT r;
    GetWindowRect(f, &r);
    int m = (int)(44 * g.files.scale), w = r.right - r.left + 2 * m, h = r.bottom - r.top + 2 * m;
    POINT at{r.left - m, r.top - m + m / 4};
    if (w != lastW || h != lastH) {
        lastW = w; lastH = h;
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
        BYTE* px = nullptr;
        HDC dc = CreateCompatibleDC(nullptr);
        HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&px, nullptr, 0);
        if (b) {
            // A blurred box is the product of two blurred edges, so this is one multiply per pixel.
            auto edge = [m](int i, int n) { float s = m * .36f; auto q = [s](float d) { return .5f * (1 + erff(d / (s * 1.414f))); }; return q((float)(i - m)) * q((float)(n - m - i)); };
            std::vector<float> fx(w), fy(h);
            for (int i = 0; i < w; i++) fx[i] = edge(i, w);
            for (int i = 0; i < h; i++) fy[i] = edge(i, h);
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) ((DWORD*)px)[(size_t)y * w + x] = (DWORD)(fx[x] * fy[y] * 105) << 24;
            HGDIOBJ old = SelectObject(dc, b);
            SIZE sz{w, h};
            POINT zero{};
            BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(shadowWnd, nullptr, &at, &sz, dc, &zero, 0, &bf, ULW_ALPHA);
            SelectObject(dc, old);
            DeleteObject(b);
        }
        DeleteDC(dc);
    }
    SetWindowPos(shadowWnd, f, at.x, at.y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// ----------------------------------------------------------- reserved space
void setBar(Bar& b, bool on, RECT want) {
    if (b.on && !on) { APPBARDATA d{sizeof d}; d.hWnd = b.hwnd; SHAppBarMessage(ABM_REMOVE, &d); b.on = false; return; }
    if (!on || (b.on && EqualRect(&b.want, &want))) return;
    APPBARDATA d{sizeof d};
    d.hWnd = b.hwnd;
    d.uCallbackMessage = barMessage;
    if (!b.on && !SHAppBarMessage(ABM_NEW, &d)) return;
    b.on = true;
    b.want = want;
    d.uEdge = b.edge;
    d.rc = want;
    SHAppBarMessage(ABM_QUERYPOS, &d);
    if (b.edge == ABE_TOP) d.rc.bottom = d.rc.top + (want.bottom - want.top);
    else d.rc.top = d.rc.bottom - (want.bottom - want.top);
    SHAppBarMessage(ABM_SETPOS, &d);
}
void updateBars() {
    float k = g.overlay.scale;
    bool on = g.set.reserveSpace;
    RECT t = mon, b = mon;
    t.bottom = t.top + (LONG)(41 * k);
    b.bottom -= (LONG)(g.bottomInset * k);          // sit above the taskbar while it is showing
    b.top = b.bottom - (LONG)((g.set.dockSize + 32) * k);
    setBar(bars[0], on, t);
    setBar(bars[1], on && !g.set.autoHideDock, b);
}

// ------------------------------------------------------------------- frame
bool fullScreenApp() {
    HWND f = GetForegroundWindow();
    if (!f || f == GetDesktopWindow() || f == GetShellWindow()) return false;
    DWORD pid;
    GetWindowThreadProcessId(f, &pid);
    wchar_t c[64] = L"";
    GetClassNameW(f, c, 64);
    if (pid == GetCurrentProcessId() || !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW") || !IsWindowVisible(f)) return false;
    if (!wcscmp(c, L"Windows.UI.Core.CoreWindow") || !wcscmp(c, L"XamlExplorerHostIslandWindow")) return false;   // Start, Task View
    RECT r;
    GetWindowRect(f, &r);
    LONG_PTR style = GetWindowLongPtrW(f, GWL_STYLE);
    return r.left <= mon.left && r.top <= mon.top && r.right >= mon.right && r.bottom >= mon.bottom && (style & WS_CAPTION) != WS_CAPTION && !IsZoomed(f);
}

void placeCatchers() {
    std::vector<RECT> want;
    auto add = [&](const Rect& r) {
        float k = g.overlay.scale;
        want.push_back({mon.left + (LONG)floorf(r.x * k), mon.top + (LONG)floorf(r.y * k), mon.left + (LONG)ceilf(r.r() * k), mon.top + (LONG)ceilf(r.b() * k)});
    };
    if (!overlayHidden) {
        if (shell::modal()) want.push_back(mon);
        else {
            for (auto& r : g.overlay.input) add(r);
            for (auto& p : g.overlay.panels) add(p.r);
        }
    }
    for (size_t i = 0; i < catchers.size(); i++) {
        RECT r = i < want.size() ? want[i] : RECT{};
        if (EqualRect(&r, &catcherAt[i])) continue;
        catcherAt[i] = r;
        SetWindowPos(catchers[i], HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | (IsRectEmpty(&r) ? SWP_HIDEWINDOW : SWP_SHOWWINDOW));
    }
}

RECT surfaceRect(const Surface& s) { return {s.x, s.y, s.x + s.w, s.y + s.h}; }
std::vector<RECT> clipFor(const Surface& s) {   // which parts of our own window are really on show
    RECT screen = surfaceRect(s);
    OffsetRect(&screen, mon.left, mon.top);
    auto v = sys::visibleParts(s.hwnd, screen);
    for (auto& r : v) OffsetRect(&r, -mon.left, -mon.top);
    return v;
}

bool pointerMoved() {
    POINT p;
    if (!GetCursorPos(&p)) return false;
    if (g.demo) ScreenToClient(g.overlay.hwnd, &p); else { p.x -= mon.left; p.y -= mon.top; }
    if ((float)p.x == g.mx && (float)p.y == g.my) return false;
    float ox = g.mx, oy = g.my;
    g.mx = (float)p.x; g.my = (float)p.y;
    for (Surface* s : {&g.overlay, &g.files, &g.widgets}) {   // its light only matters near glass
        if (!s->visible) continue;
        for (auto& q : s->panels) {
            Rect r = q.r.inset(-110);
            for (auto& pt : {std::make_pair(ox, oy), std::make_pair(g.mx, g.my)})
                if (r.has((pt.first - s->x) / s->scale, (pt.second - s->y) / s->scale)) {
                    if (s == &g.overlay) s->dirty = true;   // the dock's fisheye follows the pointer
                    return true;
                }
        }
        for (auto& r : s->input) if (r.has(g.mx / s->scale, g.my / s->scale)) { s->dirty = true; return true; }
    }
    return false;
}

bool frame(bool force = false) {
    double t = seconds();
    double gap = g.set.fpsCap > 0 ? 1.0 / g.set.fpsCap : 0.004;
    if (!force && t - lastFrame < gap * .92) return false;

    sys::runMainQueue();
    shell::tick();
    if (!g.demo) {
        bool hide = fullScreenApp();
        if (hide != overlayHidden) {   // stay out of the way of games and full-screen video
            overlayHidden = hide;
            ShowWindow(g.overlay.hwnd, hide ? SW_HIDE : SW_SHOWNA);
            if (hide) { gfx::stopCapture(); if (g.pop != Pop::None) shell::setPop(Pop::None); }
            g.redraw();
            placeCatchers();
        }
        updateBars();
        if (overlayHidden) return false;
    }
    g.widgets.visible = g.set.widgets;
    g.files.visible = files::isOpen() && (g.demo || (g.files.hwnd && IsWindowVisible(g.files.hwnd) && !IsIconic(g.files.hwnd)));
    if (g.demo) {
        g.files.x = (int)(files::demoRect.x * g.files.scale);
        g.files.y = (int)(files::demoRect.y * g.files.scale);
        // Keep some of the title bar reachable
        g.files.x = std::max(-g.files.w + 120, std::min(g.files.x, gfx::scene.w - 120));
        g.files.y = std::min(g.files.y, gfx::scene.h - 60);
    }

    bool live = !g.demo && g.set.backdrop == kLive && gfx::liveAvailable();
    bool changed = pointerMoved();
    if (live) {
        std::vector<RECT> interest;
        for (Surface* s : {&g.overlay, &g.widgets, &g.files}) if (s->visible)
            for (auto& p : s->panels) {
                Rect r = p.r.inset(-(8 + std::max(g.set.look.blur, 18.f) + g.set.look.rim * g.set.look.refraction));
                float k = s->scale;
                interest.push_back({s->x + (LONG)(r.x * k), s->y + (LONG)(r.y * k), s->x + (LONG)(r.r() * k), s->y + (LONG)(r.b() * k)});
            }
        changed |= gfx::pollCapture(interest);
    } else if (gfx::captureRunning()) gfx::stopCapture();
    bool rippling = g.time - g.rippleStart < 1.6f;
    bool moving = g.set.backdrop == kReel || g.set.backdrop == kDunes;
    bool dirty = g.overlay.dirty || (g.widgets.visible && g.widgets.dirty) || (g.files.visible && g.files.dirty);
    if (!force && !changed && !rippling && !moving && !dirty) return false;

    g.dt = (float)std::min(t - lastFrame, 1.0 / 30);
    g.time = (float)t;
    lastFrame = t;
    for (Surface* s : {&g.widgets, &g.files, &g.overlay}) if (s->dirty && (s->visible || s == &g.overlay)) gfx::drawUi(*s);
    if (!g.demo) placeCatchers();

    gfx::drawBackdrop(g.set.backdrop, g.time);
    static bool hadWidgets = false;
    if (g.widgets.visible || hadWidgets) {
        if (!g.widgets.visible) gfx::drawUi(g.widgets);   // one last, empty frame
        gfx::drawSurface(g.widgets, g.time);
        if (!g.demo) gfx::present(g.widgets, false);
        if (g.widgets.visible) {
            auto clip = g.demo ? std::vector<RECT>() : clipFor(g.widgets);
            gfx::compositeToScene(g.widgets, g.demo ? nullptr : &clip);
        }
        hadWidgets = g.widgets.visible;
    }
    if (g.files.visible) {
        gfx::drawSurface(g.files, g.time);
        if (!g.demo) gfx::present(g.files, false);
        auto clip = g.demo ? std::vector<RECT>() : clipFor(g.files);
        gfx::compositeToScene(g.files, g.demo ? nullptr : &clip);
    }
    gfx::drawSurface(g.overlay, g.time);
    if (g.demo) {
        gfx::compositeToScene(g.overlay, nullptr);
        gfx::presentScene(g.overlay, true);
    } else gfx::present(g.overlay, true);
    if (gfx::deviceLost()) { restart = true; g.running = false; }
    return true;
}

// ------------------------------------------------------- window procedures
LRESULT CALLBACK shellProc(HWND h, UINT m, WPARAM w, LPARAM l) {   // overlay, widgets, catchers, keys, bars
    if (m == taskbarCreated && taskbarCreated && h == g.overlay.hwnd) {   // Explorer restarted
        for (auto& b : bars) b.on = false;
        taskbar::keepHidden();
    }
    if (m == barMessage && barMessage) return 0;   // positions are re-checked every frame
    if (isMouse(m)) {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (m != WM_MOUSEWHEEL) ClientToScreen(h, &p);
        track(h);
        capture(h, m);
        mouse(g.overlay, m, (float)(p.x - mon.left), (float)(p.y - mon.top), m == WM_MOUSEWHEEL ? GET_WHEEL_DELTA_WPARAM(w) : 0);
        return 0;
    }
    switch (m) {
        case WM_MOUSELEAVE: leave(); return 0;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: if (h == keysWnd) { keyDown(w); return 0; } break;
        case WM_CHAR: if (h == keysWnd) { charIn((wchar_t)w); return 0; } break;
        case WM_ACTIVATE: if (h == keysWnd && LOWORD(w) == WA_INACTIVE && g.pop == Pop::Spotlight) { g.pop = Pop::None; g.redraw(); } return 0;
        case WM_WINDOWPOSCHANGING: if (h == g.widgets.hwnd && h) ((WINDOWPOS*)l)->hwndInsertAfter = HWND_BOTTOM; break;
        case WM_DISPLAYCHANGE: case WM_DPICHANGED: if (h == g.overlay.hwnd) { restart = true; g.running = false; } return 0;
        case WM_QUERYENDSESSION: return TRUE;
        case WM_ENDSESSION: if (w && h == g.overlay.hwnd) taskbar::replace(false); return 0;
        case WM_CLOSE: if (h == g.overlay.hwnd) g.running = false; return 0;
        case WM_PAINT: ValidateRect(h, nullptr); return 0;
        case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK filesProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Surface& s = g.files;
    if (isMouse(m)) {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (m == WM_MOUSEWHEEL) ScreenToClient(h, &p);
        track(h);
        capture(h, m);
        mouse(s, m, (float)p.x, (float)p.y, m == WM_MOUSEWHEEL ? GET_WHEEL_DELTA_WPARAM(w) : 0);
        return 0;
    }
    switch (m) {
        case WM_NCCALCSIZE: if (w) return 0; break;            // no system frame: the glass is the window
        case WM_NCACTIVATE: return TRUE;
        case WM_NCHITTEST: {
            POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            ScreenToClient(h, &p);
            int e = (int)(7 * s.scale);
            if (!IsZoomed(h)) {
                bool L = p.x < e, R = p.x >= s.w - e, T = p.y < e, B = p.y >= s.h - e;
                if (T) return L ? HTTOPLEFT : R ? HTTOPRIGHT : HTTOP;
                if (B) return L ? HTBOTTOMLEFT : R ? HTBOTTOMRIGHT : HTBOTTOM;
                if (L) return HTLEFT;
                if (R) return HTRIGHT;
            }
            return p.y < 46 * s.scale && !s.hitAt(p.x / s.scale, p.y / s.scale) ? HTCAPTION : HTCLIENT;
        }
        case WM_GETMINMAXINFO: {
            auto i = (MINMAXINFO*)l;
            RECT a;
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
            i->ptMaxPosition = {a.left - mon.left, a.top - mon.top};
            i->ptMaxSize = i->ptMaxTrackSize = {a.right - a.left, a.bottom - a.top};
            i->ptMinTrackSize = {(LONG)(460 * s.scale), (LONG)(300 * s.scale)};
            return 0;
        }
        case WM_WINDOWPOSCHANGED: {
            RECT r;
            GetWindowRect(h, &r);
            if (!IsIconic(h)) {
                s.x = r.left - mon.left; s.y = r.top - mon.top;
                gfx::resizeSurface(s, r.right - r.left, r.bottom - r.top);
            }
            updateShadow();
            s.dirty = true;
            return 0;
        }
        case WM_ENTERSIZEMOVE: SetTimer(h, 1, 8, nullptr); return 0;   // Windows runs its own loop while dragging
        case WM_EXITSIZEMOVE: KillTimer(h, 1); return 0;
        case WM_TIMER: frame(); return 0;
        case WM_MOUSELEAVE: leave(); return 0;
        case WM_KEYDOWN: keyDown(w); return 0;
        case WM_SYSKEYDOWN: if (w != VK_F4 && w != VK_SPACE) { keyDown(w); return 0; } break;
        case WM_CHAR: charIn((wchar_t)w); return 0;
        case WM_CLOSE: files::show(false); return 0;
        case WM_PAINT: ValidateRect(h, nullptr); return 0;
        case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK demoProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (isMouse(m)) {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (m == WM_MOUSEWHEEL) ScreenToClient(h, &p);
        track(h);
        capture(h, m);
        float x = (float)p.x, y = (float)p.y, dx = x / g.overlay.scale, dy = y / g.overlay.scale;
        bool onTop = shell::modal() || g.overlay.panelAt(dx, dy) || g.overlay.hitAt(dx, dy);
        Surface* s = pressedOn ? pressedOn : onTop ? &g.overlay : g.files.visible && g.files.panelAt((x - g.files.x) / g.files.scale, (y - g.files.y) / g.files.scale) ? &g.files : &g.overlay;
        mouse(*s, m, x - (pressedOn ? 0 : s->x), y - (pressedOn ? 0 : s->y), m == WM_MOUSEWHEEL ? GET_WHEEL_DELTA_WPARAM(w) : 0);
        return 0;
    }
    switch (m) {
        case WM_SIZE:
            if (w != SIZE_MINIMIZED && g.overlay.swap) {
                int W = std::max(320, (int)LOWORD(l)), H = std::max(240, (int)HIWORD(l));
                gfx::resizeScene(W, H);
                gfx::resizeSurface(g.overlay, W, H);
                gfx::resizeSurface(g.widgets, W, H);
                frame(true);
            }
            return 0;
        case WM_ENTERSIZEMOVE: SetTimer(h, 1, 8, nullptr); return 0;
        case WM_EXITSIZEMOVE: KillTimer(h, 1); return 0;
        case WM_TIMER: frame(); return 0;
        case WM_MOUSELEAVE: leave(); return 0;
        case WM_KEYDOWN: keyDown(w); return 0;
        case WM_SYSKEYDOWN: if (w != VK_F4 && w != VK_SPACE) { keyDown(w); return 0; } break;
        case WM_CHAR: charIn((wchar_t)w); return 0;
        case WM_CLOSE: g.running = false; return 0;
        case WM_PAINT: ValidateRect(h, nullptr); return 0;
        case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, m, w, l);
}

HWND window(const wchar_t* cls, DWORD ex, DWORD style, RECT r, const wchar_t* title) {
    return CreateWindowExW(ex, cls, title, style, r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
}

bool createDemo(wstring& error) {
    RECT a;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
    UINT dpi = GetDpiForSystem();
    float k = dpi / 96.f;
    int w = std::min((int)(1360 * k), (int)(a.right - a.left)), h = std::min((int)(840 * k), (int)(a.bottom - a.top));
    RECT r{a.left + (a.right - a.left - w) / 2, a.top + (a.bottom - a.top - h) / 2, 0, 0};
    r.right = r.left + w; r.bottom = r.top + h;
    DWORD style = shotPath.empty() ? WS_OVERLAPPEDWINDOW : WS_POPUP;
    HWND d = window(L"LiquidGlassDemo", 0, style, r, L"Liquid Glass Shell \u2013 demo window");
    if (!d) { error = L"Could not create the demo window."; return false; }
    GetClientRect(d, &r);
    for (Surface* s : {&g.overlay, &g.widgets, &g.files}) { s->hwnd = d; s->scale = k; }
    gfx::resizeScene(r.right, r.bottom);
    gfx::resizeSurface(g.overlay, r.right, r.bottom);
    gfx::resizeSurface(g.widgets, r.right, r.bottom);
    auto& q = files::demoRect;
    q.w = std::min(q.w, r.right / k - 40);
    q.h = std::min(q.h, r.bottom / k - 170);
    q.x = clampf(q.x, 20, std::max(20.f, r.right / k - q.w - 350));
    gfx::resizeSurface(g.files, (int)((q.w + 96) * k), (int)((q.h + 96) * k));   // room for its shadow
    g.files.build = [](Surface& s) { files::build(s, {48, 48, files::demoRect.w, files::demoRect.h}); };
    if (!gfx::makeSwapChain(g.overlay, d, false, error)) return false;
    ShowWindow(d, SW_SHOW);
    files::show(true);
    return true;
}

bool createShell(wstring& error) {
    const DWORD glass = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP;
    float k = GetDpiForSystem() / 96.f;
    int w = mon.right - mon.left, h = mon.bottom - mon.top;
    gfx::resizeScene(w, h);
    auto exclude = [](HWND h) { if (sys::build() >= 19041) SetWindowDisplayAffinity(h, WDA_EXCLUDEFROMCAPTURE); };

    g.widgets.hwnd = window(kClass, glass, WS_POPUP, mon, L"Liquid Glass widgets");
    g.overlay.hwnd = window(kClass, glass | WS_EX_TOPMOST, WS_POPUP, mon, L"Liquid Glass");
    for (Surface* s : {&g.widgets, &g.overlay}) {
        if (!s->hwnd) { error = L"Could not create the overlay window."; return false; }
        SetPropW(s->hwnd, L"NonRudeHWND", (HANDLE)1);   // tells Windows this is not a full-screen app
        SetLayeredWindowAttributes(s->hwnd, 0, 255, LWA_ALPHA);
        k = GetDpiForWindow(s->hwnd) / 96.f;   // the system DPI is only read at sign-in
        s->scale = k;
        gfx::resizeSurface(*s, w, h);
        if (!gfx::makeSwapChain(*s, s->hwnd, true, error)) return false;
        exclude(s->hwnd);
    }

    RECT zero{};
    shadowWnd = window(kClass, WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT, WS_POPUP, zero, L"");
    exclude(shadowWnd);
    int fw = std::min((int)(940 * k), w - 80), fh = std::min((int)(600 * k), h - 200);
    RECT fr{mon.left + (w - fw) / 2, mon.top + (h - fh) / 2 - 20, 0, 0};
    fr.right = fr.left + fw; fr.bottom = fr.top + fh;
    g.files.scale = k;
    g.files.w = g.files.h = 0;
    gfx::resizeSurface(g.files, fw, fh);
    HWND f = window(L"LiquidGlassFiles", WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP, WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX, fr, L"Files");
    if (!f) { error = L"Could not create the Files window."; return false; }
    g.files.hwnd = f;
    if (!gfx::makeSwapChain(g.files, f, true, error)) return false;
    exclude(f);
    DWORD off = 1 /*DWMNCRP_DISABLED*/, square = 1 /*DWMWCP_DONOTROUND*/;   // the shader rounds the corners itself
    DwmSetWindowAttribute(f, DWMWA_NCRENDERING_POLICY, &off, sizeof off);
    DwmSetWindowAttribute(f, (DWORD)33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &square, sizeof square);
    g.files.build = [](Surface& s) { files::build(s, {0, 0, s.dipW(), s.dipH()}); };
    files::windowCommand = [f](int c) { ShowWindow(f, c == SW_MAXIMIZE && IsZoomed(f) ? SW_RESTORE : c); };
    files::requestShow = [f] {
        if (files::isOpen()) {
            if (IsIconic(f)) ShowWindow(f, SW_RESTORE);
            else ShowWindow(f, SW_SHOW);
            SetForegroundWindow(f);
        } else ShowWindow(f, SW_HIDE);
        updateShadow();
    };

    for (int i = 0; i < 10; i++) {
        HWND c = window(kClass, WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, WS_POPUP, zero, L"");
        SetLayeredWindowAttributes(c, 0, 1, LWA_ALPHA);   // 1/255: invisible, but still takes the mouse
        exclude(c);
        catchers.push_back(c);
        catcherAt.push_back({});
    }
    RECT dot{mon.left, mon.top, mon.left + 1, mon.top + 1};
    keysWnd = window(kClass, WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, WS_POPUP, dot, L"Liquid Glass search");
    SetLayeredWindowAttributes(keysWnd, 0, 1, LWA_ALPHA);
    bars[0].edge = ABE_TOP;
    bars[1].edge = ABE_BOTTOM;
    for (auto& b : bars) b.hwnd = window(kClass, WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, WS_POPUP, zero, L"");

    if (!frame(true)) {}
    SetWindowPos(g.widgets.hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    ShowWindow(g.overlay.hwnd, SW_SHOWNA);
    if (g.set.replaceTaskbar) taskbar::replace(true);
    return true;
}

LONG WINAPI onCrash(EXCEPTION_POINTERS*) { taskbar::replace(false); return EXCEPTION_CONTINUE_SEARCH; }
}  // namespace

int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    inst = h;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int look = -1, theme = -1, back = -1;
    bool relaunched = false;
    for (int i = 1; i < argc; i++) {
        wstring a = argv[i];
        bool more = i + 1 < argc;
        if (a == L"--watchdog" && i + 2 < argc) return taskbar::watchdog(wcstoul(argv[i + 1], nullptr, 10), _wtoi(argv[i + 2]));
        if (a == L"--restore") {
            HWND bar = FindWindowW(L"Shell_TrayWnd", nullptr);
            APPBARDATA d{sizeof d};
            d.hWnd = bar;
            d.lParam = ABS_ALWAYSONTOP;
            SHAppBarMessage(ABM_SETSTATE, &d);
            ShowWindow(bar, SW_SHOWNA);
            return 0;
        }
        if (a == L"--demo") g.demo = true;
        if (a == L"--restarted") relaunched = true;
        if (a == L"--dark") theme = 2;
        if (a == L"--light") theme = 1;
        if (a == L"--shot" && more) shotPath = argv[++i];
        if (a == L"--open" && more) openWhat = argv[++i];
        if (a == L"--look" && more) look = _wtoi(argv[++i]);
        if (a == L"--backdrop" && more) back = _wtoi(argv[++i]);
    }
    LocalFree(argv);

    if (!g.demo) {
        HANDLE mx = CreateMutexW(nullptr, FALSE, L"Local\\LiquidGlassShell");
        if (WaitForSingleObject(mx, relaunched ? 8000 : 0) == WAIT_TIMEOUT) { MessageBoxW(nullptr, L"Liquid Glass is already running.", L"Liquid Glass Shell", MB_ICONINFORMATION); return 0; }
        SetUnhandledExceptionFilter(onCrash);
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
    timeBeginPeriod(1);
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);

    g.set.load();
    if (g.demo && g.set.backdrop == kLive) g.set.backdrop = kDunes;
    if (!g.demo && g.set.backdrop > kWallpaper) g.set.backdrop = kLive;
    if (look >= 0 && look < kPresetCount) { g.set.look = kPresets[look].look; g.set.preset = look; }
    if (theme >= 0) g.set.theme = theme;
    if (g.demo && back >= kWallpaper && back <= kReel) g.set.backdrop = back;
    g.updateTheme();

    monitor = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(monitor, &mi);
    mon = mi.rcMonitor;

    wstring error;
    if (!gfx::init(monitor, true, error)) { fail(error); return 1; }
    WNDCLASSW wc{};
    wc.hInstance = inst;
    wc.style = CS_DBLCLKS;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = shellProc; wc.lpszClassName = kClass; wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);
    wc.hbrBackground = nullptr;
    wc.lpfnWndProc = filesProc; wc.lpszClassName = L"LiquidGlassFiles";
    RegisterClassW(&wc);
    wc.lpfnWndProc = demoProc; wc.lpszClassName = L"LiquidGlassDemo";
    RegisterClassW(&wc);
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    barMessage = RegisterWindowMessageW(L"LiquidGlassAppBar");

    sys::init(g.demo);
    g.overlay.visible = true;
    g.overlay.build = shell::buildOverlay;
    g.widgets.build = shell::buildWidgets;
    if (!(g.demo ? createDemo(error) : createShell(error))) {
        fail(error + L"\n\nYou can still try the shell in a window: run it with --demo.");
        return 1;
    }
    if (!g.demo) {
        if (!RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_NOREPEAT, VK_SPACE)) RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE);
        RegisterHotKey(nullptr, 2, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'Q');
    }

    Pop lastPop = Pop::None;
    while (g.running) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) g.running = false;
            if (m.message == WM_HOTKEY && !m.hwnd) { if (m.wParam == 1) shell::setPop(Pop::Spotlight); else g.running = false; }
            // In the demo window Ctrl+Space is an ordinary shortcut, not a global one.
            if (g.demo && m.message == WM_KEYDOWN && m.wParam == VK_SPACE && GetKeyState(VK_CONTROL) < 0) { shell::setPop(Pop::Spotlight); continue; }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (g.pop != lastPop) {
            if (g.pop == Pop::Spotlight && keysWnd) { ShowWindow(keysWnd, SW_SHOW); SetForegroundWindow(keysWnd); SetFocus(keysWnd); }
            else if (lastPop == Pop::Spotlight && keysWnd) ShowWindow(keysWnd, SW_HIDE);
            lastPop = g.pop;
        }
        if (!shotPath.empty()) {
            double t = seconds();
            if (t > 1.2 && !openWhat.empty()) {
                if (openWhat == L"search") { shell::setPop(Pop::Spotlight); for (wchar_t c : wstring(L"12*7+3")) shell::onChar(c); }
                if (openWhat == L"control") shell::setPop(Pop::Control);
                if (openWhat == L"settings") shell::setPop(Pop::Settings);
                if (openWhat == L"menu") for (auto& i : g.overlay.hits) if (i.id == "m.view") { auto f = i.click; f(); break; }
                if (openWhat == L"none") files::show(false);
                openWhat.clear();
            }
            if (t > 3.5) { frame(true); bool ok = gfx::saveScene(shotPath.c_str()); return ok ? 0 : 2; }
        }
        if (!frame()) MsgWaitForMultipleObjectsEx(0, nullptr, overlayHidden ? 60 : g.overlay.dirty ? 2 : 7, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }

    taskbar::replace(false);
    for (auto& b : bars) setBar(b, false, {});
    g.set.save();
    for (Surface* s : {&g.overlay, &g.widgets, &g.files}) if (s->hwnd) ShowWindow(s->hwnd, SW_HIDE);
    gfx::stopCapture();
    if (restart) {   // the display changed or the graphics driver reset: start fresh
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        wstring cmd = L"\"" + wstring(exe) + L"\" --restarted" + (g.demo ? L" --demo" : L"");
        STARTUPINFOW si{sizeof si};
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(exe, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
    timeEndPeriod(1);
    ExitProcess(0);   // worker threads may be waiting on a slow disk; do not wait for them
}
