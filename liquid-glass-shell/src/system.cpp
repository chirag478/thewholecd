// Everything that talks to Windows: settings, icons, windows, taskbar, audio...
// Public APIs only. Nothing here loads code into, or hooks, another process.
#include "app.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <propsys.h>
#include <propkey.h>
#include <knownfolders.h>
#include <dwmapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wbemidl.h>
#include <wininet.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <thread>

// ---------------------------------------------------------------- settings
const Preset kPresets[] = {
    //            refr  rim  blur  disp  tint  sat   light shadow
    {L"Clear",   {1.60f, 24, 1.2f, 0.50f, 0.10f, 1.20f, 1.00f, 0.90f}},
    {L"Frosted", {0.90f, 20, 11.f, 0.15f, 0.34f, 1.35f, 0.80f, 0.85f}},
    {L"Prism",   {2.00f, 30, 0.4f, 1.60f, 0.06f, 1.30f, 1.20f, 1.00f}},
    {L"Deep",    {2.60f, 40, 2.5f, 0.50f, 0.16f, 1.25f, 1.10f, 1.20f}},
    {L"Quiet",   {0.55f, 14, 22.f, 0.00f, 0.58f, 1.10f, 0.50f, 0.60f}},
};
const int kPresetCount = (int)(sizeof kPresets / sizeof kPresets[0]);

