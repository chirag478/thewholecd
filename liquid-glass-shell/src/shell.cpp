// The shell itself: menu bar, dock, Control Center, Spotlight, settings, widgets.
// Everything is redrawn from state each time it changes (immediate mode).
#include "app.h"
#include <shellapi.h>
#include <cwctype>
#include <set>

App g;

// ----------------------------------------------------------------- springs
namespace { struct Spring { float v, vel; }; std::unordered_map<std::string, Spring> springs; }

float App::anim(const std::string& id, float target, float k, float c) {
    auto it = springs.find(id);
    if (it == springs.end()) { springs[id] = {target, 0}; return target; }
    Spring& s = it->second;
    for (int i = 0; i < 4; i++) {
        float h = dt / 4;
        s.vel += ((target - s.v) * k - s.vel * c) * h;
        s.v += s.vel * h;
    }
    float unit = std::max(0.001f, fabsf(target) * 0.0008f);
    if (fabsf(s.v - target) < unit && fabsf(s.vel) < unit * 20) s = {target, 0};
    else if (building) building->dirty = true;
    return s.v;
}
void App::setAnim(const std::string& id, float v, float vel) { springs[id] = {v, vel}; redraw(); }

void App::updateTheme() {
    bool d = set.theme == 2 || (set.theme == 0 && sys::windowsUsesDark());
    if (d) th = {true, rgb(0xF6F7F9), rgb(0xF6F7F9, .72f), rgb(0xF6F7F9, .48f), rgb(0xFFFFFF, .12f), rgb(0xFFFFFF, .22f),
                 rgb(0xFFFFFF, .14f), rgb(0x4DA3FF), rgb(0x14171C), rgb(0x1B1E24)};
    else th = {false, rgb(0x15181D), rgb(0x15181D, .72f), rgb(0x15181D, .52f), rgb(0xFFFFFF, .42f), rgb(0xFFFFFF, .70f),
               rgb(0x0B1220, .12f), rgb(0x0A6CFF), rgb(0xF7F9FC), rgb(0xFFFFFF)};
    redraw();
}

namespace shell {
namespace {
const float kBarH = 30, kBarY = 6;
std::vector<MenuItem> menu;
float menuX = 0, menuY = 0;
bool menuAbove = false;
wstring query;
int selected = 0;
struct Result { wstring title, sub, path; const char* icon; std::function<void()> run; };
std::vector<Result> results;
HWND beforeSearch = nullptr;

void saveSoon() {   // sliders fire constantly: write once they settle
    static UINT_PTR id = 0;
    id = SetTimer(nullptr, id, 500, [](HWND, UINT, UINT_PTR t, DWORD) { KillTimer(nullptr, t); id = 0; g.set.save(); });
}
wstring lower(wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
wstring baseName(const wstring& p) { return lower(p.substr(p.find_last_of(L"\\/") + 1)); }
bool sameApp(const wstring& a, const wstring& b) { return !a.empty() && (_wcsicmp(a.c_str(), b.c_str()) == 0 || baseName(a) == baseName(b)); }
void rippleAtPointer() { g.rippleX = g.mx; g.rippleY = g.my; g.rippleStart = g.time; }
void keyChord(std::initializer_list<WORD> keys) {
    std::vector<INPUT> in;
    for (WORD k : keys) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = k; in.push_back(i); }
    for (size_t n = in.size(); n-- > 0;) { INPUT i = in[n]; i.ki.dwFlags = KEYEVENTF_KEYUP; in.push_back(i); }
    SendInput((UINT)in.size(), in.data(), sizeof(INPUT));
}
wstring timeText(const wchar_t* fmt = nullptr) {
    wchar_t b[64];
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, fmt, b, 64);
    return b;
}
wstring dateText(const wchar_t* fmt) {
    wchar_t b[64];
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, nullptr, fmt, b, 64, nullptr);
    return b;
}
wstring sizeText(ULONGLONG n) { wchar_t b[32]; swprintf(b, 32, L"%.0f GB", (double)n / 1073741824.0); return b; }

// ------------------------------------------------------------- small parts
void slider(Surface& s, const std::string& id, const Rect& r, float v, std::function<void(float)> set) {
    auto& t = g.th;
    float x = r.x + 8, w = r.w - 16, y = r.cy();
    float grow = g.anim("k." + id, g.hover(id) || g.activeId == id ? 1.f : 0.f, 600, 40);
    ui::fill({x, y - 2, w, 4}, 2, t.dark ? rgb(0xFFFFFF, .20f) : rgb(0x0B1220, .16f));
    ui::fill({x, y - 2, w * v, 4}, 2, t.accent);
    ui::circle(x + w * v, y + 1, 8 + grow, rgb(0, .14f));
    ui::circle(x + w * v, y, 7.5f + grow, rgb(0xFFFFFF));
    s.hit(r, id).drag = [=](float fx, float) { set(clampf((fx * r.w - 8) / w, 0, 1)); g.redraw(); };
}
void bigSlider(Surface& s, const std::string& id, const Rect& r, const char* icon, float v, std::function<void(float)> set, std::function<void()> tapIcon = nullptr) {
    auto& t = g.th;
    ui::fill(r, r.h / 2, t.fill);
    ui::clip({r.x, r.y, std::max(r.h, r.w * v), r.h});
    ui::fill(r, r.h / 2, rgb(0xFFFFFF, t.dark ? .88f : .96f));
    ui::unclip();
    ui::icon(icon, {r.x + 7, r.cy() - 9, 18, 18}, rgb(0x15181D, .75f));
    s.hit(r, id).drag = [=](float fx, float) { set(clampf(fx, 0, 1)); g.redraw(); };
    if (tapIcon) s.hit({r.x, r.y, r.h, r.h}, id + ".i").click = tapIcon;
}
void toggle(Surface& s, const std::string& id, const Rect& r, const wstring& label, bool on, std::function<void()> flip, const wstring& note = L"") {
    auto& t = g.th;
    ui::text(label, {r.x, r.y, r.w - 48, r.h}, 13, 400, t.ink);
    if (!note.empty()) ui::text(note, {r.x, r.y, r.w - 48, r.h}, 12, 400, t.ink3, kRight);
    float k = g.anim("t." + id, on ? 1.f : 0.f, 700, 44);
    Rect sw{r.r() - 38, r.cy() - 11, 38, 22};
    ui::fill(sw, 11, t.dark ? rgb(0xFFFFFF, .20f) : rgb(0x0B1220, .18f));
    ui::fill(sw, 11, t.accent.alpha(clampf(k, 0, 1)));
    ui::circle(sw.x + 11 + 16 * k, sw.cy(), 9, rgb(0xFFFFFF));
    s.hit(r, id).click = [=] { flip(); g.redraw(); };
}
void segments(Surface& s, const std::string& id, const Rect& r, const std::vector<wstring>& names, int cur, std::function<void(int)> pick) {
    auto& t = g.th;
    ui::fill(r, 10, t.dark ? rgb(0xFFFFFF, .10f) : rgb(0x0B1220, .08f));
    float w = (r.w - 4) / names.size();
    if (cur >= 0) {
        float x = g.anim("s." + id, (float)cur, 500, 38);
        ui::fill({r.x + 2 + w * x, r.y + 2, w, r.h - 4}, 8, t.dark ? rgb(0xFFFFFF, .26f) : rgb(0xFFFFFF, .92f));
    }
    for (int i = 0; i < (int)names.size(); i++) {
        Rect c{r.x + 2 + w * i, r.y, w, r.h};
        ui::text(names[i], c, 12.5f, i == cur ? 600 : 400, i == cur ? t.ink : t.ink2, kCenter);
        s.hit(c, id + std::to_string(i)).click = [=] { pick(i); g.redraw(); };
    }
}
void appIcon(const wstring& key, const Rect& r) {
    if (auto b = sys::shellIcon(key)) { ui::image(b, r); return; }
    // Until (or unless) Windows supplies an icon: a tile with the app's initial.
    unsigned h = 0;
    wstring n = sys::displayName(key);
    for (wchar_t c : n) h = h * 31 + c;
    static const unsigned tiles[] = {0x2F6FDE, 0x1C8C7C, 0xC2553A, 0x7A55C7, 0xB8862B, 0x3B7A3E};
    ui::fill(r.inset(r.w * .06f), r.w * .22f, rgb(tiles[h % 6]));
    ui::text(n.substr(0, 1), r, r.w * .46f, 600, rgb(0xFFFFFF), kCenter);
}
void drawnTile(const char* icon, const Rect& r, unsigned color) {   // the shell's own dock icons
    Rect i = r.inset(r.w * .05f);
    ui::fill(i, i.w * .235f, rgb(color));
    ui::stroke(i, i.w * .235f, rgb(0xFFFFFF, .28f), 1);
    ui::icon(icon, i.inset(i.w * .2f), rgb(0xFFFFFF), 1.6f);
}

