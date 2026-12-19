// Overlay text beyond PengVIn's own letters. PengVIn's overlay font holds ASCII and a few signs and draws '?' for
// anything else, so a line with other letters is laid out here: its ASCII runs go to PengVIn's text call, the letters
// of port/glyphs.h (the same typeface, sizes and hinting) are drawn between them from one canvas. A letter that neither
// font has stays PengVIn's '?'. Overlay thread only.
#pragma once

#include <pengvin_mod.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "glyphs.h"

namespace vhtext {

// The next code point of S from AT on; a broken byte counts as one unknown character.
inline uint32_t next(const std::string& s, size_t& at) {
    const auto byte = [&](size_t i) { return i < s.size() ? static_cast<uint8_t>(s[i]) : 0u; };
    const uint32_t c = byte(at++);
    const int more = c < 0xC0 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
    if (c < 0x80) return c;
    if (!more) return 0xFFFD;
    uint32_t v = c & (0x3Fu >> more);
    for (int i = 0; i < more; i++) {
        if ((byte(at) & 0xC0) != 0x80) return 0xFFFD;
        v = v << 6 | (byte(at++) & 0x3F);
    }
    return v;
}

inline const vhglyphs::Glyph* find(uint32_t code, int weight, int size) {
    if (code < 0x80 || code > 0xFFFF) return nullptr;
    const auto key = [](uint32_t c, int w, int s) { return c << 8 | static_cast<uint32_t>(w) << 4 | static_cast<uint32_t>(s); };
    const uint32_t want = key(code, weight, size);
    const auto* end = std::end(vhglyphs::kGlyphs);
    const auto* g = std::lower_bound(std::begin(vhglyphs::kGlyphs), end, want,
                                     [&](const vhglyphs::Glyph& a, uint32_t k) { return key(a.code, a.weight, a.size) < k; });
    return g != end && key(g->code, g->weight, g->size) == want ? g : nullptr;
}

// Whether S has a letter that only port/glyphs.h has.
inline bool ours(const std::string& s) {
    for (size_t at = 0; at < s.size();)
        if (find(next(s, at), 0, 0)) return true;
    return false;
}

// The width of S in em, with the letters PengVIn takes at SCALE. No surface needed: any thread.
inline float units(const std::string& s, float scale) {
    const int weight = scale < 0.95f ? 0 : 1;
    float sum = 0;
    for (size_t at = 0; at < s.size();) {
        const uint32_t c = next(s, at);
        const auto* g = find(c, weight, 0);
        sum += g ? g->advance : vhglyphs::kAscii[weight][(c >= 0x20 && c < 0x7F ? c : '?') - 0x20];
    }
    return sum;
}
// The em of PengVIn's letters at scale 1, in pixels. Overlay thread.
inline float em(const pengvin_overlay_t* o) {
    static constexpr const char* sample = "The quick brown fox jumps over the lazy dog";
    float w = 0, h = 0;
    o->measure(o->ctx, {reinterpret_cast<const uint8_t*>(sample), std::char_traits<char>::length(sample)}, 1.0f, &w, &h);
    return w / units(sample, 1.0f);
}

class Painter {
public:
    // As surface->text: X, Y is the line's top left, top middle (ALIGN 1) or top right (ALIGN 2).
    void draw(const pengvin_overlay_t* o, float x, float y, const std::string& s, float scale, float r, float g, float b,
              float a, int align) {
        if (!o->text) return;
        if (!ours(s) || !ready(o)) return hostText(o, x, y, s, scale, r, g, b, a, align);
        const Face f = face(o, scale);
        std::vector<Piece> pieces;
        const float width = layOut(o, s, scale, f, pieces);
        const float left = std::round(x) - (align == 1 ? std::floor(width / 2) : align == 2 ? width : 0.f);
        const float base = std::round(y) + f.ascent;
        std::vector<pengvin_mesh_vertex_t> v;
        std::vector<uint32_t> ix;
        for (const Piece& p : pieces) {
            if (!p.glyph) {
                hostText(o, left + p.pen, y, p.run, scale, r, g, b, a, 0);
                continue;
            }
            const Slot* t = slot(p.glyph, f.factor);
            if (!t) {  // the canvas is full: what is queued keeps the old picture, and a new one starts
                flush(o, v, ix);
                clear();
                t = slot(p.glyph, f.factor);
                if (!t) continue;
            }
            const float gx = left + std::round(p.pen + p.glyph->left * f.factor);
            const float gy = base + std::round(p.glyph->top * f.factor);
            const uint32_t n = static_cast<uint32_t>(v.size());
            for (int c = 0; c < 4; c++) {
                const int dx = c == 1 || c == 2 ? t->w : 0, dy = c >= 2 ? t->h : 0;
                v.push_back({gx + dx, gy + dy, static_cast<float>(t->x + dx) / kSide, static_cast<float>(t->y + dy) / kSide, r, g, b, a});
            }
            for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) ix.push_back(n + i);
        }
        flush(o, v, ix);
    }

