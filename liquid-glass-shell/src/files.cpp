// Files: a small tabbed file browser. It opens things but never moves, renames
// or deletes them.
#include "app.h"
#include <shlobj.h>
#include <knownfolders.h>
#include <cwctype>

namespace files {
Rect demoRect{150, 92, 760, 470};
std::function<void(int)> windowCommand;
std::function<void()> requestShow;

namespace {
struct Entry { wstring name, path; bool folder; ULONGLONG size; FILETIME time; };
struct Tab {
    int id = 0, request = 0;
    wstring path;                 // empty = This PC (the list of drives)
    std::vector<wstring> back, forward;
    std::vector<Entry> all, shown;
    wstring filter, error;
    float scroll = 0, extent = 0;
    int sel = -1;
    bool loading = false;
};
std::vector<std::unique_ptr<Tab>> tabs;
int current = 0, nextId = 1;
bool open_ = false, list = false;
Rect content;

Tab& cur() { return *tabs[current]; }
Tab* byId(int id) { for (auto& t : tabs) if (t->id == id) return t.get(); return nullptr; }
wstring lower(wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
wstring title(const wstring& p) {
    if (p.empty()) return L"This PC";
    size_t n = p.find_last_of(L'\\');
    return n == wstring::npos || n + 1 == p.size() ? p : p.substr(n + 1);
}
wstring parent(const wstring& p) {
    if (p.size() <= 3) return L"";
    size_t n = p.find_last_of(L'\\');
    if (n == wstring::npos) return L"";
    return n == 2 ? p.substr(0, 3) : p.substr(0, n);
}
void refilter(Tab& t) {
    wstring q = lower(t.filter);
    t.shown.clear();
    for (auto& e : t.all) if (q.empty() || lower(e.name).find(q) != wstring::npos) t.shown.push_back(e);
    t.sel = q.empty() || t.shown.empty() ? -1 : 0;
    t.scroll = 0;
    g.files.dirty = true;
}
void load(Tab& t) {
    t.loading = true;
    t.error.clear();
    t.filter.clear();
    t.all.clear();
    t.shown.clear();
    t.sel = -1;
    t.scroll = 0;
    int id = t.id, request = ++t.request;
    wstring path = t.path;
    g.files.dirty = true;
    sys::background([=] {   // a sleeping disk or network share must not freeze the shell
        std::vector<Entry> v;
        wstring err;
        if (path.empty()) {
            DWORD m = GetLogicalDrives();
            for (int i = 0; i < 26; i++) if (m & (1u << i)) { wstring d = wstring(1, (wchar_t)(L'A' + i)) + L":\\"; v.push_back({d, d, true, 0, {}}); }
        } else {
            WIN32_FIND_DATAW d;
            HANDLE f = FindFirstFileExW((path + (path.back() == L'\\' ? L"*" : L"\\*")).c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
            if (f == INVALID_HANDLE_VALUE) err = GetLastError() == ERROR_ACCESS_DENIED ? L"You don\u2019t have permission to open this folder." : L"This folder can\u2019t be opened. It may have been moved or disconnected.";
            else {
                do {
                    if (d.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
                    wstring n = d.cFileName;
                    if (n == L"." || n == L"..") continue;
                    v.push_back({n, path + (path.back() == L'\\' ? L"" : L"\\") + n, (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0,
                                 ((ULONGLONG)d.nFileSizeHigh << 32) | d.nFileSizeLow, d.ftLastWriteTime});
                } while (FindNextFileW(f, &d));
                FindClose(f);
            }
        }
        std::sort(v.begin(), v.end(), [](const Entry& a, const Entry& b) {
            if (a.folder != b.folder) return a.folder;
            return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS, a.name.c_str(), -1, b.name.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
        });
        sys::onMain([=] {
            Tab* t = byId(id);
            if (!t || t->request != request) return;   // closed, or gone elsewhere since
            t->loading = false;
            t->all = v;
            t->error = err;
            refilter(*t);
        });
    });
}
void go(Tab& t, const wstring& p) {
    if (p == t.path) { load(t); return; }
    t.back.push_back(t.path);
    t.forward.clear();
    t.path = p;
    load(t);
}
void goBack(Tab& t) { if (t.back.empty()) return; t.forward.push_back(t.path); t.path = t.back.back(); t.back.pop_back(); load(t); }
void goForward(Tab& t) { if (t.forward.empty()) return; t.back.push_back(t.path); t.path = t.forward.back(); t.forward.pop_back(); load(t); }
void addTab(const wstring& p) {
    tabs.push_back(std::make_unique<Tab>());
    tabs.back()->id = nextId++;
    tabs.back()->path = p;
    current = (int)tabs.size() - 1;
    load(cur());
}
void closeTab(int i) {
    if (tabs.size() == 1) { show(false); return; }
    tabs.erase(tabs.begin() + i);
    if (current > i || current >= (int)tabs.size()) current--;
    g.files.dirty = true;
}
void launch(const Entry& e) { if (e.folder) go(cur(), e.path); else sys::open(e.path); }
int columns() { return list ? 1 : std::max(1, (int)((content.w - 16) / 104)); }
void reveal(Tab& t) {
    if (t.sel < 0) return;
    float rowH = list ? 32.f : 112.f, y = (t.sel / columns()) * rowH;
    if (y < t.scroll) t.scroll = y;
    if (y + rowH + 16 > t.scroll + content.h) t.scroll = y + rowH + 16 - content.h;
}
wstring sizeText(ULONGLONG n) {
    wchar_t b[32];
    if (n < 1024) swprintf(b, 32, L"%u B", (unsigned)n);
    else if (n < 1048576) swprintf(b, 32, L"%.0f KB", n / 1024.0);
    else if (n < 1073741824) swprintf(b, 32, L"%.1f MB", n / 1048576.0);
    else swprintf(b, 32, L"%.2f GB", n / 1073741824.0);
    return b;
}
wstring dateText(FILETIME f) {
    SYSTEMTIME u, l;
    wchar_t b[64] = L"";
    if (FileTimeToSystemTime(&f, &u) && SystemTimeToTzSpecificLocalTime(nullptr, &u, &l))
        GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &l, nullptr, b, 64, nullptr);
    return b;
}
void folderGlyph(const Rect& r) {
    float k = r.w / 64;
    ui::fill({r.x + 5 * k, r.y + 10 * k, 26 * k, 16 * k}, 5 * k, rgb(0x2F86E8));
    ui::fill({r.x + 5 * k, r.y + 15 * k, 54 * k, 39 * k}, 6 * k, rgb(0x2F86E8));
    ui::fill({r.x + 5 * k, r.y + 21 * k, 54 * k, 33 * k}, 6 * k, rgb(0x63ADFA));
}
void entryIcon(const Entry& e, const Rect& r) {
    if (auto b = e.folder ? nullptr : sys::shellIcon(e.path)) {
        auto s = b->GetSize();
        float k = std::min(r.w / s.width, r.h / s.height);
        ui::image(b, {r.cx() - s.width * k / 2, r.cy() - s.height * k / 2, s.width * k, s.height * k});
    } else if (e.folder && e.path.size() > 3) folderGlyph(r);
    else ui::icon(e.folder ? "drive" : "document", r.inset(r.w * .12f), g.th.ink2, 1.1f);
}
}  // namespace

bool isOpen() { return open_; }
void show(bool on) {
    if (on && tabs.empty()) addTab(sys::knownFolder(FOLDERID_Profile));
    if (!on) { tabs.clear(); current = 0; }
    open_ = on;
    g.redraw();
    if (requestShow) requestShow();
}
void openFolder(const wstring& p, bool newTab) {
    if (tabs.empty() || newTab) addTab(p); else go(cur(), p);
    show(true);
}

void onChar(wchar_t c) {
    if (tabs.empty() || c < 32 || c == 127) return;
    cur().filter += c;
    refilter(cur());
}
bool onKey(WPARAM vk) {
    if (tabs.empty()) return false;
    Tab& t = cur();
    bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
    int n = (int)t.shown.size(), c = columns();
    g.files.dirty = true;
    if (ctrl && vk == 'T') addTab(t.path);
    else if (ctrl && vk == 'W') closeTab(current);
    else if (ctrl && vk == VK_TAB) current = (current + (shift ? (int)tabs.size() - 1 : 1)) % (int)tabs.size();
    else if (ctrl && vk >= '1' && vk <= '9') current = std::min((int)(vk - '1'), (int)tabs.size() - 1);
    else if (alt && vk == VK_LEFT) goBack(t);
    else if (alt && vk == VK_RIGHT) goForward(t);
    else if (alt && vk == VK_UP) go(t, parent(t.path));
    else if (vk == VK_F5) load(t);
    else if (vk == VK_ESCAPE) { t.filter.clear(); refilter(t); }
    else if (vk == VK_BACK) { if (t.filter.empty()) go(t, parent(t.path)); else { t.filter.pop_back(); refilter(t); } }
    else if (vk == VK_RETURN && t.sel >= 0 && t.sel < n) { Entry e = t.shown[t.sel]; launch(e); }
    else if (n && !alt && (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_HOME || vk == VK_END)) {
        int s = t.sel;
        if (vk == VK_HOME) s = 0; else if (vk == VK_END) s = n - 1;
        else if (s < 0) s = 0;
        else s += vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : vk == VK_UP ? -c : c;
        t.sel = std::max(0, std::min(n - 1, s));
        reveal(t);
    } else return false;
    return true;
}

void build(Surface& s, Rect a) {
    if (!open_ || tabs.empty()) return;
    auto& t = g.th;
    s.glass({a, g.set.radius, -1, std::max(g.set.look.tint, .30f), 1, 0, 1.3f, 9});

    if (g.demo) s.hit({a.x, a.y, a.w, 46}, "f.caption").drag = [a](float fx, float fy) {
        static float sx, sy;
        static Rect from;
        if (g.dragStart) { sx = fx; sy = fy; from = demoRect; }
        demoRect.x = from.x + (fx - sx) * a.w;
        demoRect.y = std::max(40.f, from.y + (fy - sy) * 46);
        g.files.dirty = true;
    };

    // Window buttons, on the right as everywhere else in Windows
    const char* icons[] = {"minimize", "maximize", "close"};
    int cmds[] = {SW_MINIMIZE, SW_MAXIMIZE, SW_HIDE};
    for (int i = g.demo ? 2 : 0; i < 3; i++) {
        Rect b{a.r() - 14 - (3 - i) * 32.f, a.y + 9, 28, 28};
        std::string id = "f.w" + std::to_string(i);
        bool hot = g.hover(id);
        ui::circle(b.cx(), b.cy(), 13, hot ? (i == 2 ? rgb(0xE5484D) : t.fillHover) : t.fill);
        ui::icon(icons[i], b.inset(7.5f), hot && i == 2 ? rgb(0xFFFFFF) : t.ink, 2.3f);
        int c = cmds[i];
        s.hit(b, id).click = [c] { if (c == SW_HIDE) show(false); else if (windowCommand) windowCommand(c); };
    }

    // Tabs
    float tabsW = a.w - 14 - 150, tw = std::min(190.f, (tabsW - 34) / tabs.size()), x = a.x + 14;
    for (int i = 0; i < (int)tabs.size(); i++) {
        Rect b{x, a.y + 8, tw - 6, 30};
        std::string id = "f.t" + std::to_string(tabs[i]->id);
        bool on = i == current;
        if (on) ui::fill(b, 15, t.dark ? rgb(0xFFFFFF, .20f) : rgb(0xFFFFFF, .78f));
        else ui::fill(b, 15, g.hover(id) ? t.fillHover : t.fill.alpha(.5f));
        ui::text(title(tabs[i]->path), {b.x + 14, b.y, b.w - 40, b.h}, 13, on ? 600 : 400, on ? t.ink : t.ink2);
        auto& h = s.hit(b, id);
        h.click = [i] { current = i; g.files.dirty = true; };
        if (b.w > 60) {
            Rect c{b.r() - 26, b.cy() - 10, 20, 20};
            if (g.hover(id + "x")) ui::circle(c.cx(), c.cy(), 10, t.line);
            ui::icon("close", c.inset(4.5f), t.ink2, 2.6f);
            s.hit(c, id + "x").click = [i] { closeTab(i); };
        }
        x += tw;
    }
    Rect add{x, a.y + 9, 28, 28};
    if (g.hover("f.add")) ui::circle(add.cx(), add.cy(), 14, t.fillHover);
    ui::icon("plus", add.inset(6), t.ink, 2.2f);
    s.hit(add, "f.add").click = [] { addTab(cur().path); };

    // Toolbar
    Tab& tab = cur();
    float y = a.y + 46;
    auto btn = [&](const std::string& id, const char* icon, float bx, bool enabled, std::function<void()> f) {
        Rect b{bx, y + 5, 30, 30};
        if (enabled && g.hover(id)) ui::circle(b.cx(), b.cy(), 15, t.fillHover);
        ui::icon(icon, b.inset(6.5f), enabled ? t.ink : t.ink3.alpha(.6f), 2);
        if (enabled) s.hit(b, id).click = f;
    };
    btn("f.back", "back", a.x + 14, !tab.back.empty(), [] { goBack(cur()); });
    btn("f.fwd", "forward", a.x + 46, !tab.forward.empty(), [] { goForward(cur()); });
    btn("f.up", "up", a.x + 78, !tab.path.empty(), [] { go(cur(), parent(cur().path)); });
    float findW = clampf(a.w * .24f, 120, 210);
    Rect find{a.r() - 14 - findW, y + 6, findW, 28};
    ui::fill(find, 14, t.fill);
    ui::icon("search", {find.x + 9, find.cy() - 7, 14, 14}, t.ink2, 2.2f);
    ui::text(tab.filter.empty() ? L"Type to filter" : tab.filter, {find.x + 30, find.y, find.w - 40, find.h}, 12.5f, 400, tab.filter.empty() ? t.ink3 : t.ink);
    btn("f.view", list ? "grid" : "list", find.x - 38, true, [] { list = !list; cur().scroll = 0; g.files.dirty = true; });
    // Breadcrumb, dropping leading folders when it runs out of room
    std::vector<std::pair<wstring, wstring>> crumbs;
    for (wstring p = tab.path;; p = parent(p)) { crumbs.insert(crumbs.begin(), {title(p), p}); if (p.empty()) break; }
    float room = find.x - 50 - (a.x + 118), need = 0;
    for (auto& c : crumbs) need += ui::measure(c.first, 13, 500) + 26;
    size_t first = 0;
    while (need > room && first + 1 < crumbs.size()) need -= ui::measure(crumbs[first++].first, 13, 500) + 26;
    x = a.x + 118;
    for (size_t i = first; i < crumbs.size(); i++) {
        float w = std::min(ui::measure(crumbs[i].first, 13, 500) + 12, std::max(room, 30.f));
        Rect b{x, y + 7, w, 26};
        std::string id = "f.c" + std::to_string(i);
        bool last = i + 1 == crumbs.size();
        if (g.hover(id) && !last) ui::fill(b, 9, t.fillHover);
        ui::text(crumbs[i].first, b, 13, last ? 600 : 400, last ? t.ink : t.ink2, kCenter);
        wstring p = crumbs[i].second;
        s.hit(b, id).click = [p] { if (p != cur().path) go(cur(), p); };
        x += w;
        if (!last) { ui::icon("forward", {x, y + 14, 12, 12}, t.ink3, 2.4f); x += 14; }
    }

    // Sidebar
    y += 44;
    float side = a.w < 560 ? 0.f : 158.f;
    if (side > 0) {
        struct Place { const wchar_t* n; const char* i; const GUID* id; };
        static const Place places[] = {{L"Home", "home", &FOLDERID_Profile}, {L"Desktop", "desktop", &FOLDERID_Desktop}, {L"Documents", "document", &FOLDERID_Documents},
            {L"Downloads", "download", &FOLDERID_Downloads}, {L"Pictures", "picture", &FOLDERID_Pictures}, {L"Music", "music", &FOLDERID_Music}, {L"Videos", "video", &FOLDERID_Videos}};
        static const std::vector<wstring> paths = [] { std::vector<wstring> v; for (auto& p : places) v.push_back(sys::knownFolder(*p.id)); return v; }();
        float sy = y + 2;
        auto row = [&](const std::string& id, const wchar_t* n, const char* icon, const wstring& path) {
            if (sy + 30 > a.b() - 10) return;
            Rect b{a.x + 10, sy, side - 14, 30};
            bool on = tab.path == path;
            if (on || g.hover(id)) ui::fill(b, 10, on ? t.fillHover : t.fill);
            ui::icon(icon, {b.x + 9, b.cy() - 8.5f, 17, 17}, on ? t.accent : t.ink2, 1.9f);
            ui::text(n, {b.x + 34, b.y, b.w - 38, b.h}, 13, on ? 600 : 400, t.ink);
            s.hit(b, id).click = [path] { go(cur(), path); };
            sy += 31;
        };
        for (int i = 0; i < 7; i++) if (!paths[i].empty()) row("f.p" + std::to_string(i), places[i].n, places[i].i, paths[i]);
        sy += 8;
        row("f.pc", L"This PC", "drive", L"");
    }

    // Contents
    content = {a.x + 10 + side, y, a.w - 20 - side, a.b() - y - 10};
    ui::fill(content, std::max(g.set.radius - 9, 6.f), t.paper.alpha(t.dark ? .55f : .72f));
    s.hit(content, "f.content").click = [] { cur().sel = -1; g.files.dirty = true; };
    s.hits.back().wheel = [](float n) { cur().scroll -= n * 90; g.files.dirty = true; };
    float rowH = list ? 32.f : 112.f;
    int cols = columns(), rows = ((int)tab.shown.size() + cols - 1) / cols;
    tab.extent = std::max(0.f, rows * rowH + 16 - content.h);
    tab.scroll = clampf(tab.scroll, 0, tab.extent);
    wstring note = tab.loading ? L"Loading\u2026" : !tab.error.empty() ? tab.error : tab.shown.empty() ? (tab.filter.empty() ? L"This folder is empty." : L"Nothing here matches \u201C" + tab.filter + L"\u201D.") : L"";
    if (!note.empty()) ui::text(note, content.inset(16), 14, 400, t.ink2, kCenter);
    ui::clip(content.inset(0, 1));
    float cw = (content.w - 16) / cols;
    int from = std::max(0, (int)((tab.scroll - 8) / rowH)) * cols;
    for (int i = from; i < (int)tab.shown.size(); i++) {
        auto& e = tab.shown[i];
        Rect c{content.x + 8 + (i % cols) * cw, content.y + 8 + (i / cols) * rowH - tab.scroll, cw, rowH};
        if (c.y > content.b()) break;
        std::string id = "f.e" + std::to_string(i);
        Color hl = i == tab.sel ? t.accent.alpha(.24f) : t.ink.alpha(.06f);
        bool lit = i == tab.sel || g.hover(id);
        if (list) {
            if (lit) ui::fill(c.inset(2, 1), 9, hl);
            entryIcon(e, {c.x + 10, c.cy() - 11, 22, 22});
            float meta = cw > 380 ? 190.f : 0.f;
            ui::text(e.name, {c.x + 42, c.y, cw - 54 - meta, rowH}, 13, 400, t.ink);
            if (meta > 0) {
                if (e.path.size() > 3) ui::text(dateText(e.time), {c.r() - 190, c.y, 90, rowH}, 12, 400, t.ink2);
                if (!e.folder) ui::text(sizeText(e.size), {c.r() - 100, c.y, 86, rowH}, 12, 400, t.ink2, kRight);
            }
        } else {
            if (lit) ui::fill(c.inset(4, 3), 14, hl);
            entryIcon(e, {c.cx() - 30, c.y + 12, 60, 60});
            ui::text(e.name, {c.x + 9, c.y + 78, cw - 18, 20}, 12.5f, 400, t.ink, kCenter);
        }
        float top = std::max(c.y, content.y), bottom = std::min(c.b(), content.b());
        if (bottom <= top) continue;
        auto& h = s.hit({c.x, top, c.w, bottom - top}, id);
        h.click = [i] { cur().sel = i; g.files.dirty = true; };
        h.dbl = [e] { launch(e); };
        h.wheel = [](float n) { cur().scroll -= n * 90; g.files.dirty = true; };
    }
    ui::unclip();
    if (tab.extent > 0) {
        float hgt = std::max(30.f, content.h * content.h / (content.h + tab.extent));
        ui::fill({content.r() - 7, content.y + 4 + (content.h - 8 - hgt) * tab.scroll / tab.extent, 4, hgt}, 2, t.ink.alpha(.28f));
    }
}
}  // namespace files