// ---------------------------------------------------------------- menu bar
void windowCommand(WPARAM c) { if (g.foreground) PostMessageW(g.foreground, WM_SYSCOMMAND, c, 0); }
void snap(bool left) {
    if (!g.foreground) return;
    RECT a;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
    int w = (a.right - a.left) / 2;
    ShowWindowAsync(g.foreground, SW_RESTORE);
    SetWindowPos(g.foreground, nullptr, left ? a.left : a.left + w, a.top, w, a.bottom - a.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}
void toggleTaskbar() {
    g.set.replaceTaskbar = !g.set.replaceTaskbar;
    if (!g.demo) taskbar::replace(g.set.replaceTaskbar);
    g.set.save();
}
MenuItem sep() { MenuItem m; m.separator = true; return m; }

void menuBar(Surface& s) {
    auto& t = g.th;
    Rect r{8, kBarY, s.dipW() - 16, kBarH};
    s.glass({r, kBarH / 2, 11, -1, 1, 0, .55f, 4});
    float x = r.x + 6;
    auto item = [&](const std::string& id, float w, std::function<void(Rect)> draw, std::function<void(Rect)> click) {
        Rect c{x, r.y + 3, w, r.h - 6};
        if (g.hover(id)) ui::fill(c, c.h / 2, t.fillHover);
        draw(c);
        s.hit({x, r.y, w, r.h}, id).click = [=] { click(c); };
        x += w;
    };
    auto label = [&](const std::string& id, const wstring& text, int weight, std::function<std::vector<MenuItem>()> items) {
        item(id, ui::measure(text, 13, weight) + 20, [&](Rect c) { ui::text(text, c, 13, weight, t.ink, kCenter); },
             [=](Rect c) { openMenu(c.x, r.b() + 6, items()); });
    };
    item("m.logo", 34, [&](Rect c) { ui::icon("drop", {c.cx() - 9, c.cy() - 9, 18, 18}, t.ink, 2); }, [=](Rect c) {
        openMenu(c.x, r.b() + 6, {
            {L"Settings", [] { setPop(Pop::Settings); }},
            {L"Search", [] { setPop(Pop::Spotlight); }}, sep(),
            {L"Start menu", [] { keyChord({VK_LWIN}); }},
            {L"Windows quick settings", [] { keyChord({VK_LWIN, 'A'}); }},
            {L"Task Manager", [] { sys::open(L"taskmgr.exe"); }},
            {L"Hide the Windows taskbar", toggleTaskbar, g.set.replaceTaskbar}, sep(),
            {L"Lock screen", [] { LockWorkStation(); }},
            {L"Quit Liquid Glass", [] { g.running = false; }}});
    });
    HWND fg = g.foreground;
    wstring app = files::isOpen() && !fg ? L"Files" : fg ? sys::displayName(sys::keyForWindow(fg)) : L"Desktop";
    if (app.size() > 28) app = app.substr(0, 27) + L"\u2026";
    label("m.app", app, 650, [=]() -> std::vector<MenuItem> {
        if (!fg) return {{L"Open Files", [] { files::show(true); }}, {L"Personalise Windows", [] { sys::open(L"ms-settings:personalization"); }}};
        return {{L"Minimise", [] { windowCommand(SC_MINIMIZE); }},
                {IsZoomed(fg) ? L"Restore" : L"Maximise", [=] { windowCommand(IsZoomed(fg) ? SC_RESTORE : SC_MAXIMIZE); }}, sep(),
                {L"Left half", [] { snap(true); }}, {L"Right half", [] { snap(false); }}, sep(),
                {L"Close window", [] { windowCommand(SC_CLOSE); }}};
    });
    label("m.go", L"Go", 400, []() -> std::vector<MenuItem> {
        std::vector<MenuItem> m;
        struct { const wchar_t* n; GUID id; } places[] = {
            {L"Home", {0x5E6C858F, 0x0E22, 0x4760, {0x9A, 0xFE, 0xEA, 0x33, 0x17, 0xB6, 0x71, 0x73}}},
            {L"Desktop", {0xB4BFCC3A, 0xDB2C, 0x424C, {0xB0, 0x29, 0x7F, 0xE9, 0x9A, 0x87, 0xC6, 0x41}}},
            {L"Documents", {0xFDD39AD0, 0x238F, 0x46AF, {0xAD, 0xB4, 0x6C, 0x85, 0x48, 0x03, 0x69, 0xC7}}},
            {L"Downloads", {0x374DE290, 0x123F, 0x4565, {0x91, 0x64, 0x39, 0xC4, 0x92, 0x5E, 0x46, 0x7B}}},
            {L"Pictures", {0x33E28130, 0x4E1E, 0x4676, {0x83, 0x5A, 0x98, 0x39, 0x5C, 0x3B, 0xC3, 0xBB}}}};
        for (auto& p : places) { GUID id = p.id; m.push_back({p.n, [id] { files::openFolder(sys::knownFolder(id)); }}); }
        return m;
    });
    label("m.view", L"View", 400, []() -> std::vector<MenuItem> {
        std::vector<MenuItem> m;
        for (int i = 0; i < kPresetCount; i++) m.push_back({wstring(kPresets[i].name) + L" glass", [i] { applyPreset(i); }, g.set.preset == i});
        m.push_back(sep());
        const wchar_t* names[] = {L"Match Windows", L"Light", L"Dark"};
        for (int i = 0; i < 3; i++) m.push_back({names[i], [i] { g.set.theme = i; g.updateTheme(); g.set.save(); }, g.set.theme == i});
        m.push_back(sep());
        m.push_back({L"Desktop widgets", [] { g.set.widgets = !g.set.widgets; g.set.save(); }, g.set.widgets});
        return m;
    });
    label("m.window", L"Window", 400, []() -> std::vector<MenuItem> {
        std::vector<MenuItem> m;
        for (auto& w : g.windows) {
            HWND h = w.hwnd;
            wstring t = w.title.size() > 46 ? w.title.substr(0, 45) + L"\u2026" : w.title;
            m.push_back({t, [h] { sys::activate(h); }, h == g.foreground});
            if (m.size() == 16) break;
        }
        if (m.empty()) m.push_back({L"No open windows", nullptr});
        return m;
    });

    // Right side, laid out from the edge inwards.
    wstring when = dateText(L"ddd d MMM") + L"  " + timeText();
    auto& st = sys::stats();
    wstring batt = st.battery >= 0 ? std::to_wstring(st.battery) + L"%" : L"";
    float wWhen = ui::measure(when, 13, 500) + 20, wBatt = st.battery >= 0 ? ui::measure(batt, 12, 400) + 42 : 0;
    x = r.r() - 6 - wWhen - 34 * 4 - wBatt;
    if (st.battery >= 0) item("m.batt", wBatt, [&](Rect c) {
        Rect b{c.x + 8, c.cy() - 5.5f, 22, 11};
        ui::stroke(b, 3.5f, t.ink2, 1.2f);
        ui::fill({b.r() + 1, b.cy() - 2, 1.6f, 4}, .8f, t.ink2);
        ui::fill({b.x + 2.2f, b.y + 2.2f, (b.w - 4.4f) * st.battery / 100.f, b.h - 4.4f}, 1.6f,
                 st.charging ? rgb(0x34C759) : st.battery <= 15 ? rgb(0xFF453A) : t.ink);
        ui::text(batt, {b.r() + 5, c.y, c.r() - b.r() - 5, c.h}, 12, 400, t.ink);
    }, [](Rect) { sys::open(L"ms-settings:batterysaver"); });
    auto glyph = [&](const std::string& id, const char* icon, std::function<void()> click, float dim = 1) {
        item(id, 34, [&](Rect c) { ui::icon(icon, {c.cx() - 8.5f, c.cy() - 8.5f, 17, 17}, t.ink.alpha(dim), 1.9f); }, [=](Rect) { click(); });
    };
    glyph("m.net", "wifi", [] { setPop(Pop::Control); }, st.online ? 1.f : .35f);
    glyph("m.vol", sys::muted() || sys::volume() <= 0 ? "mute" : "volume", [] { setPop(Pop::Control); });
    s.hits.back().wheel = [](float n) { sys::setVolume(sys::volume() + n * .04f); g.redraw(); };
    glyph("m.search", "search", [] { setPop(Pop::Spotlight); });
    glyph("m.control", "control", [] { setPop(Pop::Control); });
    item("m.clock", wWhen, [&](Rect c) { ui::text(when, c, 13, 500, t.ink, kCenter); }, [](Rect) { g.set.widgets = !g.set.widgets; g.set.save(); });
}

// -------------------------------------------------------------------- dock
struct DockItem { std::string id; wstring key, name; const char* tile = nullptr; unsigned color = 0; bool separator = false;
                  std::vector<AppWindow> wins; bool open = false; std::function<void()> run; bool pinned = false; };

std::vector<DockItem> dockItems() {
    std::vector<DockItem> v;
    DockItem f; f.id = "d.files"; f.name = L"Files"; f.tile = "folder"; f.color = 0x1F7AE0; f.open = files::isOpen();
    f.run = [] { files::show(true); };
    v.push_back(f);
    std::vector<bool> used(g.windows.size());
    auto add = [&](const wstring& key, bool pinned) {
        DockItem d;
        d.key = key; d.name = sys::displayName(key); d.pinned = pinned;
        d.id = "d." + std::to_string(std::hash<wstring>()(lower(key)));
        for (size_t i = 0; i < g.windows.size(); i++)
            if (!used[i] && sameApp(key, g.windows[i].key)) { used[i] = true; d.wins.push_back(g.windows[i]); }
        d.open = !d.wins.empty();
        auto wins = d.wins;
        std::string id = d.id;
        d.run = [=] {
            if (wins.empty()) { sys::open(key); g.setAnim("b." + id, 0, 420); return; }
            // Several windows: each click brings up the next one.
            if (wins.size() == 1 && wins[0].hwnd == g.foreground && !wins[0].minimized) { PostMessageW(wins[0].hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0); return; }
            sys::activate(wins.size() > 1 && wins[0].hwnd == g.foreground ? wins.back().hwnd : wins[0].hwnd);
        };
        v.push_back(d);
    };
    for (auto& p : g.set.pinned) add(p, true);
    bool split = false;
    for (size_t i = 0; i < g.windows.size(); i++) if (!used[i] && !g.windows[i].key.empty()) {
        if (!split) { DockItem d; d.separator = true; v.push_back(d); split = true; }
        wstring key = g.windows[i].key;
        add(key, false);
    }
    DockItem d; d.separator = true; v.push_back(d);
    DockItem c; c.id = "d.settings"; c.name = L"Glass settings"; c.tile = "gear"; c.color = 0x5B6472; c.run = [] { setPop(Pop::Settings); };
    DockItem b; b.id = "d.bin"; b.name = L"Recycle Bin"; b.tile = "trash"; b.color = 0x8A929E; b.run = [] { sys::open(L"shell:RecycleBinFolder"); };
    v.push_back(c);
    v.push_back(b);
    return v;
}

void dockMenu(const DockItem& d, float x, float y) {
    std::vector<MenuItem> m;
    for (auto& w : d.wins) {
        HWND h = w.hwnd;
        m.push_back({w.title.size() > 40 ? w.title.substr(0, 39) + L"\u2026" : w.title, [h] { sys::activate(h); }, h == g.foreground});
        if (m.size() == 10) break;
    }
    if (!m.empty()) m.push_back(sep());
    if (d.key.empty()) m.push_back({L"Open", d.run});
    else {
        wstring key = d.key;
        m.push_back({d.open ? L"New window" : L"Open", [key] { sys::open(key); }});
        if (d.pinned) m.push_back({L"Remove from Dock", [key] { auto& p = g.set.pinned; p.erase(std::remove(p.begin(), p.end(), key), p.end()); g.set.save(); }});
        else m.push_back({L"Keep in Dock", [key] { g.set.pinned.push_back(key); g.set.save(); }});
        if (d.open) {
            auto wins = d.wins;
            m.push_back({wins.size() > 1 ? L"Close all windows" : L"Close window", [wins] { for (auto& w : wins) PostMessageW(w.hwnd, WM_CLOSE, 0, 0); }});
        }
    }
    openMenu(x, y, m, true);
}

void dock(Surface& s) {
    auto& t = g.th;
    auto items = dockItems();
    float W = s.dipW(), H = s.dipH() - g.bottomInset, mx = g.mx / s.scale, my = g.my / s.scale;
    float base = g.set.dockSize, gap = 6, pad = 9, sepW = 13;
    // Shrink to fit a crowded dock.
    float icons = 0, fixed = pad * 2;
    for (auto& i : items) { if (i.separator) fixed += sepW; else { icons++; fixed += gap; } }
    base = std::min(base, std::max(20.f, (W - 60 - fixed) / std::max(icons, 1.f)));
    float rest = fixed - gap + icons * base;
    float h = base + pad * 2, x0 = (W - rest) / 2;

    static bool over = false;
    bool blocked = g.pop != Pop::None && g.pop != Pop::Settings;
    float hide = 0;
    if (g.set.autoHideDock) {
        bool want = (over || my > H - 3) && mx > x0 - 20 && mx < x0 + rest + 20;
        hide = g.anim("dock.hide", want || g.pop == Pop::Menu ? 0.f : 1.f, 300, 32) * (h + 24);
        s.input.push_back({x0, H - 3, rest, 3});
    }
    float y = H - h - 10 + hide;
    over = !blocked && mx > x0 - 12 && mx < x0 + rest + 12 && my > y - (over ? base * g.set.magnify : 0) && my < H;
    float wake = g.anim("dock.wake", over ? 1.f : 0.f, 380, 34);

    // Fisheye: size by distance from the pointer, measured on the resting layout.
    std::vector<float> size(items.size());
    float total = pad * 2 - gap, cx = x0 + pad;
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].separator) { total += sepW; cx += sepW; continue; }
        float d = (mx - (cx + base / 2)) / (base * 1.25f);
        size[i] = base * (1 + g.set.magnify * wake * expf(-d * d));
        total += size[i] + gap;
        cx += base + gap;
    }
    Rect panel{(W - total) / 2, y, total, h};
    s.glass({panel, std::min(g.set.radius, h / 2), -1, -1, 1, 0.02f, 1});
    if (over) s.input.push_back({panel.x, y - base * g.set.magnify - 4, panel.w, h + base * g.set.magnify + 14});
    s.input.push_back({panel.x, y, panel.w, H - y});

    float x = panel.x + pad;
    for (size_t i = 0; i < items.size(); i++) {
        auto& d = items[i];
        if (d.separator) {
            ui::line(x + sepW / 2 - gap / 2, y + 14, x + sepW / 2 - gap / 2, y + h - 14, t.dark ? rgb(0xFFFFFF, .22f) : rgb(0x0B1220, .20f));
            x += sepW;
            continue;
        }
        float bounce = g.anim("b." + d.id, 0, 210, 9);
        float press = g.activeId == d.id ? .94f : 1.f;
        Rect r{x, y + h - pad - size[i] - 1 - fabsf(bounce), size[i], size[i]};
        Rect a{r.cx() - r.w * press / 2, r.b() - r.h * press, r.w * press, r.h * press};
        if (d.tile) drawnTile(d.tile, a, d.color); else appIcon(d.key, a.inset(a.w * .03f));
        if (d.open) ui::circle(r.cx(), y + h - 4.5f, 2, t.ink);
        auto& hit = s.hit({x - gap / 2, r.y, size[i] + gap, H - r.y}, d.id);
        hit.click = [run = d.run] { rippleAtPointer(); run(); };
        hit.right = [=] { dockMenu(d, r.cx(), y - 8); };
        if (g.hover(d.id) && !blocked) {
            float w = ui::measure(d.name, 13, 500) + 24;
            Rect tip{clampf(r.cx() - w / 2, 8, W - w - 8), r.y - 38, w, 28};
            s.glass({tip, 14, 9, std::max(g.set.look.tint, .45f), 1, 0, .6f, 10});
            ui::text(d.name, tip, 13, 500, t.ink, kCenter);
        }
        x += size[i] + gap;
    }
}