static wstring iniPath() {
    static wstring path = [] {
        wstring d = sys::knownFolder(FOLDERID_RoamingAppData) + L"\\LiquidGlassShell";
        CreateDirectoryW(d.c_str(), nullptr);
        return d + L"\\settings.ini";
    }();
    return path;
}
static wstring iniGet(const wchar_t* sec, const wchar_t* key, const wstring& def = L"") {
    wchar_t b[1024];
    GetPrivateProfileStringW(sec, key, def.c_str(), b, 1024, iniPath().c_str());
    return b;
}
static void iniSet(const wchar_t* sec, const wchar_t* key, const wchar_t* v) {
    WritePrivateProfileStringW(sec, key, v, iniPath().c_str());
}
struct Field { const wchar_t* name; float* v; float lo, hi; };
static std::vector<Field> numbers(Settings& s) {
    return {{L"refraction", &s.look.refraction, 0, 3}, {L"rim", &s.look.rim, 4, 60}, {L"blur", &s.look.blur, 0, 40},
            {L"dispersion", &s.look.dispersion, 0, 2}, {L"tint", &s.look.tint, 0, 1}, {L"saturation", &s.look.saturation, 0, 2},
            {L"highlight", &s.look.highlight, 0, 2}, {L"shadow", &s.look.shadow, 0, 2}, {L"radius", &s.radius, 4, 40},
            {L"dockSize", &s.dockSize, 36, 80}, {L"magnify", &s.magnify, 0, 1}};
}
struct Flag { const wchar_t* name; bool* v; };
static std::vector<Flag> flags(Settings& s) {
    return {{L"replaceTaskbar", &s.replaceTaskbar}, {L"reserveSpace", &s.reserveSpace},
            {L"autoHideDock", &s.autoHideDock}, {L"widgets", &s.widgets}};
}
void Settings::load() {
    look = kPresets[0].look;
    for (auto& f : numbers(*this)) {
        wstring v = iniGet(L"Settings", f.name);
        if (!v.empty()) { float x = (float)_wtof(v.c_str()); if (x == x) *f.v = clampf(x, f.lo, f.hi); }
    }
    for (auto& f : flags(*this)) *f.v = iniGet(L"Settings", f.name, *f.v ? L"1" : L"0") == L"1";
    auto pick = [](const wchar_t* n, int def, int lo, int hi) {
        int v = _wtoi(iniGet(L"Settings", n, std::to_wstring(def)).c_str());
        return v < lo || v > hi ? def : v;
    };
    preset = pick(L"preset", 0, -1, kPresetCount - 1);
    theme = pick(L"theme", 0, 0, 2);
    backdrop = pick(L"backdrop", kLive, kLive, kReel);
    fpsCap = pick(L"fpsCap", 60, 0, 240);
    pinned.clear();
    if (iniGet(L"Dock", L"saved") == L"1") {
        for (int i = 0; i < 40; i++) {
            wstring p = iniGet(L"Dock", (L"app" + std::to_wstring(i)).c_str());
            if (p.empty()) break;
            pinned.push_back(p);
        }
        return;
    }
    const wstring apps = L"shell:AppsFolder\\";
    wchar_t edge[MAX_PATH];
    ExpandEnvironmentStringsW(L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe", edge, MAX_PATH);
    wchar_t notepad[MAX_PATH];
    ExpandEnvironmentStringsW(L"%WINDIR%\\notepad.exe", notepad, MAX_PATH);
    for (const wstring& p : {wstring(edge), apps + L"Microsoft.WindowsStore_8wekyb3d8bbwe!App",
                             apps + L"Microsoft.Windows.Photos_8wekyb3d8bbwe!App", wstring(notepad),
                             apps + L"Microsoft.WindowsCalculator_8wekyb3d8bbwe!App",
                             apps + L"Microsoft.WindowsTerminal_8wekyb3d8bbwe!App",
                             apps + L"windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel"}) {
        ComPtr<IShellItem> item;   // only pin what is installed
        if (SUCCEEDED(SHCreateItemFromParsingName(p.c_str(), nullptr, IID_PPV_ARGS(&item)))) pinned.push_back(p);
    }
}
void Settings::save() const {
    Settings copy = *this;
    wchar_t b[32];
    for (auto& f : numbers(copy)) { swprintf(b, 32, L"%.3f", *f.v); iniSet(L"Settings", f.name, b); }
    for (auto& f : flags(copy)) iniSet(L"Settings", f.name, *f.v ? L"1" : L"0");
    iniSet(L"Settings", L"preset", std::to_wstring(preset).c_str());
    iniSet(L"Settings", L"theme", std::to_wstring(theme).c_str());
    if (!g.demo) iniSet(L"Settings", L"backdrop", std::to_wstring(backdrop).c_str());
    iniSet(L"Settings", L"fpsCap", std::to_wstring(fpsCap).c_str());
    WritePrivateProfileStringW(L"Dock", nullptr, nullptr, iniPath().c_str());
    iniSet(L"Dock", L"saved", L"1");
    for (size_t i = 0; i < pinned.size(); i++) iniSet(L"Dock", (L"app" + std::to_wstring(i)).c_str(), pinned[i].c_str());
}

namespace sys {
std::vector<AppEntry> apps, files;
namespace {
// Worker thread with its own COM apartment.
class Worker {
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::function<void()>> q;
    bool started = false;
public:
    void run(std::function<void()> f) {
        std::lock_guard<std::mutex> l(m);
        q.push_back(std::move(f));
        if (!started) {
            started = true;
            std::thread([this] {
                CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                for (;;) {
                    std::function<void()> job;
                    {
                        std::unique_lock<std::mutex> u(m);
                        cv.wait(u, [this] { return !q.empty(); });
                        job = std::move(q.front());
                        q.pop_front();
                    }
                    job();
                }
            }).detach();
        }
        cv.notify_one();
    }
};
// Never destroyed: detached threads may still be waiting on them at exit.
Worker& iconWorker = *new Worker;
Worker& diskWorker = *new Worker;
Worker& indexWorker = *new Worker;
Worker& deviceWorker = *new Worker;
std::mutex& mainLock = *new std::mutex;
std::vector<std::function<void()>>& mainQueue = *new std::vector<std::function<void()>>;
DWORD mainThread = 0;

struct Icon { ComPtr<ID2D1Bitmap1> bmp; };
std::unordered_map<wstring, Icon> icons;
Stats now;
ComPtr<IMMDeviceEnumerator> devices;
ComPtr<IAudioEndpointVolume> endpoint;
float vol = -1, bright = -1;
bool mute = false;

bool pixelsFrom(HBITMAP h, std::vector<BYTE>& px, int& w, int& ht) {
    BITMAP b{};
    if (!GetObjectW(h, sizeof b, &b) || b.bmWidth <= 0) return false;
    w = b.bmWidth; ht = abs(b.bmHeight);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -ht, 1, 32, BI_RGB};
    px.assign((size_t)w * ht * 4, 0);
    HDC dc = GetDC(nullptr);
    int ok = GetDIBits(dc, h, 0, ht, px.data(), &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    if (!ok) return false;
    if (std::all_of(px.begin(), px.end(), [](BYTE b) { return b == 0; })) return false;   // no icon, just an empty bitmap
    bool anyAlpha = false;
    for (size_t i = 3; i < px.size() && !anyAlpha; i += 4) anyAlpha = px[i] != 0;
    if (!anyAlpha) for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
    else for (size_t i = 0; i < px.size(); i += 4)      // clamp to valid premultiplied values
        for (int c = 0; c < 3; c++) px[i + c] = std::min(px[i + c], px[i + 3]);
    return true;
}

bool loadIcon(const wstring& path, std::vector<BYTE>& px, int& w, int& h) {
    ComPtr<IShellItemImageFactory> f;
    HBITMAP bmp = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&f))) &&
        SUCCEEDED(f->GetImage(SIZE{96, 96}, SIIGBF_RESIZETOFIT, &bmp)) && bmp) {
        bool ok = pixelsFrom(bmp, px, w, h);
        DeleteObject(bmp);
        if (ok) return true;
    }
    SHFILEINFOW info{};
    if (!SHGetFileInfoW(path.c_str(), 0, &info, sizeof info, SHGFI_ICON | SHGFI_LARGEICON) || !info.hIcon) return false;
    w = h = 32;
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, dib);
    DrawIconEx(dc, 0, 0, info.hIcon, w, h, 0, nullptr, DI_NORMAL);
    GdiFlush();
    SelectObject(dc, old);
    DeleteDC(dc);
    bool ok = pixelsFrom(dib, px, w, h);
    DeleteObject(dib);
    DestroyIcon(info.hIcon);
    return ok;
}

