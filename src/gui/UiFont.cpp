// SPDX-License-Identifier: LGPL-3.0-only
// Ported from Item Scroller for LeviLamina (src/Overlay.cpp, namespace ttf;
// LGPL-3.0, the same author as this port).
#include "gui/UiFont.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <unordered_map>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "ll/api/mod/NativeMod.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/container/Blob.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/image/Image.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core_graphics/ImageBuffer.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"

#include "mod/MiniHud.h"
#include "util/Lang.h"

namespace minihud::gui::ui_font {

namespace {

// One glyph atlas texture: every glyph is drawn from the same texture, so a
// whole layer of text goes to the renderer in one batch per color (the UI
// renderer binds one texture per flushImages call).
constexpr int kAtlas = 1024;

struct Glyph {
    int   u = 0, v = 0, w = 0, h = 0; // cell in the atlas
    float adv = 0;                    // advance in pixels
};

bool                                     gTried = false, gOk = false;
HDC                                      gDc    = nullptr;
HFONT                                    gFont  = nullptr;
int                                      gPx    = 21; // glyph height
int                                      gCellH = 25;
int                                      gAscent = 0;
std::unordered_map<std::uint32_t, Glyph> gGlyphs;
std::vector<std::uint32_t>               gPixels; // atlas, RGBA8
int                                      gPenX = 1, gPenY = 1;
bool                                     gDirty    = false; // glyphs added since the last upload
bool                                     gFull     = false;
ResourceLocation*                        gLoc      = nullptr; // current atlas texture
int                                      gVersion  = 0;
int                                      gMisses   = 0;
bool                                     gAnyDrawn = false;
int                                      gUploads  = 0;
std::unordered_map<std::string, float>   gWidths;

// Windows fonts for what Noto Sans JP lacks (hangul) and for the Chinese
// and Korean forms of the CJK characters: the one of the UI language is
// tried first for CJK text, the others when a glyph is missing.
struct Face {
    HFONT font   = nullptr;
    int   ascent = 0;
};
std::vector<Face> gFallbacks;
int               gPreferred = -1; // index in gFallbacks for CJK text
std::string       gLangCode;

ll::io::Logger& logger() { return MiniHud::getInstance().getSelf().getLogger(); }

void disable(char const* why) {
    if (!gOk) return;
    gOk = false;
    logger().warn("font: using the game font ({})", why);
}

std::wstring wide(std::string const& s) {
    int          n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// UTF-16 -> code points
std::vector<std::uint32_t> codepoints(std::string const& s) {
    auto                       w = wide(s);
    std::vector<std::uint32_t> out;
    for (std::size_t i = 0; i < w.size(); ++i) {
        std::uint32_t c = w[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < w.size()) {
            c = 0x10000 + ((c - 0xD800) << 10) + (w[i + 1] - 0xDC00);
            ++i;
        }
        out.push_back(c);
    }
    return out;
}

std::wstring toWide(std::uint32_t c) {
    if (c < 0x10000) return std::wstring(1, static_cast<wchar_t>(c));
    c -= 0x10000;
    return {static_cast<wchar_t>(0xD800 + (c >> 10)), static_cast<wchar_t>(0xDC00 + (c & 0x3FF))};
}

HFONT makeFont(wchar_t const* face, int px) {
    LOGFONTW lf{};
    lf.lfHeight  = px; // cell height
    lf.lfWeight  = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = ANTIALIASED_QUALITY;
    wcsncpy_s(lf.lfFaceName, face, LF_FACESIZE - 1);
    HFONT f = CreateFontIndirectW(&lf);
    if (!f) return nullptr;
    HGDIOBJ old = SelectObject(gDc, f);
    wchar_t got[LF_FACESIZE]{};
    GetTextFaceW(gDc, LF_FACESIZE, got);
    SelectObject(gDc, old);
    if (wcscmp(got, face) != 0) {
        DeleteObject(f);
        return nullptr;
    }
    return f;
}

bool hasGlyph(HFONT f, std::wstring const& ws) {
    if (ws.size() != 1) return true; // surrogate pairs: no check
    HGDIOBJ old = SelectObject(gDc, f);
    WORD    idx = 0xFFFF;
    DWORD   n   = GetGlyphIndicesW(gDc, ws.c_str(), 1, &idx, GGI_MARK_NONEXISTING_GLYPHS);
    SelectObject(gDc, old);
    return n != GDI_ERROR && idx != 0xFFFF;
}

bool isCjk(std::uint32_t c) {
    return (c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF)
        || (c >= 0x1100 && c <= 0x11FF) || (c >= 0x20000 && c <= 0x3FFFF);
}

void makeFallbacks() {
    for (auto& f : gFallbacks) DeleteObject(f.font);
    gFallbacks.clear();
    gPreferred = -1;
    struct Name {
        wchar_t const* face;
        char const*    lang;
    };
    static constexpr Name names[]{
        {L"Microsoft YaHei UI", "zh_CN"},
        {L"Microsoft JhengHei UI", "zh_TW"},
        {L"Malgun Gothic", "ko_KR"},
        {L"Yu Gothic UI", "ja_JP"},
        {L"Segoe UI Symbol", ""},
    };
    for (auto const& n : names) {
        HFONT f = makeFont(n.face, gPx);
        if (!f) continue;
        HGDIOBJ     old = SelectObject(gDc, f);
        TEXTMETRICW tm{};
        GetTextMetricsW(gDc, &tm);
        SelectObject(gDc, old);
        if (gLangCode == n.lang && gLangCode != "ja_JP") gPreferred = static_cast<int>(gFallbacks.size());
        gFallbacks.push_back({f, tm.tmAscent});
    }
}

void resetAtlas() {
    gGlyphs.clear();
    gWidths.clear();
    gPixels.assign(static_cast<std::size_t>(kAtlas) * kAtlas, 0x00FFFFFF);
    gPenX  = 1;
    gPenY  = 1;
    gFull  = false;
    gDirty = true;
}

bool selectFont() {
    if (gFont) DeleteObject(gFont);
    gFont = makeFont(L"Noto Sans JP Regular", gPx);
    if (!gFont) gFont = makeFont(L"Noto Sans JP", gPx);
    if (!gFont) return false;
    HGDIOBJ     old = SelectObject(gDc, gFont);
    TEXTMETRICW tm{};
    GetTextMetricsW(gDc, &tm);
    SelectObject(gDc, old);
    gAscent = tm.tmAscent;
    gCellH  = gPx + 4;
    makeFallbacks();
    resetAtlas();
    return true;
}

bool init() {
    if (gTried) return gOk;
    gTried = true;
    try {
        auto const        dir = MiniHud::getInstance().getSelf().getModDir() / "assets" / "fonts";
        std::ifstream     in(dir / "NotoSansJP-wght.ttf", std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        DWORD             count = 0;
        if (data.empty() || !AddFontMemResourceEx(data.data(), static_cast<DWORD>(data.size()), nullptr, &count)) {
            logger().warn("font: NotoSansJP-wght.ttf not found in {}, using the game font", dir.string());
            return false;
        }
        gDc = CreateCompatibleDC(nullptr);
        if (!selectFont()) {
            logger().warn("font: Noto Sans JP could not be selected, using the game font");
            return false;
        }
        gOk = true;
    } catch (...) {}
    return gOk;
}

// Rasterizes a glyph into the atlas (once).
Glyph const* glyph(std::uint32_t cp) {
    if (auto it = gGlyphs.find(cp); it != gGlyphs.end()) return &it->second;
    if (gFull) return nullptr;
    auto ws   = toWide(cp);
    Face face{gFont, gAscent};
    if (cp > 0x7F) {
        bool chosen = false;
        if (gPreferred >= 0 && isCjk(cp) && hasGlyph(gFallbacks[gPreferred].font, ws)) {
            face   = gFallbacks[gPreferred];
            chosen = true;
        }
        if (!chosen && !hasGlyph(gFont, ws)) {
            for (auto const& f : gFallbacks) {
                if (hasGlyph(f.font, ws)) {
                    face = f;
                    break;
                }
            }
        }
    }
    HGDIOBJ oldFont = SelectObject(gDc, face.font);
    SIZE    sz{};
    GetTextExtentPoint32W(gDc, ws.c_str(), static_cast<int>(ws.size()), &sz);
    Glyph g;
    g.adv = static_cast<float>(sz.cx);
    g.w   = sz.cx + 4; // room for overhangs
    g.h   = gCellH;
    if (cp == ' ' || sz.cx <= 0) {
        g.w = 0;
        SelectObject(gDc, oldFont);
        return &(gGlyphs[cp] = g);
    }
    if (gPenX + g.w + 1 > kAtlas) {
        gPenX = 1;
        gPenY += gCellH + 1;
    }
    if (gPenY + g.h + 1 > kAtlas) {
        gFull = true;
        SelectObject(gDc, oldFont);
        return nullptr;
    }
    g.u = gPenX;
    g.v = gPenY;
    gPenX += g.w + 1;

    BITMAPINFO bi{};
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = g.w;
    bi.bmiHeader.biHeight      = -g.h;
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void*   bits = nullptr;
    HBITMAP bmp  = CreateDIBSection(gDc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) {
        SelectObject(gDc, oldFont);
        return nullptr;
    }
    HGDIOBJ old = SelectObject(gDc, bmp);
    std::memset(bits, 0, static_cast<std::size_t>(g.w) * g.h * 4);
    SetBkMode(gDc, TRANSPARENT);
    SetTextColor(gDc, RGB(255, 255, 255));
    TextOutW(gDc, 2, 1 + gAscent - face.ascent, ws.c_str(), static_cast<int>(ws.size())); // on the same baseline
    GdiFlush();
    auto const* src = static_cast<std::uint32_t const*>(bits);
    for (int y = 0; y < g.h; ++y) {
        for (int x = 0; x < g.w; ++x) {
            std::uint32_t p = src[static_cast<std::size_t>(y) * g.w + x];
            std::uint32_t a = std::max({p & 0xFF, (p >> 8) & 0xFF, (p >> 16) & 0xFF});
            gPixels[static_cast<std::size_t>(g.v + y) * kAtlas + g.u + x] = (a << 24) | 0x00FFFFFF;
        }
    }
    SelectObject(gDc, old);
    SelectObject(gDc, oldFont);
    DeleteObject(bmp);
    gDirty = true;
    return &(gGlyphs[cp] = g);
}

// Uploads the atlas when glyphs were added (a new texture name each time).
void upload(MinecraftUIRenderContext& ui) {
    if (!gDirty && gLoc) return;
    auto group = ui.mClient.getTextureGroup();
    if (!group) return;
    if (gUploads > 64 && !gAnyDrawn) { // never once drawable: give up on the font
        disable("the glyph atlas never became drawable");
        return;
    }
    auto* loc = new ResourceLocation(Core::PathView("minihud/font_atlas_" + std::to_string(gVersion++)), ResourceFileSystem::Raw);
    mce::Image img(kAtlas, kAtlas, mce::ImageFormat::RGBA8Unorm, mce::ImageUsage::SRGB);
    img.mAlphaUsage = mce::AlphaUsage::Transparent;
    img.setRawImage(mce::Blob(reinterpret_cast<std::uint8_t const*>(gPixels.data()), gPixels.size() * sizeof(std::uint32_t)));
    group->uploadTexture(*loc, cg::ImageBuffer(std::move(img)));
    if (gLoc) {
        try {
            group->unloadTexture(*gLoc, false);
        } catch (...) {}
    }
    gLoc    = loc; // old locations are leaked on purpose (game destructors at exit)
    gDirty  = false;
    gMisses = 0;
    ++gUploads;
}

mce::Color toColor(std::uint32_t c) {
    return mce::Color{static_cast<float>((c >> 16) & 0xFF) / 255.f, static_cast<float>((c >> 8) & 0xFF) / 255.f,
                      static_cast<float>(c & 0xFF) / 255.f, 1.f};
}

} // namespace

// Follows the UI language (the fallback font used first for CJK text).
void syncLanguage() {
    std::string const code = Lang::get().code();
    if (code == gLangCode) return;
    gLangCode = code;
    if (gOk) {
        makeFallbacks();
        resetAtlas();
    }
}

bool available() {
    if (!init() || !gOk) return false;
    syncLanguage();
    return gOk;
}

void setPixelSize(int px) {
    px = std::clamp(px, 8, 64);
    if (px == gPx) return;
    gPx = px;
    if (gOk && !selectFont()) disable("the font size could not be selected");
}

int pixelSize() { return gPx; }

float width(std::string const& s) {
    if (!available()) return 0.f;
    if (auto it = gWidths.find(s); it != gWidths.end()) return it->second;
    float w = 0;
    for (auto cp : codepoints(s)) {
        if (auto const* g = glyph(cp)) w += g->adv;
    }
    if (gWidths.size() > 8192) gWidths.clear();
    gWidths.emplace(s, w);
    return w;
}

bool draw(MinecraftUIRenderContext& ui, std::vector<Run>& runs, float k) {
    if (runs.empty()) return true;
    if (!available()) return false;
    for (auto const& r : runs) { // every glyph in the atlas, then one upload
        for (auto cp : codepoints(r.text)) glyph(cp);
    }
    upload(ui);
    if (!gOk || !gLoc) return false;
    auto                                             tex  = ui.getTexture(*gLoc, false);
    std::shared_ptr<BedrockTextureData const> const& ref  = tex.mClientTexture;
    std::shared_ptr<BedrockTextureData const>        data = ref;
    if (!data || data->mIsMissingTexture == IsMissingTexture::Yes) {
        // The game drops runtime textures when it leaves a world or reloads
        // resources: upload the atlas again (it was drawable before).
        if (++gMisses > 30) {
            if (gAnyDrawn) {
                gDirty   = true;
                gMisses  = 0;
                gUploads = 0;
            } else if (gMisses > 120) {
                disable("the glyph atlas is missing");
            }
        }
        return false;
    }
    gAnyDrawn = true;

    // pending rectangles first (they share the image batch)
    static HashedString const flushMaterial{"ui_flush"};
    static HashedString const material{"ui_textured_and_glcolor"};
    ui.flushImages(toColor(0xFFFFFFFF), 1.0f, flushMaterial);

    std::stable_sort(runs.begin(), runs.end(), [](Run const& a, Run const& b) { return a.color < b.color; });
    float const   A       = static_cast<float>(kAtlas);
    std::uint32_t pending = 0;
    bool          any     = false;
    for (auto const& r : runs) {
        if (any && r.color != pending) {
            ui.flushImages(toColor(pending), static_cast<float>((pending >> 24) & 0xFF) / 255.f, material);
            any = false;
        }
        float x = std::round(r.x), y = std::round(r.y);
        for (auto cp : codepoints(r.text)) {
            auto const* gl = glyph(cp);
            if (!gl) continue;
            if (gl->w > 0) {
                ui.drawImage(
                    *data->mClientTexture,
                    glm::vec2{(x - 2) * k, (y - 1) * k},
                    glm::vec2{static_cast<float>(gl->w) * k, static_cast<float>(gl->h) * k},
                    glm::vec2{static_cast<float>(gl->u) / A, static_cast<float>(gl->v) / A},
                    glm::vec2{static_cast<float>(gl->w) / A, static_cast<float>(gl->h) / A},
                    false
                );
                any = true;
            }
            x += gl->adv;
        }
        pending = r.color;
    }
    if (any) ui.flushImages(toColor(pending), static_cast<float>((pending >> 24) & 0xFF) / 255.f, material);
    return true;
}

} // namespace minihud::gui::ui_font