// ---------------------------------------------------------------- popovers
// Scales a popover in from its anchor with a little overshoot.
void popIn(Surface& s, const Rect& r, float ax, float ay, float tint, float radius) {
    float k = g.anim("pop", 1, 430, 27), z = .86f + .14f * k, o = clampf(k * 1.5f, 0, 1);
    Rect p{ax + (r.x - ax) * z, ay + (r.y - ay) * z, r.w * z, r.h * z};
    GlassPanel gp{p, radius, -1, std::max(g.set.look.tint, tint + .18f), o, 0, 1.2f, 18};
    s.glass(gp);
    gfx::dc->SetTransform(D2D1::Matrix3x2F::Scale(z, z, D2D1::Point2F(ax, ay)));
    ui::setOpacity(o);
}
void popDone() { gfx::dc->SetTransform(D2D1::Matrix3x2F::Identity()); ui::setOpacity(1); }

void drawMenu(Surface& s) {
    auto& t = g.th;
    float w = 180, h = 12;
    for (auto& m : menu) { w = std::max(w, ui::measure(m.label, 13, 400) + 54); h += m.separator ? 9 : 28; }
    w = std::min(w, 420.f);
    Rect r{menuAbove ? menuX - w / 2 : menuX, menuAbove ? menuY - h : menuY, w, h};
    r.x = clampf(r.x, 8, s.dipW() - w - 8);
    popIn(s, r, menuAbove ? menuX : r.x + 20, menuAbove ? r.b() : r.y, .36f, 14);
    float y = r.y + 6;
    s.hit(r, "menu");
    for (size_t i = 0; i < menu.size(); i++) {
        auto& m = menu[i];
        if (m.separator) { ui::line(r.x + 14, y + 4.5f, r.r() - 14, y + 4.5f, t.line); y += 9; continue; }
        Rect c{r.x + 6, y, r.w - 12, 28};
        std::string id = "menu." + std::to_string(i);
        bool hot = g.hover(id) && m.run;
        if (hot) ui::fill(c, 9, t.accent);
        Color ink = hot ? rgb(0xFFFFFF) : m.run ? t.ink : t.ink3;
        if (m.checked) ui::icon("check", {c.x + 7, c.cy() - 7, 14, 14}, ink, 2.6f);
        ui::text(m.label, {c.x + 28, c.y, c.w - 36, c.h}, 13, 400, ink);
        auto run = m.run;
        s.hit(c, id).click = [run] { if (run) { setPop(Pop::None); run(); g.redraw(); } };
        y += 28;
    }
    popDone();
}

