// Falcon 3.05 menu/War Room host interface (own code, no game code/assets).
//
// Implements the proven graphics-driver boundary for the War Room:
// the 24 slots the War Room actually calls (8,10,11,14,15,27,33,35,
// 36,37,38,39,46,48,53,54,61,64,65,68,69,71,72,75) plus the text
// boundary slots 22 (set colour), 24 (draw text, preset colour) and
// 49 (draw glyph, strong).  Slot number = driver entry number, proven
// by the driver49 dynamic trace.  Any other slot returns false so the
// lifted code fails honestly instead of pretending success.
//
// Page model: Mode X style indexed pages held as chunky pixels.
// Page A and page B are 320x200; slot 75 installs an external page B
// (height 400 in the trace).  The draw page is A, B or external;
// slot 11 flips A/B (display page) or copies B->A when AX=0xFFFF.
// Planar images (slots 8/35, mouse background save/restore) use the
// [width,height] + 4 planes layout: plane p holds columns x%4==p.
//
// Text boundary: slots 10/24 hand the original English string, x, y,
// colour and font descriptor (ES:BP) to the host as a TextEvent.
// The host language pack translates at this layer (Traditional
// Chinese in the modern UI); HUD/cockpit/proper nouns never cross
// this boundary and stay original English.  Glyph rasterisation is
// the presentation layer's job, so this header records text events
// and does not claim text pixels.  Slot 49 returns the advance from
// the host callback (default 8) and records a glyph event.
//
// Stream blits (64/65 + 68/69): slot 64 resets the stream row to
// DI, slot 65 also sets the transparent colour; 68/69 write CX
// linear pixels from DS:SI.  Driver-body proof (2026-12-18): the
// body keeps a planar byte offset plus rotating plane mask and
// increments the offset every four pixels; there is no row-wrap
// branch in 68/69.  After 64/65 (x=0, plane 0) that linear planar
// progression is exactly chunky linear index +1 per pixel, so the
// host x-wrap at page width is proven for that sequence, not an
// assumption.  Slot 61 (map mask all) ends a stream.
//
// Slot 46 transition: driver body dispatches an effect table and
// copies rows from the source page to page A in pattern order in
// one call, with no vsync/delay in the body.  Landing on the final
// frame is final-state proven; intermediate effect timing remains
// presentation-layer work and is not claimed here.
//
// Slot 49 glyph: driver body rasterises the glyph from the font
// descriptor at ES:BP and returns AX = advance byte: descriptor
// byte BP+6 when nonzero, else the glyph record's first byte.
// The host now reads that same advance; glyph pixels remain the
// presentation layer's job (original glyphs, integer scaled).
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "lift_runtime.h"
#include "falcon_driver49_iface.h"