bool cloaked(HWND h) {
    DWORD c = 0;
    return SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c)) && c;
}
bool ours(HWND h) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    return pid == GetCurrentProcessId();
}
bool isAppWindow(HWND h) {
    if (!IsWindowVisible(h) || ours(h) || cloaked(h)) return false;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return false;
    if (GetWindow(h, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return false;
    if (ex & WS_EX_NOACTIVATE) return false;
    return GetWindowTextLengthW(h) > 0;
}
wstring processPath(DWORD pid) {
    wchar_t b[MAX_PATH * 2];
    DWORD n = MAX_PATH * 2;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return L"";
    bool ok = QueryFullProcessImageNameW(p, 0, b, &n);
    CloseHandle(p);
    return ok ? wstring(b, n) : L"";
}

void walk(const wstring& dir, int depth, std::vector<AppEntry>& out, const wchar_t* onlyExt = nullptr) {
    WIN32_FIND_DATAW d;
    HANDLE f = FindFirstFileW((dir + L"\\*").c_str(), &d);
    if (f == INVALID_HANDLE_VALUE) return;
    do {
        if (d.cFileName[0] == L'.' || (d.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT))) continue;
        wstring name = d.cFileName, path = dir + L"\\" + name;
        bool folder = d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
        if (onlyExt) {
            size_t n = wcslen(onlyExt);
            if (!folder && name.size() > n && _wcsicmp(name.c_str() + name.size() - n, onlyExt) == 0)
                out.push_back({name.substr(0, name.size() - n), path});
        } else out.push_back({name, path});
        if (folder && depth > 0) walk(path, depth - 1, out, onlyExt);
    } while (out.size() < 20000 && FindNextFileW(f, &d));
    FindClose(f);
}

void buildIndex() {
    std::vector<AppEntry> a, f;
    ComPtr<IShellItem> folder, item;
    ComPtr<IEnumShellItems> list;
    if (SUCCEEDED(SHCreateItemFromParsingName(L"shell:AppsFolder", nullptr, IID_PPV_ARGS(&folder))) &&
        SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&list)))) {
        while (list->Next(1, &item, nullptr) == S_OK) {
            LPWSTR n = nullptr, p = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &n)) && SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p)))
                a.push_back({n, wstring(L"shell:AppsFolder\\") + p});
            CoTaskMemFree(n);
            CoTaskMemFree(p);
            item.Reset();
        }
    }
    if (a.empty())
        for (auto id : {&FOLDERID_Programs, &FOLDERID_CommonPrograms}) walk(knownFolder(*id), 4, a, L".lnk");
    onMain([a] { apps = a; g.redraw(); });
    for (auto id : {&FOLDERID_Desktop, &FOLDERID_Documents, &FOLDERID_Downloads, &FOLDERID_Pictures}) {
        wstring d = knownFolder(*id);
        if (!d.empty()) walk(d, 4, f);
    }
    onMain([f] { files = f; });
}