    // The size of the line as draw() draws it.
    std::pair<float, float> measure(const pengvin_overlay_t* o, const std::string& s, float scale) {
        const Face f = face(o, scale);
        std::vector<Piece> pieces;
        return {layOut(o, s, scale, f, pieces), f.height};
    }

private:
    static constexpr int kSide = 512;
    static constexpr const char* kSample = "The quick brown fox jumps over the lazy dog";

    struct Face {
        int weight = 1, size = 0;  // into port/glyphs.h
        float em = 13, factor = 1, ascent = 11, height = 14;
    };
    struct Piece {
        const vhglyphs::Glyph* glyph;  // null: RUN, for PengVIn's own text call
        float pen;
        std::string run;
    };
    struct Slot {
        int x, y, w, h;
    };

    static pengvin_utf8_t utf8(const std::string& s) { return {reinterpret_cast<const uint8_t*>(s.data()), s.size()}; }
    static void hostText(const pengvin_overlay_t* o, float x, float y, const std::string& s, float scale, float r, float g,
                         float b, float a, int align) {
        o->text(o->ctx, x, y, utf8(s), scale, r, g, b, a, align);
    }

    static float ascii(uint32_t c, int weight) { return vhglyphs::kAscii[weight][(c >= 0x20 && c < 0x7F ? c : '?') - 0x20]; }

    // PengVIn's font at SCALE: Medium below 0.95, else SemiBold; its size in pixels from the width of a known line.
    Face face(const pengvin_overlay_t* o, float scale) {
        const std::pair<float, float> key{scale, o->height};
        if (auto it = faces_.find(key); it != faces_.end()) return it->second;
        if (faces_.size() > 256) faces_.clear();
        Face n;
        n.weight = scale < 0.95f ? 0 : 1;
        float w = 0, h = 0, units = 0;
        if (o->measure) o->measure(o->ctx, utf8(kSample), scale, &w, &h);
        for (const char* p = kSample; *p; p++) units += ascii(static_cast<uint8_t>(*p), n.weight);
        if (w > 0 && h > 0) {
            n.em = w / units;
            n.height = h;
        }
        n.size = n.em <= 13.65f ? 0 : n.em <= 20.15f ? 1 : 2;
        n.factor = n.em / static_cast<float>(vhglyphs::kSizes[n.size]);
        if (std::fabs(n.factor - 1.f) <= 0.02f) n.factor = 1.f;
        n.ascent = n.height - std::round(n.em * 6.f / 26.f);  // PengVIn's line is its capitals and the tail of a 'g'
        return faces_[key] = n;
    }