namespace falcon_menu {

// Falcon DOS main-menu structure (Chang, 2026-12-18): six entries.
// The first is Scramble!, the dogfight quick entry that goes
// straight into the dogfight flow without choosing a generation
// first; the five aircraft follow.  The five aircraft are not the
// whole main menu.
enum class MainMenuEntry {
    Scramble = 0,      // dogfight quick entry, no generation choice
    F16A87 = 1,        // F-16A '87
    F16AAT = 2,        // F-16A A.T.
    F16ABlock15 = 3,   // F-16A Block 15
    FA18Hornet = 4,    // F/A-18 Hornet
    MiG29Fulcrum = 5,  // MiG-29 Fulcrum
};
inline constexpr const char* kMainMenuLabels[] = {
    "Scramble!", "F-16A \u201987", "F-16A A.T.", "F-16A Block 15",
    "F/A-18 Hornet", "MiG-29 Fulcrum",
};
inline constexpr int kMainMenuCount = 6;

// F1 輔助 status: file completeness and engine readiness are
// separate lights.  Green file light only means the player's
// folder was recognised and gathered; green engine light is what
// means playable.  Never merge the two into one claim.
enum class AuxLight { Green, Yellow, Red };
struct AuxStatus {
    AuxLight file = AuxLight::Red;    // gathered files complete?
    AuxLight engine = AuxLight::Yellow;  // native engine playable?
    const char* file_text = "缺必要檔案";
    const char* engine_text = "原生引擎開發中";
    bool playable() const {
        return file == AuxLight::Green && engine == AuxLight::Green;
    }
};
inline AuxStatus aux_status(bool files_complete, bool optional_missing,
                            bool engine_ready) {
    AuxStatus a;
    a.file = files_complete ? (optional_missing ? AuxLight::Yellow
                                                : AuxLight::Green)
                            : AuxLight::Red;
    a.file_text = files_complete
        ? (optional_missing ? "缺可選支援檔" : "檔案齊全")
        : "缺必要檔案";
    a.engine = engine_ready ? AuxLight::Green : AuxLight::Yellow;
    a.engine_text = engine_ready ? "引擎可玩" : "原生引擎開發中";
    return a;
}

struct TextEvent {
    int slot;                 // 10, 24 or 49
    int x, y;
    uint8_t color;
    std::string original;     // original English, untranslated
    std::string shown;        // after host language pack
    uint16_t font_seg, font_off;
};

struct Page {
    int width = 320, height = 200;
    std::vector<uint8_t> px = std::vector<uint8_t>(320 * 200, 0);
    void resize(int w, int h) {
        width = w; height = h;
        px.assign((size_t)w * h, 0);
    }
    void clear(uint8_t c = 0) { std::fill(px.begin(), px.end(), c); }
    void put(int x, int y, uint8_t c) {
        if (x >= 0 && x < width && y >= 0 && y < height)
            px[(size_t)y * width + x] = c;
    }
    uint8_t get(int x, int y) const {
        if (x < 0 || x >= width || y < 0 || y >= height) return 0;
        return px[(size_t)y * width + x];
    }
};

struct DriverHost : falcon_driver49::Host {
    Page page_a, page_b, external;
    int draw_page = 0;        // 0=A 1=B 2=external
    int display_page = 0;     // 0=A 1=B
    int saved_draw_page = 0;  // slots 71/72
    uint16_t external_seg = 0;
    uint8_t palette[256][3] = {};
    uint8_t image_palette[768] = {};   // slot 48 buffer
    bool image_palette_valid = false;
    int embedded_palette_calls = 0;  // slot 42 record-only
    int horizon_span_calls = 0;
    int stream_begin_calls = 0;
    int text_mode_calls = 0;      // slot 26 set_text_mode
    int horizon_span_y = 0;
    uint8_t text_color = 0;            // slot 22
    uint8_t blit1bpp_color = 0;        // slots 16/20/21
    uint8_t line_color = 0;            // slot 17
    uint8_t line_triangle_flag = 0;    // slot 30
    uint8_t dash_on = 6, dash_off = 3; // slots 56/57
    uint8_t stream_transparent = 0;    // slot 65
    int stream_x = 0, stream_y = 0;    // slots 62/64/65/66/68/69
    int stream_origin_x = 0, stream_width = 0;  // slot 62 bx/bp
    int stream_chunky_calls = 0;       // slot 66
    int blit40_calls = 0;              // slot 40
    int blit41_calls = 0;              // slot 41 scaled 1bpp
    uint8_t plane_mask = 0x0F;         // slot 61
    // slots 36/37 saved VGA state (GC5, GC4, map mask)
    uint8_t saved_gc5 = 0, saved_gc4 = 0, saved_mask = 0x0F;
    uint8_t gc5 = 0, gc4 = 0;
    int flips = 0, transitions = 0;
    // State readback for interaction calibration (own records):
    // last cursor background-save / cursor draw position and the
    // blit rectangles the menu actually drew, in call order.
    int cursor_x = -1, cursor_y = -1, cursor_saves = 0, cursor_draws = 0;
    struct BlitRect { int slot, x, y, w, h; };
    std::vector<BlitRect> blits;
    std::vector<int> call_sequence;    // driver slots in call order
    std::vector<TextEvent> text_events;
    // Host language pack: original English -> shown text.  Default
    // identity (original mode).  Modern UI installs Traditional
    // Chinese here; missing entries must fall back to the original.
    std::function<std::string(const std::string&)> translate;
    // Slot 49 glyph advance in pixels (presentation layer metrics).
    std::function<int(uint8_t)> glyph_advance;

    Page& draw() {
        return draw_page == 0 ? page_a
             : draw_page == 1 ? page_b : external;
    }
    const Page& shown_page() const {
        return display_page == 0 ? page_a : page_b;
    }

    bool dispatch(const falcon_driver49::DriverCall& call) override {
        // Register-level entry point kept for the driver49 contract;
        // the menu runtime calls dispatch_regs with live CPU/memory.
        (void)call;
        return false;
    }