// Laptop panel brightness, through WMI. value < 0 reads, otherwise sets.
float wmiBrightness(float value) {
    static ComPtr<IWbemServices> wmi = [] {
        ComPtr<IWbemLocator> loc;
        ComPtr<IWbemServices> s;
        BSTR ns = SysAllocString(L"ROOT\\WMI");
        if (SUCCEEDED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&loc))) &&
            SUCCEEDED(loc->ConnectServer(ns, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &s)))
            CoSetProxyBlanket(s.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL,
                              RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
        SysFreeString(ns);
        return s;
    }();
    if (!wmi) return -1;
    float result = -1;
    BSTR lang = SysAllocString(L"WQL"),
         query = SysAllocString(value < 0 ? L"SELECT * FROM WmiMonitorBrightness WHERE Active=TRUE"
                                          : L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE"),
         cls = SysAllocString(L"WmiMonitorBrightnessMethods"), method = SysAllocString(L"WmiSetBrightness");
    ComPtr<IEnumWbemClassObject> rows;
    ComPtr<IWbemClassObject> row;
    ULONG n = 0;
    if (SUCCEEDED(wmi->ExecQuery(lang, query, WBEM_FLAG_FORWARD_ONLY, nullptr, &rows)) &&
        SUCCEEDED(rows->Next(3000, 1, &row, &n)) && n) {
        VARIANT v;
        VariantInit(&v);
        if (value < 0) {
            if (SUCCEEDED(row->Get(L"CurrentBrightness", 0, &v, nullptr, nullptr))) result = (v.vt == VT_UI1 ? v.bVal : v.lVal) / 100.f;
        } else {
            ComPtr<IWbemClassObject> def, sig, args;
            if (SUCCEEDED(wmi->GetObject(cls, 0, nullptr, &def, nullptr)) && SUCCEEDED(def->GetMethod(method, 0, &sig, nullptr)) &&
                SUCCEEDED(sig->SpawnInstance(0, &args))) {
                VARIANT a;
                a.vt = VT_I4; a.lVal = 0;
                args->Put(L"Timeout", 0, &a, 0);
                a.vt = VT_UI1; a.bVal = (BYTE)(value * 100 + 0.5f);
                args->Put(L"Brightness", 0, &a, 0);
                if (SUCCEEDED(row->Get(L"__PATH", 0, &v, nullptr, nullptr)))
                    wmi->ExecMethod(v.bstrVal, method, 0, nullptr, args.Get(), nullptr, nullptr);
                result = value;
            }
        }
        VariantClear(&v);
    }
    for (BSTR b : {lang, query, cls, method}) SysFreeString(b);
    return result;
}
}  // namespace