void tile(Surface& s, const std::string& id, const Rect& r, const char* icon, const wstring& title, const wstring& sub, bool on, std::function<void()> click) {
    auto& t = g.th;
    ui::fill(r, 18, g.hover(id) ? t.fillHover : t.fill);
    ui::circle(r.x + 28, r.cy(), 16, on ? t.accent : t.dark ? rgb(0xFFFFFF, .18f) : rgb(0x0B1220, .12f));
    ui::icon(icon, {r.x + 19, r.cy() - 9, 18, 18}, on ? rgb(0xFFFFFF) : t.ink, 1.9f);
    ui::text(title, {r.x + 52, r.cy() - 18, r.w - 58, 18}, 13, 600, t.ink);
    ui::text(sub, {r.x + 52, r.cy(), r.w - 58, 17}, 12, 400, t.ink2);
    s.hit(r, id).click = [=] { rippleAtPointer(); click(); g.redraw(); };
}

void controlCenter(Surface& s) {
    auto& t = g.th;
    bool vol = sys::volume() >= 0, br = sys::brightness() >= 0;
    float w = 332, h = 12 + 68 * 2 + (vol ? 68 : 0) + (br ? 68 : 0) + 60 + 84;
    Rect r{s.dipW() - w - 10, kBarY + kBarH + 8, w, h};
    popIn(s, r, r.r() - 60, r.y, .22f, 26);
    s.hit(r, "cc");
    float x = r.x + 12, y = r.y + 12, tw = (w - 32) / 2;
    auto& st = sys::stats();
    tile(s, "c.net", {x, y, tw, 60}, "wifi", L"Network", st.online ? L"Connected" : L"Offline", st.online, [] { setPop(Pop::None); sys::open(L"ms-settings:network-status"); });
    tile(s, "c.bt", {x + tw + 8, y, tw, 60}, "bluetooth", L"Bluetooth", L"Open settings", false, [] { setPop(Pop::None); sys::open(L"ms-settings:bluetooth"); });
    y += 68;
    tile(s, "c.dark", {x, y, tw, 60}, g.th.dark ? "moon" : "sun", L"Appearance", g.th.dark ? L"Dark" : L"Light", g.th.dark,
         [] { g.set.theme = g.th.dark ? 1 : 2; g.updateTheme(); g.set.save(); });
    tile(s, "c.wid", {x + tw + 8, y, tw, 60}, "widgets", L"Widgets", g.set.widgets ? L"On the desktop" : L"Hidden", g.set.widgets,
         [] { g.set.widgets = !g.set.widgets; g.set.save(); });
    y += 68;
    auto card = [&](const wstring& name, float hh) { ui::fill({x, y, w - 24, hh}, 18, t.fill); ui::text(name, {x + 14, y + 6, 200, 18}, 12.5f, 600, t.ink); };
    if (vol) {
        card(L"Sound", 60);
        bigSlider(s, "c.vol", {x + 10, y + 27, w - 44, 26}, sys::muted() ? "mute" : "volume", sys::muted() ? 0 : sys::volume(), sys::setVolume,
                  [] { sys::setMuted(!sys::muted()); g.redraw(); });
        y += 68;
    }
    if (br) {
        card(L"Display", 60);
        bigSlider(s, "c.br", {x + 10, y + 27, w - 44, 26}, "sun", sys::brightness(), sys::setBrightness);
        y += 68;
    }
    ui::fill({x, y, w - 24, 52}, 18, t.fill);
    ui::text(L"Media", {x + 14, y, 90, 52}, 12.5f, 600, t.ink);
    struct { const char* i; WORD k; } keys[] = {{"prev", VK_MEDIA_PREV_TRACK}, {"play", VK_MEDIA_PLAY_PAUSE}, {"next", VK_MEDIA_NEXT_TRACK}};
    for (int i = 0; i < 3; i++) {
        Rect b{r.r() - 24 - (3 - i) * 46.f, y + 6, 40, 40};
        std::string id = "c.k" + std::to_string(i);
        if (g.hover(id)) ui::circle(b.cx(), b.cy(), 19, t.fillHover);
        ui::icon(keys[i].i, b.inset(10), t.ink, 2);
        WORD k = keys[i].k;
        s.hit(b, id).click = [k] { sys::mediaKey(k); };
    }
    y += 60;
    card(L"Glass", 72);
    s.hit({r.r() - 100, y, 80, 28}, "c.more").click = [] { setPop(Pop::Settings); };
    ui::text(L"Adjust", {r.r() - 110, y + 6, 84, 18}, 12.5f, 500, t.accent, kRight);
    std::vector<wstring> names;
    for (int i = 0; i < kPresetCount; i++) names.push_back(kPresets[i].name);
    segments(s, "c.look", {x + 10, y + 33, w - 44, 30}, names, g.set.preset, applyPreset);
    popDone();
}