    // Live dispatch from lifted code.  Returns false for slots this
    // host does not implement (honest failure, never fake done).
    bool dispatch_regs(int slot, Cpu& c, Mem& m, std::string& err) {
        call_sequence.push_back(slot);
        switch (slot) {
        case 0:  // init_mode_x (proven, ax=0): reset pages/state
            page_a.clear(0); page_b.clear(0);
            draw_page = 0; display_page = 0;
            transitions++;
            return true;
        case 1: {  // fill_rect ax=x0 bx=x1 di=y0 bp=y1 cl=color
            for (int y = (int16_t)c.di; y <= (int16_t)c.bp; y++)
                for (int x = (int16_t)c.ax; x <= (int16_t)c.bx; x++)
                    draw().put(x, y, c.cl);
            return true;
        }
        case 2: {  // vline_solid bx=x di=y0 cx=y1 al=color
            for (int y = (int16_t)c.di; y <= (int16_t)c.cx; y++)
                draw().put((int16_t)c.bx, y, c.al);
            return true;
        }
        case 4: {  // hline_solid bx=x0 cx=x1 di=y al=color
            for (int x = (int16_t)c.bx; x <= (int16_t)c.cx; x++)
                draw().put(x, (int16_t)c.di, c.al);
            return true;
        }
        case 7:  // plot bx=x di=y al=color
            draw().put((int16_t)c.bx, (int16_t)c.di, c.al);
            return true;
        case 28:  // clear_draw_page al=color (strong)
            draw().clear(c.al);
            return true;
        case 8: {  // put_planar_image bx=x di=y ds:si=[w,h]+4 planes
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            uint16_t si = c.si;
            int w = m.r2(c.ds, si), h = m.r2(c.ds, (uint16_t)(si + 2));
            uint16_t p = (uint16_t)(si + 4);
            int plane_w = (w + 3) / 4;
            for (int plane = 0; plane < 4; plane++)
                for (int row = 0; row < h; row++)
                    for (int col = 0; col < plane_w; col++) {
                        int px = plane + col * 4;
                        if (px >= w) continue;
                        draw().put(x + px, y + row,
                                   m.r1(c.ds, (uint16_t)(p + plane * plane_w * h
                                                         + row * plane_w + col)));
                    }
            return true;
        }
        case 10:  // draw_text al=color bx=x di=y ds:si=str es:bp=font
            return text_event(slot, c, m, c.al);
        case 24:  // draw_text_preset, colour from slot 22
            return text_event(slot, c, m, text_color);
        case 22:  // set_text_color al=color
            text_color = c.al;
            return true;
        case 23:  // set_map_mask_all (driver49 trace, proven):
                  // VGA sequencer map mask := 0x0f
            plane_mask = 0x0F;
            return true;
        case 49: {  // draw_glyph al=char ah=color bx=x di=y es:bp=font
            TextEvent ev;
            ev.slot = slot; ev.x = (int16_t)c.bx; ev.y = (int16_t)c.di;
            ev.color = c.ah;
            ev.original = std::string(1, (char)c.al);
            ev.shown = ev.original;  // glyphs are not translated
            ev.font_seg = c.es; ev.font_off = c.bp;
            text_events.push_back(ev);
            if (glyph_advance) {
                c.ax = (uint16_t)glyph_advance(c.al);
            } else {
                // Driver-body advance: descriptor byte BP+6, else
                // first byte of the glyph record at
                // BP+7 + (char - first_char) * stride, where
                // first_char = word BP+2, stride = word BP+4.
                uint8_t adv = m.r1(c.es, (uint16_t)(c.bp + 6));
                if (!adv) {
                    uint16_t first = m.r2(c.es, (uint16_t)(c.bp + 2));
                    uint16_t stride = m.r2(c.es, (uint16_t)(c.bp + 4));
                    uint32_t at = (uint32_t)c.bp + 7 +
                        (uint32_t)(uint8_t)(c.al - (uint8_t)first) * stride;
                    adv = m.r1(c.es, (uint16_t)at);
                }
                c.ax = adv;
            }
            return true;
        }
        case 11:  // flip_or_copy_page
            if (c.ax == 0xFFFF) {
                page_a.px = page_b.px;
            } else {
                display_page ^= 1;
                flips++;
            }
            return true;
        case 14: draw_page = 1; return true;   // select page B
        case 15: draw_page = 0; return true;   // select page A
        case 27: {  // blit_chunky_opaque bx=x di=y ds:si=[w,h]+pixels
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            uint16_t si = c.si;
            int w = m.r2(c.ds, si), h = m.r2(c.ds, (uint16_t)(si + 2));
            blits.push_back({slot, x, y, w, h});
            uint16_t p = (uint16_t)(si + 4);
            for (int row = 0; row < h; row++)
                for (int col = 0; col < w; col++)
                    draw().put(x + col, y + row,
                               m.r1(c.ds, (uint16_t)(p + row * w + col)));
            return true;
        }
        case 40: {  // blit_chunky_opaque_regs bx=x di=y bp=width
                    // cx=height ds:si=pixels (no [w,h] header).
                    // Driver-body proof (Instant29): slot40 entry
                    // 0x1da5 is a lazy-binding stub that patches the
                    // call site to lcall 0x1e81; slot27 entry 0x1e78
                    // loads bp=[si] width, cx=[si+2] height and
                    // falls into the same 0x1e81 body.  The body
                    // writes bp chunky source bytes per row for cx
                    // rows, cycling the VGA plane mask from x&3 and
                    // advancing the planar offset after plane 3 --
                    // exactly chunky row-major pixels at (bx,di),
                    // the same pixel contract as slot 27 without
                    // the header.  Source rows are contiguous
                    // (no row padding in the body).
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            int w = c.bp, h = c.cx;
            blits.push_back({slot, x, y, w, h});
            blit40_calls++;
            for (int row = 0; row < h; row++)
                for (int col = 0; col < w; col++)
                    draw().put(x + col, y + row,
                               m.r1(c.ds, (uint16_t)(c.si + row * w + col)));
            return true;
        }
        case 33: {  // blit_chunky_transparent_clipped
            // al=transparent bx=x di=y bp=width cx=height
            // dx=src_row_skip ds:si=pixels
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            int w = c.bp, h = c.cx;
            blits.push_back({slot, x, y, w, h});
            cursor_x = x; cursor_y = y; cursor_draws++;
            uint16_t p = c.si;
            for (int row = 0; row < h; row++) {
                for (int col = 0; col < w; col++) {
                    uint8_t v = m.r1(c.ds, (uint16_t)(p + col));
                    if (v != c.al) draw().put(x + col, y + row, v);
                }
                p = (uint16_t)(p + w + c.dx);
            }
            return true;
        }
        case 35: {  // get_planar_rect cx=x si=y bp=width bx=height
                    // ds:di=buffer (mouse background save, pair of 8)
            int x = (int16_t)c.cx, y = (int16_t)c.si;
            int w = c.bp, h = c.bx;
            blits.push_back({slot, x, y, w, h});
            cursor_x = x; cursor_y = y; cursor_saves++;
            uint16_t di = c.di;
            m.w2(c.ds, di, (uint16_t)w);
            m.w2(c.ds, (uint16_t)(di + 2), (uint16_t)h);
            uint16_t p = (uint16_t)(di + 4);
            int plane_w = (w + 3) / 4;
            for (int plane = 0; plane < 4; plane++)
                for (int row = 0; row < h; row++)
                    for (int col = 0; col < plane_w; col++) {
                        int px = plane + col * 4;
                        uint8_t v = px < w ? draw().get(x + px, y + row) : 0;
                        m.w1(c.ds, (uint16_t)(p + plane * plane_w * h
                                               + row * plane_w + col), v);
                    }
            return true;
        }
        case 36:  // save_vga_state
            saved_gc5 = gc5; saved_gc4 = gc4; saved_mask = plane_mask;
            return true;
        case 37:  // restore_vga_state
            gc5 = saved_gc5; gc4 = saved_gc4; plane_mask = saved_mask;
            return true;
        case 38:  // init_video_pages; ax=0 clears and resets A/B
            page_a.resize(320, 200);
            page_b.resize(320, 200);
            draw_page = 0; display_page = 0; saved_draw_page = 0;
            stream_x = stream_y = 0;
            if (c.ax == 0) { page_a.clear(); page_b.clear(); }
            return true;
        case 29: {  // copy_rows_page_b_to_a di=start_row bx=end_row
                    // (mirror of slot 39; same register contract)
            int y0 = (int16_t)c.di, y1 = (int16_t)c.bx;
            for (int y = y0; y <= y1; y++)
                for (int x = 0; x < 320; x++)
                    page_a.put(x, y, page_b.get(x, y));
            return true;
        }
        case 39: {  // copy_rows_page_a_to_b di=start_row bx=end_row
            int y0 = (int16_t)c.di, y1 = (int16_t)c.bx;
            for (int y = y0; y <= y1; y++)
                for (int x = 0; x < 320; x++)
                    page_b.put(x, y, page_a.get(x, y));
            return true;
        }
        case 32: {  // copy_page_rows si=src_row di=dst_row
                    // bx=dst_end_row ax=src_page dx=dst_page
                    // (wrapper resident 0x66BB; call sites sec29
                    // 0x1D839/0x1D851/0x1D86D, sec54 0x10B6/0x10CE,
                    // sec64 0x24F1).  Page 0=A, 1=B, -1=current
                    // draw page.  Rows di..bx inclusive, clipped.
            auto page_of = [&](int16_t v) -> Page* {
                if (v == 0) return &page_a;
                if (v == 1) return &page_b;
                if (v == -1) return &draw();
                return nullptr;
            };
            Page* src = page_of((int16_t)c.ax);
            Page* dst = page_of((int16_t)c.dx);
            if (!src || !dst) {
                err = "driver slot 32 unknown page selector";
                return false;
            }
            if (src != dst)
                for (int y = (int16_t)c.di; y <= (int16_t)c.bx; y++)
                    for (int x = 0; x < 320; x++)
                        dst->put(x, y, src->get(
                            x, (int16_t)c.si + (y - (int16_t)c.di)));
            return true;
        }
        case 34: {  // copy_rect_between_pages (driver49 trace,
                    // proven): al=src index ah=dst index si=src_y
                    // cx=src_x di=dst_y dx=dst_x bp=width
                    // bx=height.  Page index 0=A, 1=B, 2=external
                    // (same convention as slot 46 src index).
            // Instant42: flight frame calls with al=0xff
            // (ax=0x00ff, wrapper arg [bp+18]=-1); -1 is the
            // current draw page, same convention as slot 32.
            auto page_of = [&](uint8_t v) -> Page* {
                if (v == 0) return &page_a;
                if (v == 1) return &page_b;
                if (v == 2) return &external;
                if (v == 0xff) return &draw();
                return nullptr;
            };
            Page* src = page_of(c.al);
            Page* dst = page_of(c.ah);
            if (!src || !dst) {
                err = "driver slot 34 unknown page index";
                return false;
            }
            int sx = (int16_t)c.cx, sy = (int16_t)c.si;
            int dx = (int16_t)c.dx, dy = (int16_t)c.di;
            int w = (int16_t)c.bp, h = (int16_t)c.bx;
            std::vector<uint8_t> tmp;
            if (w > 0 && h > 0) {
                tmp.resize((size_t)w * h);
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++)
                        tmp[(size_t)y * w + x] = src->get(sx + x, sy + y);
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++)
                        dst->put(dx + x, dy + y, tmp[(size_t)y * w + x]);
            }
            blits.push_back({slot, dx, dy, w, h});
            return true;
        }
        case 46: {  // page_transition_effect si=src page index
                    // bx=effect 0..9, dst page A.  The host records
                    // the transition and lands on the final frame;
                    // intermediate effect frames are presentation.
            const Page& src = (c.si == 0) ? page_a : page_b;
            if (&src != &page_a) page_a.px = src.px;
            transitions++;
            return true;
        }
        case 41: {  // blit_1bpp_scaled bx=x di=y bp=width_bits
                    // cx=height dx=scale ds:si=bits, colour preset
                    // by slots 16/20 (driver49 trace-proven
                    // contract; Instant31 first flight-frame call
                    // bx=136 di=30 cx=41 dx=0).  Scale semantics
                    // are not yet pixel-proven, so the host draws
                    // the unscaled 1bpp core (slot 21 contract)
                    // and records the call; scaled pixels are
                    // presentation-layer work, not claimed here.
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            int w = c.bp, h = c.cx;
            blits.push_back({slot, x, y, w, h});
            blit41_calls++;
            int row_bytes = (w + 7) / 8;
            for (int row = 0; row < h; row++)
                for (int col = 0; col < w; col++) {
                    uint8_t bits = m.r1(c.ds, (uint16_t)(
                        c.si + row * row_bytes + col / 8));
                    if (bits & (0x80 >> (col & 7)))
                        draw().put(x + col, y + row, blit1bpp_color);
                }
            return true;
        }
        case 42:  // set_embedded_palette: presentation-layer palette
                  // state.  Recorded only; the parameter contract
                  // is not yet proven and palette pixels are not
                  // claimed.  Logic does not read it back here.
            embedded_palette_calls++;
            return true;
        case 48:  // copy_768_to_driver_buffer ds:si, returns si+=768
            for (int i = 0; i < 768; i++)
                image_palette[i] = m.r1(c.ds, (uint16_t)(c.si + i));
            image_palette_valid = true;
            c.si = (uint16_t)(c.si + 768);
            return true;
        case 53: {  // set_palette ds:si=rgb bx=start cx=count
            for (int i = 0; i < c.cx && c.bx + i < 256; i++)
                for (int k = 0; k < 3; k++)
                    palette[c.bx + i][k] =
                        m.r1(c.ds, (uint16_t)(c.si + i * 3 + k));
            return true;
        }
        case 54: {  // get_palette es:di=buffer bx=start cx=count;
                    // zeroes the entry after the range (body-proven)
            for (int i = 0; i < c.cx && c.bx + i < 256; i++)
                for (int k = 0; k < 3; k++)
                    m.w1(c.es, (uint16_t)(c.di + i * 3 + k),
                         palette[c.bx + i][k]);
            if (c.bx + c.cx < 256)
                for (int k = 0; k < 3; k++)
                    m.w1(c.es, (uint16_t)(c.di + c.cx * 3 + k), 0);
            return true;
        }
        case 16: {  // blit_1bpp al=color bx=x di=y ds:si=[w_bits,h]+bits
                    // (driver49 trace-proven; MSB-first bits)
            blit1bpp_color = c.al;
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            int w = m.r2(c.ds, c.si), h = m.r2(c.ds, (uint16_t)(c.si + 2));
            blits.push_back({slot, x, y, w, h});
            int row_bytes = (w + 7) / 8;
            for (int row = 0; row < h; row++)
                for (int col = 0; col < w; col++) {
                    uint8_t bits = m.r1(c.ds, (uint16_t)(
                        c.si + 4 + row * row_bytes + col / 8));
                    if (bits & (0x80 >> (col & 7)))
                        draw().put(x + col, y + row, blit1bpp_color);
                }
            return true;
        }
        case 20:  // set_1bpp_color al=color
            blit1bpp_color = c.al;
            return true;
        case 21: {  // blit_1bpp_core bx=x di=y bp=width_bits
                    // cx=height ds:si=bits, colour preset by 16/20
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            int w = c.bp, h = c.cx;
            blits.push_back({slot, x, y, w, h});
            int row_bytes = (w + 7) / 8;
            for (int row = 0; row < h; row++)
                for (int col = 0; col < w; col++) {
                    uint8_t bits = m.r1(c.ds, (uint16_t)(
                        c.si + row * row_bytes + col / 8));
                    if (bits & (0x80 >> (col & 7)))
                        draw().put(x + col, y + row, blit1bpp_color);
                }
            return true;
        }
        case 25: {  // blit_chunky_transparent al=transparent bx=x
                    // di=y ds:si=[w,h]+pixels (slot 33 without clip
                    // parameters; same pixel contract)
            int x = (int16_t)c.bx, y = (int16_t)c.di;
            int w = m.r2(c.ds, c.si), h = m.r2(c.ds, (uint16_t)(c.si + 2));
            blits.push_back({slot, x, y, w, h});
            for (int row = 0; row < h; row++)
                for (int col = 0; col < w; col++) {
                    uint8_t v = m.r1(c.ds, (uint16_t)(
                        c.si + 4 + row * w + col));
                    if (v != c.al) draw().put(x + col, y + row, v);
                }
            return true;
        }
        case 17:  // set_line_triangle_color al=color
            line_color = c.al;
            return true;
        case 30:  // line/triangle select flag for slots 9/19
                  // (driver49 trace: slot30 flag selects; exact
                  // flag values are presentation-layer detail)
            line_triangle_flag = c.al;
            return true;
        case 9:   // draw_line_or_triangle al=color ds:si=points
        case 19:  // preset-colour variant of slot 9
        case 18: {  // draw_dashed_line_preset ds:si=x1,y1,x2,y2
                    // Points are int16 x,y pairs.  Host draws the
                    // segment(s) with Bresenham; triangle fill and
                    // dash exactness are presentation-layer work,
                    // not claimed pixel-exact here.
            uint8_t color = (slot == 9) ? c.al : line_color;
            if (slot == 9) line_color = c.al;
            auto pt = [&](int i, int& x, int& y) {
                x = (int16_t)m.r2(c.ds, (uint16_t)(c.si + i * 4));
                y = (int16_t)m.r2(c.ds, (uint16_t)(c.si + i * 4 + 2));
            };
            int npts = (slot == 18) ? 2 : 3;
            int xs[3], ys[3];
            for (int i = 0; i < npts; i++) pt(i, xs[i], ys[i]);
            auto seg = [&](int x0, int y0, int x1, int y1) {
                int dx = abs(x1 - x0), dy = -abs(y1 - y0);
                int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
                int e = dx + dy, guard = 0;
                for (;;) {
                    draw().put(x0, y0, color);
                    if ((x0 == x1 && y0 == y1) || ++guard > 4096) break;
                    int e2 = 2 * e;
                    if (e2 >= dy) { e += dy; x0 += sx; }
                    if (e2 <= dx) { e += dx; y0 += sy; }
                }
            };
            seg(xs[0], ys[0], xs[1], ys[1]);
            if (npts == 3) {
                seg(xs[1], ys[1], xs[2], ys[2]);
                seg(xs[2], ys[2], xs[0], ys[0]);
            }
            blits.push_back({slot, xs[0], ys[0], xs[1] - xs[0],
                             ys[1] - ys[0]});
            return true;
        }
        case 12: {  // fill_spans ah=color cl=pattern bx=y0
                    // bp=rows ds:si=span pairs (x0,x1 per row;
                    // polygon/horizon span core, trace-proven).
                    // Pattern byte recorded; solid fill drawn.
            int y0 = (int16_t)c.bx, rows = (int16_t)c.bp;
            for (int r = 0; r < rows && r < 400; r++) {
                int x0 = (int16_t)m.r2(c.ds, (uint16_t)(c.si + r * 4));
                int x1 = (int16_t)m.r2(c.ds, (uint16_t)(c.si + r * 4 + 2));
                if (x1 < x0) std::swap(x0, x1);
                for (int x = x0; x <= x1 && x < x0 + 640; x++)
                    draw().put(x, y0 + r, c.ah);
            }
            blits.push_back({slot, 0, y0, 320, rows});
            return true;
        }
        case 31:  // select_draw_page_index bx=0/1/2 (A/B/external)
            if (c.bx > 2) {
                err = "driver slot 31 unknown page index";
                return false;
            }
            draw_page = c.bx;
            return true;
        case 56:  // set_dash_pattern al=on ah=off
            dash_on = c.al; dash_off = c.ah;
            return true;
        case 57:  // reset_dash_pattern (6,3)
            dash_on = 6; dash_off = 3;
            return true;
        case 26:  // set_text_mode: driver body is mov ax,3 /
                  // int 10h / lret (VGRAPH entry 26 at 0x1AA9,
                  // body-proven).  The game calls it on the
                  // fatal-error exit path to restore DOS text
                  // mode; parameters are not a draw contract.
            text_mode_calls++;
            return true;
        case 73:  // begin_horizon_spans di=y (trace-proven entry;
                  // span-list pixel format is presentation work,
                  // recorded only, pixels not claimed)
            horizon_span_y = (int16_t)c.di;
            horizon_span_calls++;
            static int span108_begin = 0; span108_begin++;
            if (getenv("FALCON_SPAN108") && span108_begin <= 6)
                fprintf(stderr, "SPAN108 begin y=%d ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x ds=%04x es=%04x\n",
                        horizon_span_y, c.ax, c.bx, c.cx, c.dx,
                        c.si, c.di, c.ds, c.es);
            return true;
        case 74:  // draw_horizon_spans ds:si=span list, record-only
            horizon_span_calls++;
            static int span108_draw = 0; span108_draw++;
            if (getenv("FALCON_SPAN108") && span108_draw <= 80) {
                fprintf(stderr, "SPAN108 draw y=%d ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x ds=%04x es=%04x words=",
                        horizon_span_y, c.ax, c.bx, c.cx, c.dx,
                        c.si, c.di, c.ds, c.es);
                for (int i = 0; i < 24; i++)
                    fprintf(stderr, "%04x ", m.r2(c.ds, (uint16_t)(c.si + 2*i)));
                fprintf(stderr, "\n");
            }
            return true;
        case 62:  // begin_stream_chunky bx=x di=y bp=width
                  // (driver49 trace-proven; followed by slot66).
            stream_origin_x = stream_x = (int16_t)c.bx;
            stream_y = (int16_t)c.di;
            stream_width = c.bp;
            stream_begin_calls++;
            return true;
        case 66:  // stream_chunky_opaque cx=pixels ds:si=pixels
                  // (driver49 trace-proven, 3/0/3 calls).  Writes
                  // chunky pixels from the slot62 origin, wrapping
                  // to the next row after bp pixels.
            stream_chunky_calls++;
            return stream_chunky(c, m);
        case 61:  // set_map_mask_all, ends streamed image
            plane_mask = 0x0F;
            return true;
        case 64:  // reset_stream_row di=y
            stream_y = (int16_t)c.di; stream_x = 0;
            return true;
        case 65:  // set_stream_transparent_reset_row al=transparent di=y
            stream_transparent = c.al;
            stream_y = (int16_t)c.di; stream_x = 0;
            return true;
        case 68:  // stream_linear_opaque cx=pixels ds:si=pixels
            return stream(c, m, false);
        case 69:  // stream_linear_transparent
            return stream(c, m, true);
        case 71:  // save_draw_page
            saved_draw_page = draw_page;
            return true;
        case 72:  // restore_draw_page
            draw_page = saved_draw_page;
            return true;
        case 75:  // set_external_page_b ax=segment; height=400
            external_seg = c.ax;
            external.resize(320, 400);
            draw_page = 2;
            return true;
        default:
            // Instant2 probe: FALCON_DRIVER_RECORD_ONLY="26,.." 
            // records an unimplemented slot and returns, so the
            // road past it can be mapped.  This does not claim
            // the slot's semantics or pixels; default is the
            // honest failure below.
            if (const char* e = getenv("FALCON_DRIVER_RECORD_ONLY")) {
                std::string list = e;
                std::string want = std::to_string(slot);
                size_t p = 0;
                while (p < list.size()) {
                    size_t q = list.find(',', p);
                    if (list.substr(p, q - p) == want)
                        return true;
                    if (q == std::string::npos) break;
                    p = q + 1;
                }
            }
            err = "driver slot " + std::to_string(slot) +
                  " not implemented by menu host";
            return false;
        }
    }

    bool text_event(int slot, Cpu& c, Mem& m, uint8_t color) {
        TextEvent ev;
        ev.slot = slot; ev.x = (int16_t)c.bx; ev.y = (int16_t)c.di;
        ev.color = color;
        ev.original = m.cstr(c.ds, c.si, 256);
        ev.shown = translate ? translate(ev.original) : ev.original;
        ev.font_seg = c.es; ev.font_off = c.bp;
        text_events.push_back(ev);
        return true;
    }

    bool stream_chunky(Cpu& c, Mem& m) {
        Page& pg = draw();
        int w = stream_width > 0 ? stream_width : pg.width;
        for (int i = 0; i < c.cx; i++) {
            pg.put(stream_x, stream_y,
                   m.r1(c.ds, (uint16_t)(c.si + i)));
            if (++stream_x >= stream_origin_x + w) {
                stream_x = stream_origin_x;
                stream_y++;
            }
        }
        return true;
    }

    bool stream(Cpu& c, Mem& m, bool transparent) {
        Page& pg = draw();
        for (int i = 0; i < c.cx; i++) {
            uint8_t v = m.r1(c.ds, (uint16_t)(c.si + i));
            if (!transparent || v != stream_transparent)
                pg.put(stream_x, stream_y, v);
            if (++stream_x >= pg.width) {
                stream_x = 0;
                stream_y++;
            }
        }
        return true;
    }
};