DWORD build() {
    static DWORD b = [] {
        OSVERSIONINFOW v{sizeof v};
        auto f = (LONG(WINAPI*)(OSVERSIONINFOW*))(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
        if (f) f(&v);
        return v.dwBuildNumber;
    }();
    return b;
}

void onMain(std::function<void()> fn) {
    std::lock_guard<std::mutex> l(mainLock);
    mainQueue.push_back(std::move(fn));
    PostThreadMessageW(mainThread, WM_NULL, 0, 0);   // wake the message wait
}
void background(std::function<void()> fn) { diskWorker.run(std::move(fn)); }
void runMainQueue() {
    std::vector<std::function<void()>> q;
    { std::lock_guard<std::mutex> l(mainLock); q.swap(mainQueue); }
    for (auto& f : q) f();
}

void init(bool) {
    mainThread = GetCurrentThreadId();
    indexWorker.run(buildIndex);
    deviceWorker.run([] {
        float b = wmiBrightness(-1);
        onMain([b] { bright = b; g.redraw(); });
    });
    pollStats();
}
void shutdown() { endpoint = nullptr; devices = nullptr; icons.clear(); }

ID2D1Bitmap1* shellIcon(const wstring& path) {
    auto it = icons.find(path);
    if (it != icons.end()) return it->second.bmp.Get();
    if (icons.size() > 1500) icons.clear();
    icons[path];   // marks it as requested
    iconWorker.run([path] {
        auto px = std::make_shared<std::vector<BYTE>>();
        int w = 0, h = 0;
        if (loadIcon(path, *px, w, h)) onMain([=] { icons[path].bmp = gfx::bitmap(*px, w, h); g.redraw(); });
    });
    return nullptr;
}

wstring displayName(const wstring& path) {
    static std::unordered_map<wstring, wstring> cache;
    auto& n = cache[path];
    if (!n.empty()) return n;
    // An exe's file description ("Microsoft Edge") reads better than its file name.
    DWORD z, size = GetFileVersionInfoSizeW(path.c_str(), &z);
    if (size) {
        std::vector<BYTE> d(size);
        struct { WORD lang, cp; }* t;
        UINT len;
        if (GetFileVersionInfoW(path.c_str(), 0, size, d.data()) && VerQueryValueW(d.data(), L"\\VarFileInfo\\Translation", (void**)&t, &len) && len >= 4) {
            wchar_t q[80];
            swprintf(q, 80, L"\\StringFileInfo\\%04x%04x\\FileDescription", t->lang, t->cp);
            wchar_t* v;
            if (VerQueryValueW(d.data(), q, (void**)&v, &len) && len > 1) n = v;
        }
    }
    if (n.empty()) {
        ComPtr<IShellItem> i;
        LPWSTR s = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&i))) && SUCCEEDED(i->GetDisplayName(SIGDN_NORMALDISPLAY, &s))) n = s;
        CoTaskMemFree(s);
    }
    if (n.empty()) n = path.substr(path.find_last_of(L"\\/") + 1);
    return n;
}

wstring keyForWindow(HWND h) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    wstring path = processPath(pid);
    if (path.size() > 24 && _wcsicmp(path.c_str() + path.size() - 24, L"ApplicationFrameHost.exe") == 0) {
        ComPtr<IPropertyStore> ps;   // Store apps: identify by their AppUserModelID
        if (SUCCEEDED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&ps)))) {
            PROPVARIANT v;
            PropVariantInit(&v);
            if (SUCCEEDED(ps->GetValue(PKEY_AppUserModel_ID, &v)) && v.vt == VT_LPWSTR) path = wstring(L"shell:AppsFolder\\") + v.pwszVal;
            PropVariantClear(&v);
        }
    }
    return path;
}

std::vector<AppWindow> windows() {
    static std::unordered_map<HWND, wstring> keys;
    std::vector<AppWindow> out;
    EnumWindows([](HWND h, LPARAM p) -> BOOL {
        if (isAppWindow(h)) {
            wchar_t t[256];
            GetWindowTextW(h, t, 256);
            auto& k = keys[h];
            if (k.empty()) k = keyForWindow(h);
            ((std::vector<AppWindow>*)p)->push_back({h, t, k, IsIconic(h) != 0});
        }
        return TRUE;
    }, (LPARAM)&out);
    for (auto it = keys.begin(); it != keys.end();) it = IsWindow(it->first) ? std::next(it) : keys.erase(it);
    return out;
}

std::vector<RECT> visibleParts(HWND self, RECT area) {
    HRGN left = CreateRectRgnIndirect(&area);
    for (HWND h = GetTopWindow(nullptr); h && h != self; h = GetWindow(h, GW_HWNDNEXT)) {
        if (!IsWindowVisible(h) || IsIconic(h) || ours(h) || cloaked(h)) continue;
        if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TRANSPARENT) continue;
        RECT r;
        if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)) && !GetWindowRect(h, &r)) continue;
        HRGN cut = CreateRectRgnIndirect(&r);
        CombineRgn(left, left, cut, RGN_DIFF);
        DeleteObject(cut);
    }
    std::vector<RECT> out;
    DWORD n = GetRegionData(left, 0, nullptr);
    std::vector<BYTE> buf(n);
    if (n && GetRegionData(left, n, (RGNDATA*)buf.data())) {
        auto d = (RGNDATA*)buf.data();
        auto r = (RECT*)d->Buffer;
        out.assign(r, r + d->rdh.nCount);
    }
    DeleteObject(left);
    return out;
}