void settingsPanel(Surface& s) {
    auto& t = g.th;
    float w = std::min(700.f, s.dipW() - 24), h = 452;
    Rect r{(s.dipW() - w) / 2, std::max(46.f, (s.dipH() - h) / 2 - 20), w, h};
    popIn(s, r, r.cx(), r.cy(), .42f, 28);
    s.hit(r, "set");
    ui::text(L"Glass settings", {r.x + 24, r.y + 14, 300, 28}, 18, 650, t.ink);
    Rect x{r.r() - 44, r.y + 14, 28, 28};
    ui::circle(x.cx(), x.cy(), 14, g.hover("set.x") ? t.fillHover : t.fill);
    ui::icon("close", x.inset(7), t.ink, 2.4f);
    s.hit(x, "set.x").click = [] { setPop(Pop::None); };

    float cw = (w - 24 * 3) / 2, lx = r.x + 24, rx = lx + cw + 24, y = r.y + 54;
    auto head = [&](const wchar_t* n) { ui::text(n, {lx, y, cw, 18}, 12.5f, 600, t.ink2); y += 21; };
    std::vector<wstring> names;
    for (int i = 0; i < kPresetCount; i++) names.push_back(kPresets[i].name);
    head(L"Look");
    segments(s, "s.look", {lx, y, cw, 30}, names, g.set.preset, applyPreset); y += 39;
    head(L"Appearance");
    segments(s, "s.theme", {lx, y, cw, 30}, {L"Match Windows", L"Light", L"Dark"}, g.set.theme, [](int i) { g.set.theme = i; g.updateTheme(); g.set.save(); }); y += 39;
    head(L"Behind the glass");
    if (g.demo) segments(s, "s.back", {lx, y, cw, 30}, {L"Wallpaper", L"Dunes", L"Moving"}, g.set.backdrop - 1, [](int i) { g.set.backdrop = i + 1; g.set.save(); });
    else segments(s, "s.back", {lx, y, cw, 30}, {L"Live screen", L"Wallpaper only"}, g.set.backdrop == kLive && gfx::liveAvailable() ? 0 : 1,
                  [](int i) { g.set.backdrop = i; g.set.save(); });
    y += 39;
    head(L"Frame rate");
    int caps[] = {30, 60, 0}, cur = g.set.fpsCap == 30 ? 0 : g.set.fpsCap == 0 ? 2 : 1;
    segments(s, "s.fps", {lx, y, cw, 30}, {L"30", L"60", L"Display"}, cur, [caps](int i) { g.set.fpsCap = caps[i]; g.set.save(); }); y += 38;
    auto flip = [&](const char* id, const wchar_t* n, bool& v) {
        bool* p = &v;
        toggle(s, id, {lx, y, cw, 26}, n, v, [p] { *p = !*p; g.set.save(); });
        y += 27;
    };
    toggle(s, "s.tb", {lx, y, cw, 26}, L"Hide the Windows taskbar", g.set.replaceTaskbar, toggleTaskbar); y += 27;
    flip("s.hide", L"Hide the dock until needed", g.set.autoHideDock);
    flip("s.room", L"Keep windows clear of the bars", g.set.reserveSpace);
    toggle(s, "s.run", {lx, y, cw, 26}, L"Start when I sign in", sys::startsAtSignIn(), [] { sys::setStartAtSignIn(!sys::startsAtSignIn()); });

    y = r.y + 54;
    struct { const char* id; const wchar_t* n; float* v; float lo, hi; bool look; } rows[] = {
        {"r.ref", L"Refraction", &g.set.look.refraction, 0, 3, true}, {"r.rim", L"Edge depth", &g.set.look.rim, 4, 60, true},
        {"r.blur", L"Blur", &g.set.look.blur, 0, 40, true},           {"r.disp", L"Colour fringe", &g.set.look.dispersion, 0, 2, true},
        {"r.tint", L"Tint", &g.set.look.tint, 0, 1, true},            {"r.sat", L"Saturation", &g.set.look.saturation, 0, 2, true},
        {"r.light", L"Highlights", &g.set.look.highlight, 0, 2, true}, {"r.shadow", L"Shadow", &g.set.look.shadow, 0, 2, true},
        {"r.radius", L"Corner radius", &g.set.radius, 4, 40, false},  {"r.dock", L"Dock size", &g.set.dockSize, 36, 80, false},
        {"r.mag", L"Dock magnify", &g.set.magnify, 0, 1, false}};
    for (auto& o : rows) {
        ui::text(o.n, {rx, y, 104, 30}, 13, 400, t.ink);
        float* v = o.v;
        float lo = o.lo, hi = o.hi;
        bool look = o.look;
        slider(s, o.id, {rx + 104, y, cw - 104, 30}, (*v - lo) / (hi - lo), [=](float f) {
            *v = lo + (hi - lo) * f;
            if (look) g.set.preset = -1;
            saveSoon();
        });
        y += 31;
    }
    Rect b{rx, y + 6, cw, 32};
    ui::fill(b, 10, g.hover("s.reset") ? t.fillHover : t.fill);
    ui::text(L"Reset to defaults", b, 13, 500, t.ink, kCenter);
    s.hit(b, "s.reset").click = [] {
        Settings d;
        g.set.radius = d.radius; g.set.dockSize = d.dockSize; g.set.magnify = d.magnify;
        applyPreset(0);
    };
    popDone();
}