// Esc key latch (host input layer).  Proven problem: a single
// scripted Esc in CONFIG was swallowed except at one host-timing
// phase (tick 1300), while repeating Esc every 10 ticks left
// CONFIG but the extra repeats then triggered the War Room
// left-icon (sec12) path.  The latch re-delivers the Esc make
// code every kInterval ticks until the screen visibly changes
// (a section load or a new text event after the press: CONFIG
// exit loads sec3/29/2 and redraws text, roster Esc redraws
// text, War Room Esc loads sec5/12), then stops and the caller
// delivers one break code.  It also expires after kWindow ticks
// so a screen that ignores Esc is not spammed forever.  Only Esc
// (scan 0x01) is latched; other keys keep single delivery.
struct EscLatch {
    static constexpr uint32_t kInterval = 10;
    static constexpr uint32_t kWindow = 1500;
    bool armed = false;
    uint32_t start_tick = 0, next_tick = 0;
    size_t base_loads = 0, base_text = 0;
    int repeats = 0;
    bool consumed = false;   // stopped because the screen changed
    bool expired = false;    // stopped because the window ran out
    void arm(uint32_t tick, size_t loads, size_t text) {
        armed = true; consumed = false; expired = false;
        start_tick = tick; next_tick = tick + kInterval;
        base_loads = loads; base_text = text; repeats = 0;
    }
    // Call once per host tick advance.  Returns true when a repeat
    // make code should be delivered now.  Sets consumed/expired
    // and disarms when the press has clearly taken effect or the
    // window ran out; the caller then sends the break code once.
    bool service(uint32_t tick, size_t loads, size_t text) {
        if (!armed) return false;
        if (loads != base_loads || text != base_text) {
            armed = false; consumed = true; return false;
        }
        if (tick - start_tick >= kWindow) {
            armed = false; expired = true; return false;
        }
        if (tick >= next_tick) {
            next_tick = tick + kInterval;
            repeats++;
            return true;
        }
        return false;
    }
    bool just_stopped() const { return consumed || expired; }
};