void activate(HWND h) {
    if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE);
    SetForegroundWindow(h);
}
void open(const wstring& target, const wstring& args) {
    // Launching can block for seconds (antivirus, network paths): keep it off the UI thread.
    std::thread([=] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        ShellExecuteW(nullptr, L"open", target.c_str(), args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
        CoUninitialize();
    }).detach();
}

const Stats& stats() { return now; }
bool pollStats() {
    Stats old = now;
    float oldVol = vol;
    bool oldMute = mute;
    static ULONGLONG lastIdle = 0, lastTotal = 0;
    FILETIME i, k, u;
    if (GetSystemTimes(&i, &k, &u)) {
        auto q = [](FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; };
        ULONGLONG idle = q(i), total = q(k) + q(u);
        if (lastTotal && total > lastTotal) now.cpu = clampf(1.f - (float)(idle - lastIdle) / (float)(total - lastTotal), 0, 1);
        lastIdle = idle; lastTotal = total;
    }
    MEMORYSTATUSEX m{sizeof m};
    if (GlobalMemoryStatusEx(&m)) {
        now.mem = m.dwMemoryLoad / 100.f;
        now.memTotal = m.ullTotalPhys;
        now.memUsed = m.ullTotalPhys - m.ullAvailPhys;
    }
    ULARGE_INTEGER freeB, totalB;
    if (GetDiskFreeSpaceExW(L"C:\\", &freeB, &totalB, nullptr) && totalB.QuadPart) {
        now.disk = 1.f - (float)((double)freeB.QuadPart / (double)totalB.QuadPart);
        now.diskFree = freeB.QuadPart;
    }
    SYSTEM_POWER_STATUS p;
    if (GetSystemPowerStatus(&p)) {
        now.battery = (p.BatteryFlag & 128) || p.BatteryLifePercent > 100 ? -1 : p.BatteryLifePercent;
        now.charging = p.ACLineStatus == 1;
    }
    DWORD f = 0;
    now.online = InternetGetConnectedState(&f, 0) != 0;

    // Look the default device up again each time, so plugging in headphones just works.
    if (!devices) CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices));
    ComPtr<IMMDevice> dev;
    endpoint = nullptr;
    vol = -1;
    if (devices && SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev)) &&
        SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, (void**)endpoint.GetAddressOf()))) {
        BOOL b = FALSE;
        endpoint->GetMasterVolumeLevelScalar(&vol);
        endpoint->GetMute(&b);
        mute = b;
    }
    return fabsf(old.cpu - now.cpu) > 0.005f || old.mem != now.mem || old.battery != now.battery || old.charging != now.charging ||
           old.online != now.online || fabsf(oldVol - vol) > 0.004f || oldMute != mute;
}
float volume() { return vol; }
bool muted() { return mute; }
void setVolume(float v) {
    if (!endpoint) return;
    vol = clampf(v, 0, 1);
    endpoint->SetMasterVolumeLevelScalar(vol, nullptr);
    if (mute && vol > 0) setMuted(false);
}
void setMuted(bool m) { if (endpoint) { mute = m; endpoint->SetMute(m, nullptr); } }
float brightness() { return bright; }
void setBrightness(float v) {
    bright = clampf(v, 0.02f, 1);
    static float wanted = 0;
    static bool queued = false;   // collapse a drag into the latest value
    wanted = bright;
    if (queued) return;
    queued = true;
    SetTimer(nullptr, 0, 60, [](HWND, UINT, UINT_PTR id, DWORD) {
        KillTimer(nullptr, id);
        queued = false;
        float w = wanted;
        deviceWorker.run([w] { wmiBrightness(w); });
    });
}
void mediaKey(WORD vk) {
    INPUT i[2]{};
    i[0].type = i[1].type = INPUT_KEYBOARD;
    i[0].ki.wVk = i[1].ki.wVk = vk;
    i[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, i, sizeof(INPUT));
}
bool windowsUsesDark() {
    DWORD v = 1, n = sizeof v;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
                 RRF_RT_REG_DWORD, nullptr, &v, &n);
    return v == 0;
}
static const wchar_t* kRun = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool startsAtSignIn() {
    return RegGetValueW(HKEY_CURRENT_USER, kRun, L"LiquidGlassShell", RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}
void setStartAtSignIn(bool on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRun, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    if (on) {
        wchar_t p[MAX_PATH];
        GetModuleFileNameW(nullptr, p, MAX_PATH);
        wstring v = L"\"" + wstring(p) + L"\"";
        RegSetValueExW(k, L"LiquidGlassShell", 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * 2));
    } else RegDeleteValueW(k, L"LiquidGlassShell");
    RegCloseKey(k);
}
wstring knownFolder(const GUID& id) {
    LPWSTR p = nullptr;
    wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) s = p;
    CoTaskMemFree(p);
    return s;
}
}  // namespace sys