// --------------------------------------------------------------- Spotlight
struct Calc {   // + - * / ^ % ( ) with the usual precedence
    const wchar_t* p; bool ok = true; int depth = 0; bool op = false;
    void ws() { while (*p == L' ') p++; }
    double expr() { double v = term(); for (;;) { ws(); if (*p == L'+') { p++; op = true; v += term(); } else if (*p == L'-') { p++; op = true; v -= term(); } else return v; } }
    double term() { double v = factor(); for (;;) { ws(); if (*p == L'*' || *p == L'x' || *p == 0xD7) { p++; op = true; v *= factor(); } else if (*p == L'/') { p++; op = true; v /= factor(); } else return v; } }
    double factor() {
        ws();
        if (++depth > 200) { ok = false; return 0; }
        double v = 0;
        if (*p == L'-') { p++; v = -factor(); }
        else {
            if (*p == L'(') { p++; v = expr(); ws(); if (*p == L')') p++; else ok = false; }
            else if (iswdigit(*p) || *p == L'.') { wchar_t* e; v = wcstod(p, &e); if (e == p) ok = false; p = e; }
            else ok = false;
            ws();
            if (*p == L'%') { p++; op = true; v /= 100; ws(); }
            if (ok && *p == L'^') { p++; op = true; v = pow(v, factor()); }
        }
        depth--;
        return v;
    }
};
int score(const wstring& name, const wstring& q) {   // both lower case; 0 = no match
    size_t at = name.find(q);
    if (at == 0) return 1000 - (int)std::min<size_t>(name.size(), 200);
    if (at != wstring::npos) return (name[at - 1] == L' ' || name[at - 1] == L'-' || name[at - 1] == L'_' ? 700 : 400) - (int)std::min<size_t>(name.size(), 200);
    size_t j = 0;   // initials: "vsc" finds "Visual Studio Code"
    bool start = true;
    for (wchar_t c : name) { if (start && j < q.size() && c == q[j]) j++; start = c == L' ' || c == L'-'; }
    return q.size() > 1 && j == q.size() ? 500 : 0;
}
wstring urlEncode(const wstring& s) {
    char u[1024];
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)std::min<size_t>(s.size(), 250), u, sizeof u, nullptr, nullptr);
    wstring o;
    wchar_t b[8];
    for (int i = 0; i < n; i++) {
        unsigned char c = u[i];
        if (c < 128 && isalnum(c)) o += (wchar_t)c; else { swprintf(b, 8, L"%%%02X", c); o += b; }
    }
    return o;
}
void search() {
    results.clear();
    selected = 0;
    wstring q = lower(query);
    while (!q.empty() && q.back() == L' ') q.pop_back();
    while (!q.empty() && q.front() == L' ') q.erase(q.begin());
    if (q.empty()) {
        for (auto& p : g.set.pinned) { if (results.size() == 6) break; results.push_back({sys::displayName(p), L"In your dock", p, nullptr, [p] { sys::open(p); }}); }
        return;
    }
    Calc c{q.c_str()};
    double v = c.expr();
    c.ws();
    if (c.ok && !*c.p && c.op && std::isfinite(v)) {
        wchar_t b[64];
        swprintf(b, 64, L"%.12g", v);
        wstring r = b;
        results.push_back({r, L"Press Enter to copy", L"", "calc", [r] {
            if (!OpenClipboard(nullptr)) return;
            EmptyClipboard();
            HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, (r.size() + 1) * 2);
            if (m) { memcpy(GlobalLock(m), r.c_str(), (r.size() + 1) * 2); GlobalUnlock(m); if (!SetClipboardData(CF_UNICODETEXT, m)) GlobalFree(m); }
            CloseClipboard();
        }});
    }
    struct Scored { int s; Result r; };
    std::vector<Scored> found;
    for (auto& a : sys::apps) if (int n = score(lower(a.name), q)) { wstring k = a.key; found.push_back({n + 300, {a.name, L"App", k, nullptr, [k] { sys::open(k); }}}); }
    struct { const wchar_t *n, *u; } pages[] = {
        {L"Display", L"display"}, {L"Sound", L"sound"}, {L"Bluetooth", L"bluetooth"}, {L"Wi-Fi", L"network-wifi"}, {L"Notifications", L"notifications"},
        {L"Power and sleep", L"powersleep"}, {L"Storage", L"storagesense"}, {L"Installed apps", L"appsfeatures"}, {L"Default apps", L"defaultapps"},
        {L"Windows Update", L"windowsupdate"}, {L"Background and wallpaper", L"personalization-background"}, {L"Colours", L"colors"},
        {L"Mouse", L"mousetouchpad"}, {L"Printers", L"printers"}, {L"Date and time", L"dateandtime"}, {L"About this PC", L"about"}};
    for (auto& p : pages) if (int n = score(lower(p.n), q)) { wstring u = wstring(L"ms-settings:") + p.u; found.push_back({n + 100, {p.n, L"Windows settings", L"", "gear", [u] { sys::open(u); }}}); }
    for (int i = 0; i < kPresetCount; i++) if (int n = score(lower(kPresets[i].name) + L" glass", q)) found.push_back({n, {wstring(kPresets[i].name) + L" glass", L"Change the look", L"", "look", [i] { applyPreset(i); }}});
    if (int n = score(L"dark mode", q)) found.push_back({n, {L"Dark mode", L"Appearance", L"", "moon", [] { g.set.theme = 2; g.updateTheme(); g.set.save(); }}});
    if (int n = score(L"light mode", q)) found.push_back({n, {L"Light mode", L"Appearance", L"", "sun", [] { g.set.theme = 1; g.updateTheme(); g.set.save(); }}});
    if (int n = score(L"glass settings", q)) found.push_back({n + 50, {L"Glass settings", L"Liquid Glass", L"", "drop", [] { setPop(Pop::Settings); }}});
    for (auto& f : sys::files) if (int n = score(lower(f.name), q)) {
        wstring k = f.key;
        found.push_back({n, {f.name, k.substr(0, k.find_last_of(L'\\')), k, nullptr, [k] {
            if (GetFileAttributesW(k.c_str()) & FILE_ATTRIBUTE_DIRECTORY) files::openFolder(k); else sys::open(k);
        }}});
    }
    std::stable_sort(found.begin(), found.end(), [](const Scored& a, const Scored& b) { return a.s > b.s; });
    for (auto& f : found) { if (results.size() >= 7) break; results.push_back(f.r); }
    wstring raw = query;
    results.push_back({L"Search the web for \u201C" + raw + L"\u201D", L"Opens your browser", L"", "globe", [raw] { sys::open(L"https://www.bing.com/search?q=" + urlEncode(raw)); }});
}
void runResult(int i) {
    if (i < 0 || i >= (int)results.size()) return;
    auto run = results[i].run;
    setPop(Pop::None);
    run();
    g.redraw();
}
void spotlight(Surface& s) {
    auto& t = g.th;
    float w = std::min(640.f, s.dipW() - 32), row = 46, h = 60 + (results.empty() ? 0 : 10 + row * results.size());
    float hh = g.anim("spot.h", h, 520, 40);
    Rect r{(s.dipW() - w) / 2, s.dipH() * .2f, w, hh};
    popIn(s, r, r.cx(), r.y + 30, .30f, 28);
    s.hit(r, "spot");
    ui::icon("search", {r.x + 20, r.y + 18, 24, 24}, t.ink2, 1.9f);
    Rect f{r.x + 58, r.y, w - 80, 60};
    if (query.empty()) ui::text(L"Search apps, files and settings", f, 21, 400, t.ink3);
    ui::text(query, f, 21, 400, t.ink);
    float cx = f.x + std::min(ui::measure(query, 21, 400), f.w) + 1;
    ui::fill({cx, r.y + 18, 2, 24}, 1, t.accent);
    if (!results.empty()) {
        ui::clip({r.x, r.y, r.w, std::max(hh - 4, 0.f)});
        ui::line(r.x + 18, r.y + 60, r.r() - 18, r.y + 60, t.line);
        for (int i = 0; i < (int)results.size(); i++) {
            auto& o = results[i];
            Rect c{r.x + 8, r.y + 65 + row * i, w - 16, row - 2};
            bool sel = i == selected;
            if (sel) ui::fill(c, 20, t.accent);
            Rect ic{c.x + 12, c.cy() - 14, 28, 28};
            if (o.icon) ui::icon(o.icon, ic.inset(3), sel ? rgb(0xFFFFFF) : t.ink2, 1.8f); else appIcon(o.path, ic);
            float sw = std::min(ui::measure(o.sub, 12, 400) + 4, c.w * .42f);
            ui::text(o.title, {c.x + 52, c.y, c.w - 70 - sw, c.h}, 14.5f, 500, sel ? rgb(0xFFFFFF) : t.ink);
            ui::text(o.sub, {c.r() - 16 - sw, c.y, sw, c.h}, 12, 400, sel ? rgb(0xFFFFFF, .8f) : t.ink3, kRight);
            s.hit(c, "q." + std::to_string(i)).click = [i] { runResult(i); };
        }
        ui::unclip();
    }
    popDone();
}
}  // namespace