// Input/timer boundary for the menu: INT 33h mouse, INT 16h
// keyboard queue, INT 1Ah timer.  The host supplies current
// mouse/key state; nothing is invented.
//
// Mouse coordinate contract (proven from the resident mouse
// library, res_0): the game registers an INT 33h event handler
// (AX=000Ch, mask 007Fh) and the handler halves CX before storing
// it, so INT 33h X units are twice the 320-wide game X and Y is
// the game Y directly.  This host stores game coordinates and
// converts at the INT 33h boundary (AX=3 returns CX=2*x, DX=y;
// AX=4 accepts the same units).  Button bits: 1=left, 2=right,
// 4=middle (the game's button query masks 7).
//
// Event delivery: when the host script moves the mouse or changes
// buttons, pending_event_mask accumulates the standard INT 33h
// event bits (1=move, 2=left down, 4=left up, 8=right down,
// 16=right up, 32=middle down, 64=middle up).  The menu runtime
// then far-calls the registered handler exactly where a real
// mouse driver would, so the game's own handler updates its
// mouse state variables.  Polling entries (AX=3) keep working for
// code that polls instead.
struct InputHost {
    int mouse_x = 160, mouse_y = 100, mouse_buttons = 0;  // game coords
    bool mouse_present = true;
    int mouse_min_x = 0, mouse_max_x = 319;
    int mouse_min_y = 0, mouse_max_y = 199;
    int mickey_x = 8, mickey_y = 16;      // AX=000Fh ratio record
    int motion_x = 0, motion_y = 0;       // AX=000Bh accumulators
    int press_count[3] = {0, 0, 0};       // AX=0005h
    int release_count[3] = {0, 0, 0};     // AX=0006h
    int press_x[3] = {0, 0, 0}, press_y[3] = {0, 0, 0};
    int release_x[3] = {0, 0, 0}, release_y[3] = {0, 0, 0};
    uint16_t handler_seg = 0, handler_off = 0, handler_mask = 0;
    int pending_event_mask = 0;
    int handler_calls = 0;
    uint32_t timer_ticks = 0;      // INT 1Ah AH=00 CX:DX
    uint32_t timer_step = 1;       // ticks advanced per timer poll
    int mouse_polls = 0, key_polls = 0;
    int int33_calls = 0;
    int key_queue[64] = {};
    int key_head = 0, key_tail = 0;

