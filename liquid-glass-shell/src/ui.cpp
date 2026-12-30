// Small 2D drawing kit on Direct2D: text, shapes and a stroked icon set.
#include "app.h"
#include <map>
#include <cstdlib>

namespace ui {
namespace {
float opacity = 1;
ComPtr<ID2D1SolidColorBrush> brush;
ComPtr<IDWriteFactory> dwrite;
wstring family;
ComPtr<ID2D1StrokeStyle> roundCap;

ID2D1SolidColorBrush* ink(Color c) {
    if (!brush) gfx::dc->CreateSolidColorBrush(D2D1::ColorF(0), &brush);
    brush->SetColor(D2D1::ColorF(c.r, c.g, c.b, c.a * opacity));
    return brush.Get();
}
ID2D1StrokeStyle* caps() {
    if (!roundCap) {
        ComPtr<ID2D1Factory> f;
        gfx::dc->GetFactory(&f);
        D2D1_STROKE_STYLE_PROPERTIES p{};
        p.startCap = p.endCap = p.dashCap = D2D1_CAP_STYLE_ROUND;
        p.lineJoin = D2D1_LINE_JOIN_ROUND;
        p.miterLimit = 10;
        f->CreateStrokeStyle(&p, nullptr, 0, &roundCap);
    }
    return roundCap.Get();
}
D2D1_RECT_F rf(const Rect& r) { return {r.x, r.y, r.r(), r.b()}; }

IDWriteTextFormat* format(float size, int weight) {
    if (!dwrite) {
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)dwrite.GetAddressOf());
        ComPtr<IDWriteFontCollection> fonts;
        dwrite->GetSystemFontCollection(&fonts, FALSE);
        family = L"Segoe UI";
        for (auto name : {L"Segoe UI Variable Text", L"Segoe UI", L"Inter", L"Noto Sans", L"DejaVu Sans"}) {
            UINT32 i; BOOL ok = FALSE;
            if (fonts && SUCCEEDED(fonts->FindFamilyName(name, &i, &ok)) && ok) { family = name; break; }
        }
    }
    static std::map<std::pair<int, int>, ComPtr<IDWriteTextFormat>> cache;
    auto& f = cache[{(int)(size * 4), weight}];
    if (!f) {
        dwrite->CreateTextFormat(family.c_str(), nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL,
                                 DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        ComPtr<IDWriteInlineObject> dots;
        dwrite->CreateEllipsisTrimmingSign(f.Get(), &dots);
        DWRITE_TRIMMING t{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        f->SetTrimming(&t, dots.Get());
    }
    return f.Get();
}

// Icons on a 24-unit grid. M/L/C/Z as in SVG; O cx cy r draws a circle.
const std::map<std::string, const char*> kIcons = {
    {"drop", "M12 3 C12 3 5.5 10.5 5.5 15 C5.5 18.6 8.4 21 12 21 C15.6 21 18.5 18.6 18.5 15 C18.5 10.5 12 3 12 3 M9 15.5 C9 17 10.2 18 11.7 18"},
    {"search", "O 10.5 10.5 6 M15 15 L20 20"},
    {"control", "M8 5 L16 5 C20.5 5 20.5 11 16 11 L8 11 C3.5 11 3.5 5 8 5 O 8 8 0.8 M8 13.5 L16 13.5 C20.5 13.5 20.5 19.5 16 19.5 L8 19.5 C3.5 19.5 3.5 13.5 8 13.5 O 16 16.5 0.8"},
    {"wifi", "M3 9.5 C8 5 16 5 21 9.5 M6.3 13 C9.6 10 14.4 10 17.7 13 M9.5 16.4 C11 15.2 13 15.2 14.5 16.4 O 12 19.3 0.4"},
    {"bluetooth", "M7 7.5 L17 16.5 L12 21 L12 3 L17 7.5 L7 16.5"},
    {"volume", "M4 9.5 L4 14.5 L7.5 14.5 L12 18.5 L12 5.5 L7.5 9.5 Z M15.5 9 C17 10.6 17 13.4 15.5 15 M18 6.5 C21 9.5 21 14.5 18 17.5"},
    {"mute", "M4 9.5 L4 14.5 L7.5 14.5 L12 18.5 L12 5.5 L7.5 9.5 Z M16 9.5 L21 14.5 M21 9.5 L16 14.5"},
    {"sun", "O 12 12 4 M12 3 L12 4.5 M12 19.5 L12 21 M3 12 L4.5 12 M19.5 12 L21 12 M5.6 5.6 L6.7 6.7 M17.3 17.3 L18.4 18.4 M5.6 18.4 L6.7 17.3 M17.3 6.7 L18.4 5.6"},
    {"moon", "M19.5 14.5 C18 15.3 16.3 15.6 14.6 15.3 C10.7 14.7 8 11 8.6 7.1 C8.8 5.9 9.3 4.8 10 3.9 C6 4.7 3.3 8.5 4 12.7 C4.7 17.2 9 20.3 13.4 19.6 C16.3 19.1 18.6 17.1 19.5 14.5"},
    {"gear", "O 12 12 3 O 12 12 6.8 M12 3 L12 5.2 M12 18.8 L12 21 M3 12 L5.2 12 M18.8 12 L21 12 M5.6 5.6 L7.2 7.2 M16.8 16.8 L18.4 18.4 M5.6 18.4 L7.2 16.8 M16.8 7.2 L18.4 5.6"},
    {"trash", "M4.5 6.5 L19.5 6.5 M9 6.5 L9.5 4 L14.5 4 L15 6.5 M6.5 6.5 L7.4 20 L16.6 20 L17.5 6.5 M10.3 10 L10.6 16.5 M13.7 10 L13.4 16.5"},
    {"folder", "M4 18.5 L4 6 L10 6 L12 8.5 L20 8.5 L20 18.5 Z"},
    {"home", "M3.5 11.5 L12 4 L20.5 11.5 M6 9.6 L6 20 L18 20 L18 9.6 M10 20 L10 14 L14 14 L14 20"},
    {"desktop", "M3.5 5 L20.5 5 L20.5 16 L3.5 16 Z M12 16 L12 20 M8 20 L16 20"},
    {"document", "M6 3.5 L14 3.5 L18.5 8 L18.5 20.5 L6 20.5 Z M14 3.5 L14 8 L18.5 8 M9 12.5 L15.5 12.5 M9 16 L15.5 16"},
    {"download", "M12 4 L12 15 M7.5 11 L12 15.5 L16.5 11 M4.5 19.5 L19.5 19.5"},
    {"picture", "M4 5 L20 5 L20 19 L4 19 Z O 9 10 1.6 M4 17 L9.5 13 L13 16 L16.5 12 L20 15.5"},
    {"music", "O 7.5 17.5 2.5 O 16.5 15.5 2.5 M10 17.5 L10 6 L19 4 L19 15.5"},
    {"video", "M4 5.5 L20 5.5 L20 18.5 L4 18.5 Z M10 9 L10 15 L15 12 Z"},
    {"drive", "M4 13 L6.5 5.5 L17.5 5.5 L20 13 L20 18.5 L4 18.5 Z M4 13 L20 13 O 16.5 15.8 0.5"},
    {"back", "M14.5 5.5 L8 12 L14.5 18.5"}, {"forward", "M9.5 5.5 L16 12 L9.5 18.5"},
    {"up", "M12 19 L12 5.5 M6.5 11 L12 5.5 L17.5 11"},
    {"plus", "M12 5 L12 19 M5 12 L19 12"}, {"close", "M6.5 6.5 L17.5 17.5 M17.5 6.5 L6.5 17.5"},
    {"minimize", "M6 12.5 L18 12.5"}, {"maximize", "M6.5 6.5 L17.5 6.5 L17.5 17.5 L6.5 17.5 Z"},
    {"check", "M5 12.5 L10 17.5 L19 7"},
    {"grid", "M4.5 4.5 L10 4.5 L10 10 L4.5 10 Z M14 4.5 L19.5 4.5 L19.5 10 L14 10 Z M4.5 14 L10 14 L10 19.5 L4.5 19.5 Z M14 14 L19.5 14 L19.5 19.5 L14 19.5 Z"},
    {"list", "M8.5 6 L20 6 M8.5 12 L20 12 M8.5 18 L20 18 O 4.5 6 0.4 O 4.5 12 0.4 O 4.5 18 0.4"},
    {"play", "M8 5.5 L8 18.5 L18.5 12 Z"}, {"next", "M6 6 L6 18 L14.5 12 Z M17.5 6 L17.5 18"}, {"prev", "M18 6 L18 18 L9.5 12 Z M6.5 6 L6.5 18"},
    {"widgets", "M4.5 4.5 L19.5 4.5 L19.5 10 L4.5 10 Z O 7.6 16.6 3 M14 14 L19.5 14 L19.5 19.5 L14 19.5 Z"},
    {"globe", "O 12 12 8.5 M3.5 12 L20.5 12 M12 3.5 C7.5 8 7.5 16 12 20.5 C16.5 16 16.5 8 12 3.5"},
    {"calc", "M6 3.5 L18 3.5 L18 20.5 L6 20.5 Z M9 7.5 L15 7.5 M9 12 L9.1 12 M12 12 L12.1 12 M15 12 L15.1 12 M9 16 L9.1 16 M12 16 L12.1 16 M15 16 L15.1 16"},
    {"look", "O 9 12 5.5 O 15 12 5.5"},
    {"bolt", "M13 3.5 L6 13.5 L11.5 13.5 L11 20.5 L18 10.5 L12.5 10.5 Z"},
};

ID2D1PathGeometry* iconPath(const char* name) {
    static std::unordered_map<std::string, ComPtr<ID2D1PathGeometry>> cache;
    auto& p = cache[name];
    if (p) return p.Get();
    auto it = kIcons.find(name);
    if (it == kIcons.end()) return nullptr;
    ComPtr<ID2D1Factory> f;
    gfx::dc->GetFactory(&f);
    f->CreatePathGeometry(&p);
    ComPtr<ID2D1GeometrySink> k;
    p->Open(&k);
    const char* s = it->second;
    bool open = false;
    auto num = [&] { char* e; float v = strtof(s, &e); s = e; return v; };
    auto pt = [&] { float x = num(); float y = num(); return D2D1_POINT_2F{x, y}; };
    auto end = [&](D2D1_FIGURE_END how) { if (open) k->EndFigure(how); open = false; };
    while (*s) {
        char c = *s++;
        if (c == 'M') { end(D2D1_FIGURE_END_OPEN); k->BeginFigure(pt(), D2D1_FIGURE_BEGIN_HOLLOW); open = true; }
        else if (c == 'L') k->AddLine(pt());
        else if (c == 'C') { D2D1_BEZIER_SEGMENT b; b.point1 = pt(); b.point2 = pt(); b.point3 = pt(); k->AddBezier(b); }
        else if (c == 'Z') end(D2D1_FIGURE_END_CLOSED);
        else if (c == 'O') {
            end(D2D1_FIGURE_END_OPEN);
            D2D1_POINT_2F o = pt();
            float r = num(), q = r * 0.5523f;
            k->BeginFigure({o.x + r, o.y}, D2D1_FIGURE_BEGIN_HOLLOW);
            k->AddBezier({{o.x + r, o.y + q}, {o.x + q, o.y + r}, {o.x, o.y + r}});
            k->AddBezier({{o.x - q, o.y + r}, {o.x - r, o.y + q}, {o.x - r, o.y}});
            k->AddBezier({{o.x - r, o.y - q}, {o.x - q, o.y - r}, {o.x, o.y - r}});
            k->AddBezier({{o.x + q, o.y - r}, {o.x + r, o.y - q}, {o.x + r, o.y}});
            k->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
    }
    end(D2D1_FIGURE_END_OPEN);
    k->Close();
    return p.Get();
}
}  // namespace

void setOpacity(float a) { opacity = clampf(a, 0, 1); }

void fill(const Rect& r, float radius, Color c) {
    if (radius <= 0) gfx::dc->FillRectangle(rf(r), ink(c));
    else {
        radius = std::min(radius, std::min(r.w, r.h) / 2);
        gfx::dc->FillRoundedRectangle(D2D1_ROUNDED_RECT{rf(r), radius, radius}, ink(c));
    }
}
void stroke(const Rect& r, float radius, Color c, float width) {
    Rect i = r.inset(width / 2);
    gfx::dc->DrawRoundedRectangle(D2D1_ROUNDED_RECT{rf(i), radius, radius}, ink(c), width);
}
void line(float x0, float y0, float x1, float y1, Color c, float width) {
    gfx::dc->DrawLine({x0, y0}, {x1, y1}, ink(c), width, caps());
}
void circle(float cx, float cy, float r, Color c) { gfx::dc->FillEllipse(D2D1_ELLIPSE{{cx, cy}, r, r}, ink(c)); }
void arc(float cx, float cy, float r, float from, float to, Color c, float width) {
    // Short chords: simple, and indistinguishable at this size.
    int n = std::max(2, (int)(fabsf(to - from) * 72));
    ComPtr<ID2D1Factory> f;
    gfx::dc->GetFactory(&f);
    ComPtr<ID2D1PathGeometry> p;
    ComPtr<ID2D1GeometrySink> k;
    f->CreatePathGeometry(&p);
    p->Open(&k);
    for (int i = 0; i <= n; i++) {
        float a = (from + (to - from) * i / n - 0.25f) * 6.2831853f;
        D2D1_POINT_2F q{cx + cosf(a) * r, cy + sinf(a) * r};
        if (i) k->AddLine(q); else k->BeginFigure(q, D2D1_FIGURE_BEGIN_HOLLOW);
    }
    k->EndFigure(D2D1_FIGURE_END_OPEN);
    k->Close();
    gfx::dc->DrawGeometry(p.Get(), ink(c), width, caps());
}
void text(const wstring& s, const Rect& r, float size, int weight, Color c, Align a) {
    if (s.empty() || r.w <= 0) return;
    auto f = format(size, weight);
    f->SetTextAlignment(a == kCenter ? DWRITE_TEXT_ALIGNMENT_CENTER : a == kRight ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
    gfx::dc->DrawText(s.c_str(), (UINT32)s.size(), f, rf(r), ink(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
float measure(const wstring& s, float size, int weight) {
    auto f = format(size, weight);
    ComPtr<IDWriteTextLayout> l;
    DWRITE_TEXT_METRICS m{};
    if (SUCCEEDED(dwrite->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, 4000, 100, &l))) l->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}
void icon(const char* name, const Rect& r, Color c, float width) {
    auto p = iconPath(name);
    if (!p) return;
    float k = std::min(r.w, r.h) / 24;
    D2D1_MATRIX_3X2_F old;
    gfx::dc->GetTransform(&old);
    gfx::dc->SetTransform(D2D1::Matrix3x2F(k, 0, 0, k, r.cx() - 12 * k, r.cy() - 12 * k) * *D2D1::Matrix3x2F::ReinterpretBaseType(&old));
    gfx::dc->DrawGeometry(p, ink(c), width, caps());
    gfx::dc->SetTransform(old);
}
void image(ID2D1Bitmap1* b, const Rect& r, float alpha) {
    if (b) gfx::dc->DrawBitmap(b, rf(r), alpha * opacity, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
}
void clip(const Rect& r) { gfx::dc->PushAxisAlignedClip(rf(r), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); }
void unclip() { gfx::dc->PopAxisAlignedClip(); }
}  // namespace ui