// ------------------------------------------------------------ entry points
bool modal() { return g.pop != Pop::None && g.pop != Pop::Settings; }
bool wantsKeyboard() { return g.pop == Pop::Spotlight; }

void setPop(Pop p) {
    if (p == g.pop) p = Pop::None;
    if (p == Pop::Spotlight) {
        beforeSearch = GetForegroundWindow();
        query.clear();
        search();
        g.setAnim("spot.h", 60);
    } else if (g.pop == Pop::Spotlight && p == Pop::None && !g.demo && IsWindow(beforeSearch)) {
        SetForegroundWindow(beforeSearch);
    }
    g.pop = p;
    g.setAnim("pop", 0);
}
void openMenu(float x, float y, std::vector<MenuItem> items, bool above) {
    menu = std::move(items);
    menuX = x; menuY = y; menuAbove = above;
    g.pop = Pop::Menu;
    g.setAnim("pop", 0);
}
void applyPreset(int i) { g.set.look = kPresets[i].look; g.set.preset = i; g.set.save(); g.redraw(); }

void onChar(wchar_t c) {
    if (g.pop != Pop::Spotlight || c < 32 || c == 127 || query.size() > 200) return;
    query += c;
    search();
    g.redraw();
}
void onKey(WPARAM vk) {
    if (vk == VK_ESCAPE) { if (g.pop != Pop::None) setPop(Pop::None); return; }
    if (g.pop != Pop::Spotlight) return;
    int n = (int)results.size();
    if (vk == VK_BACK && !query.empty()) {
        if (GetKeyState(VK_CONTROL) < 0) query.clear(); else query.pop_back();
        search();
    } else if (vk == VK_DOWN && n) selected = (selected + 1) % n;
    else if (vk == VK_UP && n) selected = (selected + n - 1) % n;
    else if (vk == VK_RETURN) runResult(selected);
    g.redraw();
}