    float layOut(const pengvin_overlay_t* o, const std::string& s, float scale, const Face& f, std::vector<Piece>& out) {
        float pen = 0;
        for (size_t at = 0; at < s.size();) {
            const size_t from = at;
            const uint32_t c = next(s, at);
            const auto* g = find(c, f.weight, f.size);
            if (g) {
                out.push_back({g, pen, {}});
                pen += g->advance * f.em;
                continue;
            }
            if (out.empty() || out.back().glyph) out.push_back({nullptr, pen, {}});
            out.back().run.append(s, from, at - from);
            float w = ascii(c, f.weight) * f.em, h = 0;
            if (c >= 0x80 && o->measure) o->measure(o->ctx, utf8(s.substr(from, at - from)), scale, &w, &h);
            pen += w;
        }
        return std::round(pen);
    }

    bool ready(const pengvin_overlay_t* o) {
        if (o->size < offsetof(pengvin_overlay_t, draw_mesh) + sizeof(o->draw_mesh) || !o->canvas_create || !o->canvas_update ||
            !o->draw_mesh)
            return false;
        if (!canvas_) {
            canvas_ = o->canvas_create(o->ctx, kSide, kSide);
            clear();
        }
        return canvas_ != 0;
    }

    void clear() {
        pixels_.assign(static_cast<size_t>(kSide) * kSide * 4, 0);
        slots_.clear();
        x_ = y_ = row_ = 0;
        stale_ = true;
    }

    // G at FACTOR of its baked size, scaled as PengVIn scales its own letters.
    const Slot* slot(const vhglyphs::Glyph* g, float factor) {
        const auto key = std::make_pair(g, static_cast<int>(std::lround(factor * 1000)));
        if (auto it = slots_.find(key); it != slots_.end()) return &it->second;
        const int w = std::max(1, static_cast<int>(std::lround(g->w * factor)));
        const int h = std::max(1, static_cast<int>(std::lround(g->h * factor)));
        if (x_ + w + 1 > kSide) {
            x_ = 0;
            y_ += row_ + 1;
            row_ = 0;
        }
        if (w + 1 > kSide || y_ + h + 1 > kSide) return nullptr;
        const uint8_t* src = vhglyphs::kCoverage + g->at;
        const auto at = [&](int i, int n, int& low, int& high) {
            const float c = std::clamp((static_cast<float>(i) + 0.5f) / factor - 0.5f, 0.f, static_cast<float>(n - 1));
            low = static_cast<int>(c);
            high = std::min(low + 1, n - 1);
            return c - static_cast<float>(low);
        };
        for (int j = 0; j < h; j++) {
            int y0, y1;
            const float fy = at(j, g->h, y0, y1);
            for (int i = 0; i < w; i++) {
                int x0, x1;
                const float fx = at(i, g->w, x0, x1);
                const auto row = [&](int y) {
                    const float l = src[y * g->w + x0], r = src[y * g->w + x1];
                    return l + (r - l) * fx;
                };
                const float top = row(y0);
                uint8_t* p = &pixels_[(static_cast<size_t>(y_ + j) * kSide + static_cast<size_t>(x_ + i)) * 4];
                p[0] = p[1] = p[2] = 255;
                p[3] = static_cast<uint8_t>(std::lround(top + (row(y1) - top) * fy));
            }
        }
        const Slot made{x_, y_, w, h};
        x_ += w + 1;
        row_ = std::max(row_, h);
        stale_ = true;
        return &(slots_[key] = made);
    }

    void flush(const pengvin_overlay_t* o, std::vector<pengvin_mesh_vertex_t>& v, std::vector<uint32_t>& ix) {
        if (ix.empty()) return;
        if (stale_ && o->canvas_update(o->ctx, canvas_, pixels_.data(), pixels_.size(), kSide * 4)) stale_ = false;
        o->draw_mesh(o->ctx, canvas_, v.data(), v.size(), ix.data(), ix.size());
        v.clear();
        ix.clear();
    }

    std::map<std::pair<float, float>, Face> faces_;
    std::map<std::pair<const vhglyphs::Glyph*, int>, Slot> slots_;
    std::vector<uint8_t> pixels_;
    uint32_t canvas_ = 0;
    int x_ = 0, y_ = 0, row_ = 0;
    bool stale_ = true;
};

}  // namespace vhtext
