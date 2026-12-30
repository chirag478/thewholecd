// Liquid Glass Shell: shared types.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using Microsoft::WRL::ComPtr;
using std::wstring;

// ---------------------------------------------------------------- geometry
struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float r() const { return x + w; }
    float b() const { return y + h; }
    float cx() const { return x + w / 2; }
    float cy() const { return y + h / 2; }
    bool has(float px, float py) const { return px >= x && py >= y && px < r() && py < b(); }
    Rect inset(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    Rect inset(float d) const { return inset(d, d); }
};
struct Color {
    float r = 0, g = 0, b = 0, a = 1;
    Color alpha(float k) const { return {r, g, b, a * k}; }
};
inline Color rgb(unsigned hex, float a = 1) {
    return {((hex >> 16) & 255) / 255.f, ((hex >> 8) & 255) / 255.f, (hex & 255) / 255.f, a};
}
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- settings
struct Look {  // everything the glass shader can be told
    float refraction = 1.0f, rim = 22, blur = 5, dispersion = 0.35f, tint = 0.26f,
          saturation = 1.25f, highlight = 0.85f, shadow = 0.9f;
};
enum Backdrop { kLive, kWallpaper, kDunes, kReel };
struct Settings {
    Look look;
    int preset = 0;            // index into kPresets, -1 = custom
    int theme = 0;             // 0 follow Windows, 1 light, 2 dark
    int backdrop = kLive;
    float radius = 24, dockSize = 54, magnify = 0.55f;
    bool replaceTaskbar = true, reserveSpace = true, autoHideDock = false, widgets = true;
    int fpsCap = 60;           // 0 = every refresh
    std::vector<wstring> pinned;
    void load();
    void save() const;
};
struct Preset { const wchar_t* name; Look look; };
extern const Preset kPresets[];
extern const int kPresetCount;

// ---------------------------------------------------------------- graphics
struct GlassPanel {
    Rect r;                    // DIPs, surface space
    float radius = 24, rim = -1, tint = -1, opacity = 1, magnify = 0, shadow = 1;
    float blur = 0;            // least blur that keeps text on the panel readable
};
struct Hit {
    Rect r;
    std::string id;
    std::function<void()> click, dbl, right;
    std::function<void(float, float)> drag;   // position inside r, 0..1
    std::function<void(float)> wheel;         // notches, + = up
};
struct Texture {
    ComPtr<ID3D11Texture2D> tex;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11ShaderResourceView> srv;
    int w = 0, h = 0;
};

// One layer of the shell: a set of glass panels with 2D content on top.
// It is drawn offscreen, then shown either in its own overlay window or,
// in demo mode, composited into the single demo window.
struct Surface {
    Texture ui, out;           // 2D content; final premultiplied image
    ComPtr<ID2D1Bitmap1> uiTarget;
    ComPtr<IDXGISwapChain1> swap;
    HWND hwnd = nullptr;
    int x = 0, y = 0, w = 0, h = 0;   // pixels, relative to the scene
    float scale = 1;
    bool visible = false, dirty = true;
    std::vector<GlassPanel> panels;
    std::vector<Hit> hits;
    std::vector<Rect> input;   // areas that take the mouse, beyond the panels
    std::function<void(Surface&)> build;

    float dipW() const { return w / scale; }
    float dipH() const { return h / scale; }
    void glass(const GlassPanel& p) { panels.push_back(p); }
    Hit& hit(const Rect& r, std::string id) {
        hits.push_back({});
        hits.back().r = r;
        hits.back().id = std::move(id);
        return hits.back();
    }
    const Hit* hitAt(float px, float py) const {
        for (size_t i = hits.size(); i-- > 0;)
            if (hits[i].r.has(px, py)) return &hits[i];
        return nullptr;
    }
    bool panelAt(float px, float py) const {
        for (auto& p : panels) if (p.r.has(px, py)) return true;
        return false;
    }
};

namespace gfx {
bool init(HMONITOR monitor, bool warpOk, wstring& error);
extern ComPtr<ID3D11Device> dev;
extern ComPtr<ID2D1DeviceContext> dc;
extern Texture scene;                                 // what glass looks through
void resizeScene(int w, int h);
void resizeSurface(Surface& s, int w, int h);
bool makeSwapChain(Surface& s, HWND hwnd, bool composition, wstring& error);
bool liveAvailable();                                 // capture can work on this PC
bool pollCapture(const std::vector<RECT>& interest);  // true: visible change behind glass
void stopCapture();
bool captureRunning();
void drawBackdrop(int backdrop, float time);          // fills the scene
void compositeToScene(const Surface& s, const std::vector<RECT>* clip);
void drawUi(Surface& s);                              // runs s.build into s.ui
void drawSurface(Surface& s, float time);             // glass + ui -> s.out
void present(Surface& s, bool vsync);
void presentScene(Surface& s, bool vsync);
bool saveScene(const wchar_t* path);
bool deviceLost();
ComPtr<ID2D1Bitmap1> bitmap(const std::vector<BYTE>& bgra, int w, int h);
}