void tick() {
    static ULONGLONG slow = 0, fast = 0;
    ULONGLONG now = GetTickCount64();
    if (now - fast > 250) {
        fast = now;
        auto w = sys::windows();
        HWND f = GetForegroundWindow(), was = g.foreground;
        bool known = false;
        for (auto& i : w) if (i.hwnd == f) { g.foreground = f; known = true; }
        DWORD pid = 0;
        GetWindowThreadProcessId(f, &pid);
        if (!known && (pid != GetCurrentProcessId() || f == g.files.hwnd)) g.foreground = nullptr;   // the desktop, or Files
        if (g.foreground && !IsWindow(g.foreground)) g.foreground = nullptr;
        bool same = w.size() == g.windows.size() && was == g.foreground;
        for (size_t i = 0; same && i < w.size(); i++)
            same = w[i].hwnd == g.windows[i].hwnd && w[i].minimized == g.windows[i].minimized;
        // Keep a steady order in the dock and menus: known windows stay put, new ones join the end.
        std::vector<AppWindow> next;
        for (auto& o : g.windows) for (auto& i : w) if (i.hwnd == o.hwnd) next.push_back(i);
        for (auto& i : w) {
            bool have = false;
            for (auto& o : next) have |= o.hwnd == i.hwnd;
            if (!have) { next.push_back(i); same = false; }
        }
        if (next.size() != g.windows.size()) same = false;
        g.windows = next;
        if (!same) g.overlay.dirty = true;
        if (!g.demo) {
            taskbar::keepHidden();
            float inset = taskbar::heightAtBottom(MonitorFromWindow(g.overlay.hwnd, MONITOR_DEFAULTTOPRIMARY)) / g.overlay.scale;
            if (inset != g.bottomInset) { g.bottomInset = inset; g.redraw(); }
        }
    }
    if (now - slow > 1000) {
        slow = now;
        if (sys::pollStats()) g.overlay.dirty = true;
        g.widgets.dirty = true;     // second hand
        static WORD minute = 99;
        SYSTEMTIME t;
        GetLocalTime(&t);
        if (t.wMinute != minute) { minute = t.wMinute; g.overlay.dirty = true; }
        if (g.set.theme == 0 && sys::windowsUsesDark() != g.th.dark) g.updateTheme();
    }
}

void buildOverlay(Surface& s) {
    menuBar(s);
    dock(s);
    switch (g.pop) {
        case Pop::Menu: drawMenu(s); break;
        case Pop::Control: controlCenter(s); break;
        case Pop::Spotlight: spotlight(s); break;
        case Pop::Settings: settingsPanel(s); break;
        default: break;
    }
}

// ----------------------------------------------------------------- widgets
void buildWidgets(Surface& s) {
    if (!g.set.widgets) return;
    auto& t = g.th;
    float pad = 14, side = 150, x = s.dipW() - 2 * side - pad - 22, y = 52, rad = std::min(g.set.radius + 2, 34.f);
    float tint = std::max(g.set.look.tint, .22f);
    SYSTEMTIME now;
    GetLocalTime(&now);

    // Clock
    Rect c{x, y, side, side};
    s.glass({c, rad, -1, tint, 1, .04f, 1, 5});
    float cx = c.cx(), cy = c.cy(), rr = side / 2 - 16;
    for (int i = 0; i < 60; i++) {
        float a = i / 60.f * 6.2831853f, in = i % 5 ? rr - 2.5f : rr - 7;
        ui::line(cx + sinf(a) * in, cy - cosf(a) * in, cx + sinf(a) * rr, cy - cosf(a) * rr, i % 5 ? t.ink3 : t.ink, i % 5 ? 1.f : 2.2f);
    }
    auto hand = [&](float turn, float len, float w, Color col) {
        float a = turn * 6.2831853f;
        ui::line(cx - sinf(a) * 8, cy + cosf(a) * 8, cx + sinf(a) * len, cy - cosf(a) * len, col, w);
    };
    hand((now.wHour % 12 + now.wMinute / 60.f) / 12, rr * .52f, 5, t.ink);
    hand((now.wMinute + now.wSecond / 60.f) / 60, rr * .80f, 3.4f, t.ink);
    hand(now.wSecond / 60.f, rr * .86f, 1.5f, rgb(0xFF6A3D));
    ui::circle(cx, cy, 3.6f, rgb(0xFF6A3D));

    // Calendar, with weeks starting on the user's own first day
    Rect m{x + side + pad, y, side, side};
    s.glass({m, rad, -1, tint, 1, .04f, 1, 5});
    ui::text(dateText(L"MMMM"), {m.x + 15, m.y + 10, side - 30, 20}, 13, 650, t.dark ? rgb(0xFF8A5E) : rgb(0xB8340B));
    DWORD first = 0;
    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER, (LPWSTR)&first, sizeof first / sizeof(wchar_t));
    int startDow = (first + 1) % 7;   // locale counts from Monday, SYSTEMTIME from Sunday
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int n = days[now.wMonth - 1] + (now.wMonth == 2 && (now.wYear % 4 == 0 && (now.wYear % 100 || now.wYear % 400 == 0)));
    int lead = (((now.wDayOfWeek - (now.wDay - 1)) % 7 + 7) % 7 - startDow + 7) % 7;
    int weeks = (lead + n + 6) / 7;
    float cw = (side - 22) / 7, ch = 100.f / weeks;
    for (int d = 1; d <= n; d++) {
        int k = lead + d - 1;
        Rect q{m.x + 11 + (k % 7) * cw, m.y + 36 + (k / 7) * ch, cw, ch};
        bool today = d == now.wDay;
        if (today) ui::circle(q.cx(), q.cy(), 9, rgb(0xFF6A3D));
        ui::text(std::to_wstring(d), q, 10.5f, today ? 700 : 500, today ? rgb(0xFFFFFF) : t.ink, kCenter);
    }

    // System
    y += side + pad;
    Rect u{x, y, side * 2 + pad, 126};
    s.glass({u, rad, -1, tint, 1, .03f, 1, 5});
    auto& st = sys::stats();
    struct { const wchar_t* n; float v; unsigned col; wstring sub; } rings[] = {
        {L"Processor", st.cpu, 0x2FA8FF, L""},
        {L"Memory", st.mem, 0x34C38F, sizeText(st.memUsed) + L" of " + sizeText(st.memTotal)},
        {L"Disk", st.disk, 0xFFB02E, sizeText(st.diskFree) + L" free"}};
    float w3 = u.w / 3;
    for (int i = 0; i < 3; i++) {
        float rx = u.x + w3 * (i + .5f), ry = u.y + 44;
        float v = g.anim("ring" + std::to_string(i), rings[i].v, 60, 16);
        ui::arc(rx, ry, 25, 0, 1, t.dark ? rgb(0xFFFFFF, .16f) : rgb(0x0B1220, .13f), 6);
        ui::arc(rx, ry, 25, 0, clampf(v, .01f, 1), rgb(rings[i].col), 6);
        ui::text(std::to_wstring((int)(rings[i].v * 100 + .5f)) + L"%", {rx - 25, ry - 10, 50, 20}, 12.5f, 650, t.ink, kCenter);
        ui::text(rings[i].n, {rx - w3 / 2, u.y + 78, w3, 17}, 12.5f, 600, t.ink, kCenter);
        ui::text(rings[i].sub, {rx - w3 / 2, u.y + 95, w3, 16}, 11, 400, t.ink2, kCenter);
    }
}
}  // namespace shell
