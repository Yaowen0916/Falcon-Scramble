// Self-test for the Falcon menu/War Room driver host (own code).
// Synthetic inputs only; no game code/assets.  Checks all 24 War Room
// slots plus text slots 22/24/49, and honest failure elsewhere.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "lift_runtime.h"
#include "falcon_menu_host.h"

using namespace falcon_menu;

int main() {
    DriverHost host;
    Mem m;
    Cpu c;
    std::string err;
    int checks = 0;
    auto ok = [&](int slot) {
        bool r = host.dispatch_regs(slot, c, m, err);
        if (!r) printf("slot %d failed: %s\n", slot, err.c_str());
        assert(r);
        checks++;
    };

    // 38 init, 15/14 page select, 11 flip/copy
    c.ax = 0; ok(38);
    assert(host.draw_page == 0 && host.display_page == 0);
    ok(14); assert(host.draw_page == 1);
    ok(15); assert(host.draw_page == 0);
    c.ax = 1; ok(11); assert(host.display_page == 1 && host.flips == 1);
    c.ax = 0xFFFF; ok(11);

    // 27 chunky opaque 4x2 at (10,20), DS=0x6100 SI=0
    c.ds = 0x6100; c.si = 0; c.bx = 10; c.di = 20;
    m.w2(c.ds, 0, 4); m.w2(c.ds, 2, 2);
    for (int i = 0; i < 8; i++) m.w1(c.ds, (uint16_t)(4 + i), (uint8_t)(40 + i));
    ok(27);
    assert(host.page_a.get(10, 20) == 40 && host.page_a.get(13, 21) == 47);

    // 35 get planar rect (mouse background save) then 8 put it back
    c.cx = 10; c.si = 20; c.bp = 4; c.bx = 2; c.di = 0x100;
    ok(35);
    assert(m.r2(c.ds, 0x100) == 4 && m.r2(c.ds, 0x102) == 2);
    host.page_a.clear(7);
    c.bx = 10; c.di = 20; c.si = 0x100;
    ok(8);
    assert(host.page_a.get(10, 20) == 40 && host.page_a.get(13, 21) == 47);
    assert(host.page_a.get(0, 0) == 7);

    // 33 transparent clipped: colour 0 transparent
    c.al = 0; c.bx = 0; c.di = 0; c.bp = 3; c.cx = 1; c.dx = 0; c.si = 0x200;
    m.w1(c.ds, 0x200, 0); m.w1(c.ds, 0x201, 99); m.w1(c.ds, 0x202, 0);
    ok(33);
    assert(host.page_a.get(0, 0) == 7 && host.page_a.get(1, 0) == 99);

    // 36/37 save/restore VGA state, 71/72 draw page, 61 mask
    host.plane_mask = 0x05; ok(36);
    host.plane_mask = 0x0F; ok(37); assert(host.plane_mask == 0x05);
    ok(14); ok(71); ok(15); ok(72); assert(host.draw_page == 1);
    ok(61); assert(host.plane_mask == 0x0F);
    ok(15);

    // 39 copy rows A->B, 46 transition to A
    host.page_a.put(5, 30, 123);
    c.di = 30; c.bx = 30; ok(39);
    assert(host.page_b.get(5, 30) == 123);
    host.page_b.put(6, 31, 55);
    c.si = 1; c.bx = 9; ok(46);
    assert(host.page_a.get(6, 31) == 55 && host.transitions == 1);

    // 29 copy rows B->A (mirror of 39)
    host.page_b.put(7, 31, 66);
    c.di = 31; c.bx = 31; ok(29);
    assert(host.page_a.get(7, 31) == 66);

    // 48 palette block, 53 set palette, 54 get palette + zero tail
    c.si = 0x300;
    for (int i = 0; i < 768; i++) m.w1(c.ds, (uint16_t)(0x300 + i), (uint8_t)i);
    ok(48);
    assert(host.image_palette_valid && c.si == 0x300 + 768);
    c.si = 0x300; c.bx = 16; c.cx = 2; ok(53);
    assert(host.palette[16][0] == 0 && host.palette[17][2] == 5);
    c.es = 0x6200; c.di = 0; c.bx = 16; c.cx = 2;
    m.w1(c.es, 6, 0xEE); m.w1(c.es, 7, 0xEE); m.w1(c.es, 8, 0xEE);
    ok(54);
    assert(m.r1(c.es, 0) == 0 && m.r1(c.es, 5) == 5);
    assert(m.r1(c.es, 6) == 0 && m.r1(c.es, 8) == 0);

    // 64+68 stream opaque, 65+69 stream transparent
    c.di = 40; ok(64);
    c.si = 0x400; c.cx = 5;
    for (int i = 0; i < 5; i++) m.w1(c.ds, (uint16_t)(0x400 + i), (uint8_t)(60 + i));
    ok(68);
    assert(host.page_a.get(0, 40) == 60 && host.page_a.get(4, 40) == 64);
    c.al = 61; c.di = 41; ok(65);
    c.si = 0x400; c.cx = 5; ok(69);
    assert(host.page_a.get(0, 41) == 60 && host.page_a.get(1, 41) != 61);
    assert(host.page_a.get(2, 41) == 62);

    // 75 external page B
    c.ax = 0xA800; ok(75);
    assert(host.draw_page == 2 && host.external.height == 400);
    ok(15);

    // text boundary 10/22/24/49 with language pack
    host.translate = [](const std::string& s) {
        return s == "WAR ROOM" ? std::string("作戰室") : s;
    };
    const char* txt = "WAR ROOM";
    for (int i = 0; txt[i]; i++) m.w1(c.ds, (uint16_t)(0x500 + i), txt[i]);
    m.w1(c.ds, 0x500 + 8, 0);
    c.al = 14; c.bx = 100; c.di = 50; c.si = 0x500; c.es = 0x6000; c.bp = 0x10;
    ok(10);
    assert(host.text_events.back().original == "WAR ROOM");
    assert(host.text_events.back().shown == "作戰室");
    c.al = 9; ok(22); assert(host.text_color == 9);
    c.bx = 100; c.di = 60; ok(24);
    assert(host.text_events.back().color == 9);
    // slot49 advance from font descriptor: BP+6 fixed advance
    c.es = 0x6000; c.bp = 0x10;
    m.w1(c.es, 0x16, 9);
    c.al = 'A'; c.ah = 12; c.bx = 0; c.di = 0; ok(49);
    assert(c.ax == 9 && host.text_events.back().slot == 49);
    // BP+6 = 0 -> glyph record first byte (first=32, stride=10)
    m.w1(c.es, 0x16, 0);
    m.w2(c.es, 0x12, 32); m.w2(c.es, 0x14, 10);
    m.w1(c.es, (uint16_t)(0x17 + ('A' - 32) * 10), 7);
    c.al = 'A'; c.ah = 12; ok(49);
    assert(c.ax == 7);
    checks += 2;

    // extra proven/strong slots reached by menu code: 1 and 28
    c.ax = 2; c.bx = 4; c.di = 3; c.bp = 4; c.cl = 77; ok(1);
    assert(host.page_a.get(2, 3) == 77 && host.page_a.get(4, 4) == 77);
    c.al = 5; ok(28); assert(host.page_a.get(2, 3) == 5);

    // 42 embedded palette record-only
    ok(42); assert(host.embedded_palette_calls == 1);

    // flight-slice slots: 16/20/21 1bpp, 25 transparent chunky,
    // 31 draw-page index, 56/57 dash, 73/74 horizon record-only
    c.ds = 0x6100; c.si = 0x300; c.bx = 10; c.di = 30; c.al = 55;
    m.w2(c.ds, 0x300, 8); m.w2(c.ds, 0x302, 1); m.w1(c.ds, 0x304, 0x81);
    ok(16);
    assert(host.page_a.get(10, 30) == 55 && host.page_a.get(17, 30) == 55);
    c.al = 56; ok(20);
    c.si = 0x305; c.bp = 8; c.cx = 1; c.bx = 20; c.di = 31;
    m.w1(c.ds, 0x305, 0x80); ok(21);
    assert(host.page_a.get(20, 31) == 56);
    c.al = 0; c.bx = 30; c.di = 32; c.si = 0x310;
    m.w2(c.ds, 0x310, 2); m.w2(c.ds, 0x312, 1);
    m.w1(c.ds, 0x314, 0); m.w1(c.ds, 0x315, 77); ok(25);
    assert(host.page_a.get(31, 32) == 77);
    c.bx = 1; ok(31); assert(host.draw_page == 1);
    c.bx = 0; ok(31); assert(host.draw_page == 0);
    c.al = 4; c.ah = 2; ok(56);
    assert(host.dash_on == 4 && host.dash_off == 2);
    ok(57); assert(host.dash_on == 6 && host.dash_off == 3);
    c.di = 100; ok(73); ok(74);
    assert(host.horizon_span_calls == 2 && host.horizon_span_y == 100);
    checks += 8;

    // honest failure for unimplemented slots
    for (int slot : {45, 50, 59, 99}) {  // 12 implemented Instant27
        err.clear();
        assert(!host.dispatch_regs(slot, c, m, err));
        assert(!err.empty());
        checks++;
    }

    // slot62+66 chunky stream: origin bx/di, wrap after bp pixels
    {
        DriverHost h3; Cpu c3; Mem m3; std::string e3;
        c3.bx = 10; c3.di = 20; c3.bp = 3;
        assert(h3.dispatch_regs(62, c3, m3, e3));
        c3.ds = 0x6100; c3.si = 0x400; c3.cx = 5;
        for (int i = 0; i < 5; i++) m3.w1(c3.ds, 0x400 + i, 40 + i);
        assert(h3.dispatch_regs(66, c3, m3, e3));
        assert(h3.page_a.get(10, 20) == 40 &&
               h3.page_a.get(12, 20) == 42 &&
               h3.page_a.get(10, 21) == 43 &&
               h3.page_a.get(11, 21) == 44);
        checks += 2;
    }

    // input host: mouse + timer, honest failure elsewhere
    InputHost input;
    c.ax = 0; assert(input.interrupt(0x33, c, m, err) == 1 && c.ax == 0xFFFF);
    // INT 33h X units are twice game X (handler halves CX)
    c.ax = 3; assert(input.interrupt(0x33, c, m, err) == 1 && c.cx == 320 && c.dx == 100);
    c.ax = 0x0000; c.ah = 0;
    assert(input.interrupt(0x1A, c, m, err) == 1);
    assert(input.interrupt(0x21, c, m, err) == 0);
    checks += 4;

    // main menu: Scramble! first, then five aircraft (six total)
    assert(kMainMenuCount == 6);
    assert(std::string(kMainMenuLabels[0]) == "Scramble!");
    assert((int)MainMenuEntry::Scramble == 0);
    assert((int)MainMenuEntry::MiG29Fulcrum == 5);
    checks += 4;

    // stream wrap: 64+68 linear progression wraps x at page width
    {
        DriverHost h2; Cpu c2; Mem m2; std::string e2;
        c2.ds = 0x6100; c2.di = 0;
        assert(h2.dispatch_regs(64, c2, m2, e2));
        c2.si = 0; c2.cx = 322;
        for (int i = 0; i < 322; i++) m2.w1(c2.ds, (uint16_t)i, (uint8_t)(i & 0xFF));
        assert(h2.dispatch_regs(68, c2, m2, e2));
        assert(h2.page_a.get(319, 0) == (319 & 0xFF));
        assert(h2.page_a.get(0, 1) == (320 & 0xFF));
        assert(h2.page_a.get(1, 1) == (321 & 0xFF));
        checks += 3;
    }
    // F1 aux lights: file and engine separate
    {
        auto a1 = aux_status(true, false, false);
        assert(a1.file == AuxLight::Green && a1.engine == AuxLight::Yellow);
        assert(!a1.playable());
        auto a2 = aux_status(true, false, true);
        assert(a2.playable());
        auto a3 = aux_status(false, false, true);
        assert(a3.file == AuxLight::Red && !a3.playable());
        auto a4 = aux_status(true, true, true);
        assert(a4.file == AuxLight::Yellow && !a4.playable());
        checks += 4;
    }
    // input host keyboard queue + timer advance
    {
        InputHost in; Cpu c3; Mem m3; std::string e3;
        in.push_key(0x1C0D);
        c3.ah = 1; assert(in.interrupt(0x16, c3, m3, e3) == 1 && !c3.zf);
        c3.ah = 0; assert(in.interrupt(0x16, c3, m3, e3) == 1 && c3.ax == 0x1C0D);
        c3.ah = 1; assert(in.interrupt(0x16, c3, m3, e3) == 1 && c3.zf);
        uint32_t t0 = in.timer_ticks;
        c3.ah = 0; assert(in.interrupt(0x1A, c3, m3, e3) == 1);
        assert(in.timer_ticks > t0);
        checks += 4;
    }

    // INT 33h handler registration + host mouse events + motion
    {
        InputHost in; Cpu c4; Mem m4; std::string e4;
        c4.ax = 12; c4.cx = 0x7F; c4.es = 0x0800; c4.dx = 0x2C;
        assert(in.interrupt(0x33, c4, m4, e4) == 1);
        assert(in.handler_seg == 0x0800 && in.handler_off == 0x2C);
        assert(in.handler_mask == 0x7F);
        int ev = in.host_mouse(50, 20, 0);
        assert(ev == 1 && in.pending_event_mask == 1);
        ev = in.host_mouse(50, 20, 1);
        assert(ev == 2 && in.press_count[0] == 1);
        ev = in.host_mouse(50, 20, 0);
        assert(ev == 4 && in.release_count[0] == 1);
        c4.ax = 3;
        assert(in.interrupt(0x33, c4, m4, e4) == 1);
        assert(c4.cx == 100 && c4.dx == 20 && c4.bx == 0);
        c4.ax = 11;
        assert(in.interrupt(0x33, c4, m4, e4) == 1);
        assert((int16_t)c4.cx == -220 && (int16_t)c4.dx == -80);
        c4.ax = 4; c4.cx = 640; c4.dx = 199;
        assert(in.interrupt(0x33, c4, m4, e4) == 1);
        assert(in.mouse_x == 320 && in.mouse_y == 199);
        c4.ax = 15; c4.cx = 8; c4.dx = 16;
        assert(in.interrupt(0x33, c4, m4, e4) == 1);
        c4.ax = 99;
        assert(in.interrupt(0x33, c4, m4, e4) == -1 && !e4.empty());
        checks += 12;
    }
    // Esc latch: repeats until the screen changes, then stops;
    // expires without a change; other state untouched.
    {
        EscLatch latch;
        latch.arm(1000, 5, 24);
        assert(!latch.service(1005, 5, 24));
        assert(latch.service(1010, 5, 24) && latch.repeats == 1);
        assert(latch.service(1020, 5, 24) && latch.repeats == 2);
        assert(!latch.service(1025, 8, 32));  // CONFIG exit signature
        assert(latch.consumed && !latch.armed);
        latch.arm(2000, 8, 32);
        assert(!latch.service(2000 + EscLatch::kWindow, 8, 32));
        assert(latch.expired && !latch.armed);
        checks += 6;
    }
    // EMS host: status/frame/pages, allocate, map persistence
    // across remap, deallocate, honest error on bad handle.
    {
        Hle hle; Cpu c5; Mem m5; std::string e5;
        c5.ax = 0x4000; assert(hle.interrupt(0x67, c5, m5, e5) && c5.ah == 0);
        c5.ax = 0x4100; assert(hle.interrupt(0x67, c5, m5, e5) && c5.bx == 0xE000);
        c5.ax = 0x4200; assert(hle.interrupt(0x67, c5, m5, e5) && c5.bx == c5.dx);
        c5.ax = 0x4300; c5.bx = 2;
        assert(hle.interrupt(0x67, c5, m5, e5) && c5.ah == 0 && c5.dx != 0);
        uint16_t handle = c5.dx;
        c5.ax = 0x4400; c5.bx = 1; c5.dx = handle;  // phys0 <- logical1
        assert(hle.interrupt(0x67, c5, m5, e5) && c5.ah == 0);
        m5.w1(0xE000, 0x123, 0x5A);
        c5.ax = 0x4400; c5.bx = 0; c5.dx = handle;  // phys0 <- logical0
        assert(hle.interrupt(0x67, c5, m5, e5) && m5.r1(0xE000, 0x123) == 0);
        c5.ax = 0x4400; c5.bx = 1; c5.dx = handle;  // back to logical1
        assert(hle.interrupt(0x67, c5, m5, e5) && m5.r1(0xE000, 0x123) == 0x5A);
        c5.ax = 0x4400; c5.bx = 9; c5.dx = handle;  // logical out of range
        assert(hle.interrupt(0x67, c5, m5, e5) && c5.ah != 0);
        c5.ax = 0x4500; c5.dx = handle;
        assert(hle.interrupt(0x67, c5, m5, e5) && c5.ah == 0);
        c5.ax = 0x4500; c5.dx = handle;  // already freed
        assert(hle.interrupt(0x67, c5, m5, e5) && c5.ah != 0);
        checks += 10;
    }
    // Instant27 slots 34/30/9/19/18/12 (driver49 trace-proven)
    {
        DriverHost h2; Cpu c6; Mem m6; std::string e6;
        h2.page_a.put(5, 6, 0x2A);
        c6.al = 0; c6.ah = 1;          // A -> B
        c6.si = 6; c6.cx = 5;          // src y,x
        c6.di = 20; c6.dx = 30;        // dst y,x
        c6.bp = 1; c6.bx = 1;          // w,h
        assert(h2.dispatch_regs(34, c6, m6, e6));
        assert(h2.page_b.get(30, 20) == 0x2A);
        c6.al = 9;                     // unknown page: honest fail
        assert(!h2.dispatch_regs(34, c6, m6, e6));
        c6.al = 1; assert(h2.dispatch_regs(30, c6, m6, e6));
        assert(h2.line_triangle_flag == 1);
        c6.ds = 0x1000; c6.si = 0;     // points (0,0)(10,0)(10,10)
        m6.w2(0x1000, 0, 0); m6.w2(0x1000, 2, 0);
        m6.w2(0x1000, 4, 10); m6.w2(0x1000, 6, 0);
        m6.w2(0x1000, 8, 10); m6.w2(0x1000, 10, 10);
        c6.al = 0x3F; assert(h2.dispatch_regs(9, c6, m6, e6));
        assert(h2.draw().get(5, 0) == 0x3F);
        assert(h2.dispatch_regs(19, c6, m6, e6));
        assert(h2.dispatch_regs(18, c6, m6, e6));
        c6.ah = 0x21; c6.cl = 0; c6.bx = 50; c6.bp = 2;
        m6.w2(0x1000, 0, 3); m6.w2(0x1000, 2, 7);
        m6.w2(0x1000, 4, 4); m6.w2(0x1000, 6, 9);
        assert(h2.dispatch_regs(12, c6, m6, e6));
        assert(h2.draw().get(5, 50) == 0x21);
        assert(h2.draw().get(9, 51) == 0x21);
        checks += 8;
    }
    // Instant29 slot 40: chunky opaque, width/height in bp/cx,
    // no [w,h] header (same driver body 0x1e81 as slot 27).
    {
        DriverHost h3; Cpu c7; Mem m7; std::string e7;
        c7.ds = 0x2000; c7.si = 0x40;
        c7.bx = 11; c7.di = 22; c7.bp = 5; c7.cx = 2;
        for (int i = 0; i < 10; i++)
            m7.w1(c7.ds, (uint16_t)(0x40 + i), (uint8_t)(80 + i));
        assert(h3.dispatch_regs(40, c7, m7, e7));
        assert(h3.page_a.get(11, 22) == 80);
        assert(h3.page_a.get(15, 22) == 84);
        assert(h3.page_a.get(11, 23) == 85);
        assert(h3.page_a.get(15, 23) == 89);
        assert(h3.blit40_calls == 1);
        checks += 5;
    }
    printf("selftest_menu_host: %d checks pass, driver calls=%zu\n",
           checks, host.call_sequence.size());
    return 0;
}