// ---------------------------------------------------------------- 2D drawing
enum Align { kLeft, kCenter, kRight };
namespace ui {
void setOpacity(float a);                             // multiplies everything below
void fill(const Rect& r, float radius, Color c);
void stroke(const Rect& r, float radius, Color c, float width = 1);
void line(float x0, float y0, float x1, float y1, Color c, float width = 1);
void circle(float cx, float cy, float r, Color c);
void arc(float cx, float cy, float r, float from, float to, Color c, float width); // turns
void text(const wstring& s, const Rect& r, float size, int weight, Color c, Align a = kLeft);
float measure(const wstring& s, float size, int weight);
void icon(const char* name, const Rect& r, Color c, float width = 1.7f);
void image(ID2D1Bitmap1* b, const Rect& r, float alpha = 1);
void clip(const Rect& r);
void unclip();
}

// ---------------------------------------------------------------- system
struct AppWindow { HWND hwnd; wstring title, key; bool minimized; };
struct AppEntry { wstring name, key; };
namespace sys {
void init(bool demo);
void shutdown();
void runMainQueue();                                  // results from worker threads
void onMain(std::function<void()> fn);
void background(std::function<void()> fn);             // disk work, off the UI thread
ID2D1Bitmap1* shellIcon(const wstring& path);         // null while it loads
wstring displayName(const wstring& path);
std::vector<AppWindow> windows();                     // alt-tab list, front first
wstring keyForWindow(HWND h);
std::vector<RECT> visibleParts(HWND self, RECT area); // area minus windows above
void activate(HWND h);
void open(const wstring& target, const wstring& args = L"");
extern std::vector<AppEntry> apps, files;             // Spotlight index
struct Stats { float cpu = 0, mem = 0, disk = 0; ULONGLONG memUsed = 0, memTotal = 0, diskFree = 0;
               int battery = -1; bool charging = false, online = false; };
const Stats& stats();
bool pollStats();                                     // true when something changed
float volume();                                       // -1 when there is no output
bool muted();
void setVolume(float v);
void setMuted(bool m);
float brightness();                                   // -1 when unsupported
void setBrightness(float v);
void mediaKey(WORD vk);
bool windowsUsesDark();
bool startsAtSignIn();
void setStartAtSignIn(bool on);
wstring knownFolder(const GUID& id);
DWORD build();
}
namespace taskbar {
int watchdog(DWORD pid, int originalState);           // child process entry point
void replace(bool on);
bool replaced();
void keepHidden();
int heightAtBottom(HMONITOR m);                       // pixels, 0 when hidden or elsewhere
}

// ---------------------------------------------------------------- the shell
struct Theme { bool dark; Color ink, ink2, ink3, fill, fillHover, line, accent, glass, paper; };
struct MenuItem { wstring label; std::function<void()> run; bool checked = false, separator = false; const char* icon = nullptr; };
enum class Pop { None, Menu, Control, Spotlight, Settings };

struct App {
    Settings set;
    Theme th{};
    bool demo = false, running = true;
    float time = 0, dt = 0;
    Surface overlay, widgets, files;
    Pop pop = Pop::None;
    float mx = -9999, my = -9999;                     // pointer, scene pixels
    Surface* building = nullptr;                      // the layer whose build() is running
    std::string hoverId, activeId;
    bool dragStart = false;                           // true for the first drag call after a press
    float rippleX = 0, rippleY = 0, rippleStart = -100;
    float bottomInset = 0;                            // DIPs taken by a visible Windows taskbar
    HWND foreground = nullptr;                        // last real app window
    std::vector<AppWindow> windows;

    void redraw() { overlay.dirty = widgets.dirty = files.dirty = true; }
    bool hover(const std::string& id) const { return hoverId == id; }
    float anim(const std::string& id, float target, float stiffness = 420, float damping = 34);
    void setAnim(const std::string& id, float value, float velocity = 0);
    void updateTheme();
};
extern App g;

namespace shell {
void buildOverlay(Surface& s);
void buildWidgets(Surface& s);
void setPop(Pop p);
void openMenu(float x, float y, std::vector<MenuItem> items, bool above = false);
bool wantsKeyboard();
void onChar(wchar_t c);
void onKey(WPARAM vk);
void applyPreset(int i);
void tick();                                          // clock, stats, window list
bool modal();                                         // a click outside closes the popover
}
namespace files {
void build(Surface& s, Rect area);
void openFolder(const wstring& path, bool newTab = false);
void show(bool on);
bool isOpen();
void onChar(wchar_t c);
bool onKey(WPARAM vk);
extern Rect demoRect;                                 // window position in demo mode
extern std::function<void(int)> windowCommand;        // SW_* in shell mode
extern std::function<void()> requestShow;
}