// ----------------------------------------------------------------- taskbar
// The taskbar is only hidden, never closed or changed. Its original auto-hide
// state is saved on disk, and a small watchdog process puts everything back if
// the shell is killed.
namespace taskbar {
namespace {
bool active = false;
HANDLE dog = nullptr;
HWND bar() { return FindWindowW(L"Shell_TrayWnd", nullptr); }
int state() { APPBARDATA d{sizeof d}; return (int)SHAppBarMessage(ABM_GETSTATE, &d); }
void setState(int s) {
    APPBARDATA d{sizeof d};
    d.hWnd = bar();
    d.lParam = s;
    SHAppBarMessage(ABM_SETSTATE, &d);
}
void restore(int original) {
    if (HWND h = bar()) {
        setState(original);
        ShowWindow(h, SW_SHOWNA);
    }
    iniSet(L"Taskbar", L"original", nullptr);
}
}  // namespace

int watchdog(DWORD pid, int original) {
    HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (p) WaitForSingleObject(p, INFINITE);
    // Only step in if the shell did not get to restore the taskbar itself.
    if (!iniGet(L"Taskbar", L"original").empty()) restore(original);
    return 0;
}
void replace(bool on) {
    if (on == active) return;
    if (!on) {
        active = false;
        wstring saved = iniGet(L"Taskbar", L"original", L"0");
        if (dog) { TerminateProcess(dog, 0); CloseHandle(dog); dog = nullptr; }   // our own child
        restore(_wtoi(saved.c_str()));
        return;
    }
    if (!bar()) return;
    wstring saved = iniGet(L"Taskbar", L"original");   // left over from a crash
    int original = saved.empty() ? state() : _wtoi(saved.c_str());
    iniSet(L"Taskbar", L"original", std::to_wstring(original).c_str());
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wstring cmd = L"\"" + wstring(exe) + L"\" --watchdog " + std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(original);
    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        iniSet(L"Taskbar", L"original", nullptr);      // no safety net: leave the taskbar alone
        return;
    }
    CloseHandle(pi.hThread);
    dog = pi.hProcess;
    active = true;
    setState(ABS_AUTOHIDE);                            // hands its space back to windows
    ShowWindow(bar(), SW_HIDE);
}
bool replaced() { return active; }
int heightAtBottom(HMONITOR m) {
    HWND h = bar();
    RECT r;
    MONITORINFO mi{sizeof mi};
    if (active || !h || !IsWindowVisible(h) || (state() & ABS_AUTOHIDE) || !GetWindowRect(h, &r) || !GetMonitorInfoW(m, &mi)) return 0;
    bool bottom = r.bottom >= mi.rcMonitor.bottom && r.left <= mi.rcMonitor.left && r.right >= mi.rcMonitor.right && r.top > mi.rcMonitor.top;
    return bottom ? mi.rcMonitor.bottom - r.top : 0;
}
void keepHidden() {   // Explorer shows it again now and then (Start menu, restarts)
    if (!active) return;
    HWND h = bar();
    if (h && IsWindowVisible(h)) {
        if (!(state() & ABS_AUTOHIDE)) setState(ABS_AUTOHIDE);
        ShowWindow(h, SW_HIDE);
    }
}
}  // namespace taskbar