    void push_key(int code) {
        key_queue[key_tail++ & 63] = code;
    }
    // Host-side mouse change (script / real device): updates state,
    // accumulates the event mask a mouse driver would report, and
    // returns the mask bits this change produced.
    int host_mouse(int x, int y, int buttons) {
        int ev = 0;
        if (x != mouse_x || y != mouse_y) {
            ev |= 1;
            motion_x += (x - mouse_x) * 2;
            motion_y += y - mouse_y;
            mouse_x = x; mouse_y = y;
        }
        int changed = buttons ^ mouse_buttons;
        for (int b = 0; b < 3; b++) {
            if (!(changed & (1 << b))) continue;
            if (buttons & (1 << b)) {
                ev |= 2 << (b * 2);
                press_count[b]++;
                press_x[b] = mouse_x; press_y[b] = mouse_y;
            } else {
                ev |= 4 << (b * 2);
                release_count[b]++;
                release_x[b] = mouse_x; release_y[b] = mouse_y;
            }
        }
        mouse_buttons = buttons;
        pending_event_mask |= ev;
        return ev;
    }
    // Return 1 handled, 0 not handled, -1 failed (err set).
    int interrupt(int n, Cpu& c, Mem&, std::string& err) {
        if (n == 0x33) {  // mouse
            int33_calls++;
            switch (c.ax) {
            case 0:  // reset: AX=present, BX=buttons; handler cleared
                handler_seg = handler_off = handler_mask = 0;
                pending_event_mask = 0;
                c.ax = mouse_present ? 0xFFFF : 0;
                c.bx = 2;
                return 1;
            case 1: case 2:  // show/hide cursor: host presentation
                return 1;
            case 3:  // position/buttons: BX, CX=2*x, DX=y
                mouse_polls++;
                timer_ticks += timer_step;
                c.bx = (uint16_t)mouse_buttons;
                c.cx = (uint16_t)(mouse_x * 2);
                c.dx = (uint16_t)mouse_y;
                return 1;
            case 4:  // set position (INT 33h units)
                mouse_x = c.cx / 2; mouse_y = c.dx;
                return 1;
            case 5: case 6: {  // button press/release info, BX=button
                int b = c.bx < 3 ? c.bx : 0;
                bool press = c.ax == 5;
                c.ax = (uint16_t)mouse_buttons;
                c.bx = (uint16_t)(press ? press_count[b]
                                        : release_count[b]);
                c.cx = (uint16_t)((press ? press_x[b] : release_x[b]) * 2);
                c.dx = (uint16_t)(press ? press_y[b] : release_y[b]);
                if (press) press_count[b] = 0; else release_count[b] = 0;
                return 1;
            }
            case 7:  // set x range (INT 33h units)
                mouse_min_x = c.cx / 2; mouse_max_x = c.dx / 2;
                return 1;
            case 8:  // set y range
                mouse_min_y = c.cx; mouse_max_y = c.dx;
                return 1;
            case 9: case 10:  // cursor shape: presentation layer
                return 1;
            case 11:  // read motion counters, then clear
                c.cx = (uint16_t)motion_x;
                c.dx = (uint16_t)motion_y;
                motion_x = motion_y = 0;
                return 1;
            case 12:  // set event handler ES:DX, mask CX
                handler_seg = c.es; handler_off = c.dx;
                handler_mask = c.cx;
                return 1;
            case 15:  // set mickey/pixel ratio CX,DX
                mickey_x = c.cx; mickey_y = c.dx;
                return 1;
            case 16:  // conditional off: presentation layer
                return 1;
            default:
                err = "INT 33h function not implemented by menu host";
                return -1;
            }
        }
        if (n == 0x16) {  // keyboard: AH=00 read, AH=01 check
            key_polls++;
            timer_ticks += timer_step;
            bool have = key_head != key_tail;
            if (c.ah == 1) {
                c.zf = !have;
                if (have) c.ax = (uint16_t)key_queue[key_head & 63];
                return 1;
            }
            if (c.ah == 0) {
                if (!have) {
                    err = "INT 16h read with empty key queue (input wait)";
                    return -1;
                }
                c.ax = (uint16_t)key_queue[key_head++ & 63];
                return 1;
            }
            err = "INT 16h function not implemented by menu host";
            return -1;
        }
        if (n == 0x1A) {  // timer
            if (c.ah == 0) {
                timer_ticks += timer_step;
                c.cx = (uint16_t)(timer_ticks >> 16);
                c.dx = (uint16_t)timer_ticks;
                c.al = 0;
                return 1;
            }
            err = "INT 1Ah function not implemented by menu host";
            return -1;
        }
        return 0;
    }
};

}  // namespace falcon_menu
