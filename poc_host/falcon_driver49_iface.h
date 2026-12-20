// Falcon 3.05 graphics-driver host boundary, adjudicated 2026-12-18.
//
// Resident slot i is VGRAPH/VGRAPHM/VGRAPHH entry i.  This header is the
// minimal metadata/dispatch contract for the next native menu-section lift;
// it does not claim that the menu section or renderer connection is done.
#pragma once

#include <cstdint>

namespace falcon_driver49 {

enum class Confidence { Proven, Strong };

struct SlotInfo {
    int slot;                 // also the driver entry number
    const char* semantic;
    const char* host_interface;
    Confidence confidence;
    bool dynamic_observed;
    bool menu_needed;
};

inline constexpr SlotInfo kSlots[] = {
    {1, "fill_rect", "fill_rect", Confidence::Proven, true, false},
    {2, "vline_solid", "draw_line", Confidence::Proven, true, false},
    {4, "hline_solid", "draw_line", Confidence::Proven, true, false},
    {7, "plot", "plot", Confidence::Proven, true, false},
    {8, "put_planar_image", "blit_planar", Confidence::Proven, true, true},
    {9, "draw_line_or_triangle", "draw_line/fill_triangle", Confidence::Proven, true, false},
    {10, "draw_text", "draw_text", Confidence::Proven, true, true},
    {11, "flip_or_copy_page", "flip/copy_page", Confidence::Proven, true, true},
    {12, "fill_spans", "fill_spans", Confidence::Proven, true, false},
    {14, "select_draw_page_b", "set_draw_page(B)", Confidence::Proven, true, true},
    {15, "select_draw_page_a", "set_draw_page(A)", Confidence::Proven, true, true},
    {16, "blit_1bpp", "blit_1bpp", Confidence::Proven, true, false},
    {17, "set_line_triangle_color", "set_draw_color", Confidence::Proven, true, false},
    {18, "draw_dashed_line_preset", "draw_dashed_line", Confidence::Proven, true, false},
    {19, "draw_line_or_triangle_preset", "draw_line/fill_triangle", Confidence::Proven, true, false},
    {20, "set_1bpp_color", "set_blit_color", Confidence::Proven, true, false},
    {21, "blit_1bpp_core", "blit_1bpp", Confidence::Proven, true, false},
    {23, "set_map_mask_all", "set_plane_mask(0x0f)", Confidence::Proven, true, false},
    {25, "blit_chunky_transparent", "blit_indexed_transparent", Confidence::Proven, true, false},
    {27, "blit_chunky_opaque", "blit_indexed", Confidence::Proven, true, true},
    {28, "clear_draw_page", "clear_page", Confidence::Strong, false, false},
    {29, "copy_rows_page_b_to_a", "copy_page_region", Confidence::Proven, true, false},
    {31, "select_draw_page_index", "set_draw_page_index", Confidence::Proven, true, false},
    {32, "copy_page_rows", "copy_page_region", Confidence::Proven, true, false},
    {33, "blit_chunky_transparent_clipped", "blit_indexed_transparent", Confidence::Proven, true, true},
    {34, "copy_rect_between_pages", "copy_rect", Confidence::Proven, true, false},
    {35, "get_planar_rect", "capture_rect_planar", Confidence::Proven, true, true},
    {36, "save_vga_state", "save_draw_state", Confidence::Proven, true, true},
    {37, "restore_vga_state", "restore_draw_state", Confidence::Proven, true, true},
    {38, "init_video_pages", "init_video_pages", Confidence::Proven, true, true},
    {39, "copy_rows_page_a_to_b", "copy_page_region", Confidence::Proven, true, true},
    {42, "set_embedded_palette", "set_palette_embedded", Confidence::Proven, true, false},
    {46, "page_transition_effect", "transition_page", Confidence::Proven, true, true},
    {48, "copy_768_to_driver_buffer", "store_image_palette", Confidence::Proven, true, true},
    {49, "draw_glyph", "draw_glyph", Confidence::Strong, false, false},
    {50, "setup_rle_blit", "begin_rle_blit", Confidence::Strong, false, false},
    {51, "draw_rle_stream", "draw_rle_stream", Confidence::Strong, false, false},
    {53, "set_palette", "set_palette", Confidence::Proven, true, true},
    {54, "get_palette", "get_palette", Confidence::Proven, true, true},
    {56, "set_dash_pattern", "set_dash_pattern", Confidence::Proven, true, false},
    {57, "reset_dash_pattern", "set_dash_pattern(6,3)", Confidence::Proven, true, false},
    {59, "get_embedded_palette_ptr", "get_palette_ptr", Confidence::Strong, false, false},
    {61, "set_map_mask_all", "set_plane_mask(0x0f)", Confidence::Proven, true, true},
    {62, "begin_stream_chunky", "begin_stream_blit", Confidence::Proven, true, false},
    {64, "reset_stream_row", "stream_seek_row", Confidence::Proven, true, true},
    {65, "set_stream_transparent_reset_row", "begin_stream_transparent", Confidence::Proven, true, true},
    {71, "save_draw_page", "push_draw_page", Confidence::Proven, true, true},
    {72, "restore_draw_page", "pop_draw_page", Confidence::Proven, true, true},
    {75, "set_external_page_b", "set_external_page", Confidence::Proven, true, true},
};

inline constexpr int kSlotCount = sizeof(kSlots) / sizeof(kSlots[0]);

// Dynamically observed outside the old 49-slot resident-entry census.
// A menu lift needs 68/69; a flight lift also needs 22/24/45/73/74.
inline constexpr SlotInfo kExtraObserved[] = {
    {0, "init_mode_x", "init_video_mode", Confidence::Proven, true, false},
    {22, "set_text_color", "set_text_color", Confidence::Proven, true, false},
    {24, "draw_text_preset", "draw_text", Confidence::Proven, true, false},
    {45, "blit_planar_rle", "blit_planar_rle", Confidence::Proven, true, false},
    {66, "stream_chunky_opaque", "stream_blit", Confidence::Proven, true, false},
    {68, "stream_linear_opaque", "stream_blit_linear", Confidence::Proven, true, true},
    {69, "stream_linear_transparent", "stream_blit_linear_transparent", Confidence::Proven, true, true},
    {73, "begin_horizon_spans", "begin_span_list", Confidence::Proven, true, false},
    {74, "draw_horizon_spans", "fill_spans", Confidence::Proven, true, false},
};

inline constexpr int kExtraCount =
    sizeof(kExtraObserved) / sizeof(kExtraObserved[0]);

inline const SlotInfo* find_slot(int slot) {
    for (const SlotInfo& info : kSlots)
        if (info.slot == slot) return &info;
    for (const SlotInfo& info : kExtraObserved)
        if (info.slot == slot) return &info;
    return nullptr;
}

// Register-level call as it crosses the resident/driver boundary.  The
// native host decodes each slot using the parameter contract in the result
// table; ds/es are guest segment identifiers, not host pointers.
struct DriverCall {
    int slot;
    std::uint16_t ax, bx, cx, dx, si, di, bp, ds, es;
};

struct Host {
    virtual ~Host() = default;
    // Return false for an unimplemented slot so lifted code fails honestly.
    virtual bool dispatch(const DriverCall& call) = 0;
};

}  // namespace falcon_driver49
