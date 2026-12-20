// Falcon menu/War Room native runtime wiring (own code).
//
// Routes far calls out of the lifted menu sections:
//   resident 0x0F54 entries -> lifted resident code (65 entries);
//     the two excluded resident entries and unlifted resident
//     subsegment targets (sound/timer library) fail honestly.
//   father sec29 subsegments -> lifted sec29 code at linear offset.
//   vector stubs (resident stub segment) -> lifted section dispatch
//     for sec31/43/54; stubs into unlifted sections fail honestly.
//   driver sentinel segment 0xF000 -> DriverHost slot dispatch.
//     The resident driver pointer table (CS:0x29C0) is installed
//     with sentinel far pointers F000:slot, so resident wrappers
//     lifted as native code call the host exactly where the
//     original called the VGRAPH driver (slot = entry, proven).
//   anything else -> honest failure (or a test boundary double
//     when Hle::stub_far_calls is enabled by the harness).
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "lift_runtime.h"
#include "falcon_menu_host.h"

namespace falcon_menu {

struct SectionRunner {
    int index = 0;
    uint16_t link_seg = 0;
    uint16_t mem_para = 0;
    int father = 0;
    std::vector<uint8_t> pristine;
    std::vector<std::pair<uint16_t, uint16_t>> relocs;  // (off, seg) link
    std::map<uint32_t, uint16_t> entry_seg;             // entry -> link seg
    std::function<int(Cpu&, Mem&, Hle&, uint32_t, std::string&)> runner;
    bool loaded = false;
};

struct MenuRuntime {
    using Runner = std::function<int(Cpu&, Mem&, Hle&, uint32_t,
                                     std::string&)>;
    // Load base delta.  Startup uses 0x0800 (enough conventional
    // memory above the image for the Borland heap check); the
    // differential harness sets 0x1000 to match its unicorn twin.
    static inline uint16_t kBase = 0x0800;
    static constexpr uint16_t kDriverSentinel = 0xF000;  // physical seg
    static uint16_t driver_link() { return kDriverSentinel - kBase; }
    std::vector<uint8_t> resident;
    std::vector<std::pair<uint16_t, uint16_t>> mz_relocs;
    std::map<int, SectionRunner> sections;
    std::function<int(Cpu&, Mem&, Hle&, uint32_t, std::string&)> resident_runner;
    // Resident subsegment runners (sound/timer/config libraries):
    // link segment -> lifted runner.  Unlifted subsegment entries
    // still fail honestly through the gate.
    std::map<uint16_t, std::function<int(Cpu&, Mem&, Hle&, uint32_t,
                                         std::string&)>> subsegment_runners;
    // vector stub linear address -> (section, entry linear, entry seg)
    std::map<uint32_t, std::tuple<int, uint32_t, uint16_t>> stubs;
    DriverHost driver;
    InputHost input;
    int depth = 0;
    int irq_depth = 0;
    uint32_t tick_count = 0;
    // Instant28 loader sync snapshot (live sec5 image)
    bool loader_sync_snapshot = false;
    uint32_t loader_sync_base = 0;
    std::vector<uint8_t> loader_sync_image;
    std::vector<uint8_t> loader_sync_obj;
    std::vector<uint8_t> loader_sync_table;
    std::vector<uint8_t> loader_sync_objfull;
    std::vector<uint8_t> loader_sync_amo;
    std::vector<uint8_t> loader_sync_local;
    std::vector<uint8_t> loader_sync_bear;
    std::vector<uint8_t> loader_sync_wp;
    std::vector<uint8_t> loader_sync_bearcoord;
    std::vector<uint8_t> loader_sync_cs0;
    std::vector<uint8_t> loader_sync_basis;
    std::vector<uint8_t> loader_sync_owncoord;
    int loader_sync_sectorkey = -1;
    std::vector<uint8_t> loader_sync_dglow;
    std::vector<uint8_t> loader_sync_coord;
    // Instant43: per-entry object templates (seg,src,18B)
    std::vector<uint8_t> loader_sync_src;
    uint32_t loader_sync_obj_at = 0;
    uint8_t scancode = 0;
    uint32_t poll_count = 0;
    uint32_t farcall_count = 0;  // Instant7 far-call tick model
    static constexpr int kMaxDepth = 64;
    // Interaction calibration records (own code): far/int call
    // histograms, section load order, and state snapshots taken
    // around scripted input events.
    std::map<uint32_t, int> far_counts;
    // Slice-6 exit-chain watch: last far targets, printed on
    // subsegment/resident failure so the exact unserved entry
    // inside a nested chain is named, not guessed.
    std::vector<std::pair<uint16_t, uint16_t>> last_far;
    std::string last_far_str() const {
        std::string s;
        char b[16];
        for (auto& p : last_far) {
            snprintf(b, sizeof(b), " %04x:%04x", p.first, p.second);
            s += b;
        }
        return s;
    }
    std::map<int, int> int_counts;
    std::vector<int> section_load_log;  // capped record
    std::vector<int> exec_stack;  // sections currently executing
    size_t section_load_total = 0;      // uncapped counter
    size_t far_call_total = 0;          // global loop budget
    std::vector<std::string> file_log;  // DOS open/create names
    std::vector<std::string> state_log;
    struct ScriptEvent {
        uint32_t tick; std::string kind; int a, b, c; bool done = false;
    };
    std::vector<ScriptEvent> script;
    bool script_parsed = false;
    int script_events_done = 0;
    int key_events_done = 0;
    std::vector<uint8_t> pending_key_scans;  // deferred while IF=0
    EscLatch esc_latch;  // CONFIG Esc latch (falcon_menu_host.h)
    bool last_ifl = true;  // guest IF at last script service
    int esc_latch_arms = 0, esc_latch_repeats = 0;
    int esc_latch_consumed = 0, esc_latch_expired = 0;
    static bool esc_latch_enabled() {
        const char* v = getenv("FALCON_ESC_LATCH");
        return !v || atoi(v) != 0;
    }
    bool deliver_scan(uint8_t scan, Cpu& c, Mem& m, Hle& h,
                      std::string& err, bool deliver) {
        if (deliver) {
            scancode = scan;
            return deliver_irq(9, c, m, h, err);
        }
        // Coalesce repeated Esc makes queued while IF=0: one
        // pending make is enough, a burst of 100+ on IF restore
        // would be host noise, not a key press.
        if (scan == 0x01)
            for (uint8_t q : pending_key_scans)
                if (q == 0x01) return true;
        pending_key_scans.push_back(scan);
        return true;
    }
    bool flush_pending_keys(Cpu& c, Mem& m, Hle& h,
                            std::string& err) {
        while (!pending_key_scans.empty()) {
            scancode = pending_key_scans.front();
            pending_key_scans.erase(pending_key_scans.begin());
            if (!deliver_irq(9, c, m, h, err)) return false;
        }
        return true;
    }
    // Repeat a latched Esc until the screen changes (section load
    // or text redraw), then send one break code so no extra Esc
    // reaches the next screen.  Called on every host tick advance
    // through run_script_events.
    bool service_esc_latch(Cpu& c, Mem& m, Hle& h,
                           std::string& err, bool deliver) {
        if (!esc_latch.armed) return true;
        bool repeat = esc_latch.service(
            tick_count, section_load_total,
            driver.text_events.size());
        if (repeat) {
            esc_latch_repeats++;
            return deliver_scan(0x01, c, m, h, err, deliver);
        }
        if (esc_latch.just_stopped()) {
            if (esc_latch.consumed) esc_latch_consumed++;
            if (esc_latch.expired) esc_latch_expired++;
            esc_latch.consumed = esc_latch.expired = false;
            return deliver_scan(0x81, c, m, h, err, deliver);
        }
        return true;
    }
    bool in_script = false;  // poll-clock reentry guard
    int sec2_guard_calls = 0;  // Instant22 selective restore A/B
    // IVT 8/9 watchpoint (FALCON_IVT_WATCH=1): checked at every
    // tick / IRQ delivery / INT / far-call boundary.  A change is
    // logged with the tick, current CS:IP, registers, DTA, and the
    // most recent INT/far/file event, which is the operation that
    // ran since the previous check.
    uint8_t ivt_watch_prev[8] = {0};
    bool ivt_watch_init = false;
    std::string ivt_last_event = "startup";
    std::vector<std::string> ivt_watch_log;
    uint32_t irq8_delivered = 0, irq9_delivered = 0;
    uint32_t irq_dropped_unlifted = 0;
    static bool ivt_watch_enabled() {
        static int v = -1;
        if (v < 0) {
            const char* e = getenv("FALCON_IVT_WATCH");
            v = (e && atoi(e)) ? 1 : 0;
        }
        return v != 0;
    }
    void ivt_watch(Cpu& c, Mem& m, Hle& h, const char* where) {
        if (!ivt_watch_enabled()) return;
        uint8_t now[8];
        for (int i = 0; i < 8; i++) now[i] = m.m[0x20 + i];
        if (!ivt_watch_init) {
            memcpy(ivt_watch_prev, now, 8);
            ivt_watch_init = true;
            return;
        }
        if (!memcmp(ivt_watch_prev, now, 8)) return;
        auto hex8 = [](const uint8_t* p) {
            char b[32];
            snprintf(b, sizeof(b),
                     "%02x%02x%02x%02x%02x%02x%02x%02x",
                     p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
            return std::string(b);
        };
        auto asc8 = [](const uint8_t* p) {
            std::string s;
            for (int i = 0; i < 8; i++)
                s += (p[i] >= 0x20 && p[i] < 0x7F) ? (char)p[i] : '.';
            return s;
        };
        char buf[640];
        snprintf(buf, sizeof(buf),
                 "tick=%u where=%s cs=%04x ip=%04x ax=%04x bx=%04x "
                 "cx=%04x dx=%04x si=%04x di=%04x ds=%04x es=%04x "
                 "ss=%04x sp=%04x dta=%04x:%04x ivt8=%04x:%04x "
                 "ivt9=%04x:%04x old=%s new=%s ascii=%s last=[%s] "
                 "lastfile=%s",
                 tick_count, where, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx,
                 c.si, c.di, c.ds, c.es, c.ss, c.sp, h.dta_seg,
                 h.dta_off, m.r2(0, 0x22), m.r2(0, 0x20),
                 m.r2(0, 0x26), m.r2(0, 0x24),
                 hex8(ivt_watch_prev).c_str(), hex8(now).c_str(),
                 asc8(now).c_str(), ivt_last_event.c_str(),
                 file_log.empty() ? "-" : file_log.back().c_str());
        ivt_watch_log.push_back(buf);
        memcpy(ivt_watch_prev, now, 8);
    }
    uint32_t page_flips = 0;  // driver slot 14/15 count (frame clock)

    // Snapshot the game's own input state variables (resident
    // mouse x/y + clamp + cursor flags, mouse-library present /
    // enabled bytes) plus host counters.  Offsets proven from the
    // resident mouse library disassembly; see conclusion page.
    std::string snapshot(const char* tag, Mem& m) {
        uint16_t rs = (uint16_t)(0x0F54 + kBase);
        char buf[512];
        std::string secs;
        for (auto& kv : sections)
            if (kv.second.loaded) {
                if (!secs.empty()) secs += ",";
                secs += std::to_string(kv.first);
            }
        snprintf(buf, sizeof(buf),
                 "%s tick=%u driver=%zu text=%zu host_mouse=%d,%d,%d "
                 "game_mouse=%d,%d clamp=%d..%d,%d..%d cursor_vis=%d "
                 "cursor_drawn=%d drawn_xy=%d,%d mouse_present=%d "
                 "mouse_enabled=%d handler=%04x:%04x mask=%04x "
                 "handler_calls=%d kb_en=%d kb=%02x%02x%02x%02x ivt8=%04x:%04x ivt9=%04x:%04x loaded=%s esc_latch=%d,%d,%d,%d ifl=%d sec14=%d,%d,%d,%d,%04x:%04x",
                 tag, tick_count, driver.call_sequence.size(),
                 driver.text_events.size(), input.mouse_x, input.mouse_y,
                 input.mouse_buttons,
                 (int16_t)m.r2(rs, 0x5D61), (int16_t)m.r2(rs, 0x5D63),
                 (int16_t)m.r2(rs, 0x5D44), (int16_t)m.r2(rs, 0x5D48),
                 (int16_t)m.r2(rs, 0x5D46), (int16_t)m.r2(rs, 0x5D4A),
                 m.r1(rs, 0x5D5B), m.r1(rs, 0x5D5C),
                 (int16_t)m.r2(rs, 0x5D5D), (int16_t)m.r2(rs, 0x5D5F),
                 m.r1(kBase, 0), m.r1(kBase, 1),
                 input.handler_seg, input.handler_off, input.handler_mask,
                 input.handler_calls, m.r1(rs, 0x56F0),
                 m.r1(rs, 0x5BFE), m.r1(rs, 0x5BFF), m.r1(rs, 0x5C00),
                 m.r1(rs, 0x5C01), m.r2(0, 8 * 4 + 2), m.r2(0, 8 * 4),
                 m.r2(0, 9 * 4 + 2), m.r2(0, 9 * 4),
                 secs.c_str(), esc_latch.armed ? 1 : 0,
                 esc_latch_repeats, esc_latch_consumed,
                 esc_latch_expired, last_ifl ? 1 : 0,
                 (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x54),
                 (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x56),
                 (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x58),
                 (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x5A),
                 m.r2((uint16_t)(0x5DE7 + kBase), 0x5E),
                 m.r2((uint16_t)(0x5DE7 + kBase), 0x5C));
        return buf;
    }

    // FALCON_SCRIPT="tick:mouse:x,y,buttons;tick:keydown:scan;"
    // "tick:keyup:scan;tick:key:scan" (key = make then break on
    // the next tick).  Coordinates are game coordinates.
    void parse_script() {
        script_parsed = true;
        const char* v = getenv("FALCON_SCRIPT");
        if (!v) return;
        std::string all = v;
        size_t pos = 0;
        while (pos < all.size()) {
            size_t semi = all.find(';', pos);
            std::string one = all.substr(
                pos, semi == std::string::npos ? semi : semi - pos);
            pos = semi == std::string::npos ? all.size() : semi + 1;
            if (one.empty()) continue;
            ScriptEvent e{0, "", 0, 0, 0, false};
            char kind[32] = {0};
            if (sscanf(one.c_str(), "%u:%31[^:]:%d,%d,%d", &e.tick,
                       kind, &e.a, &e.b, &e.c) >= 2) {
                e.kind = kind;
                script.push_back(e);
            }
        }
    }

    // Far-call the game's registered INT 33h event handler, as a
    // real mouse driver does on move/button events.  The host
    // preserves registers around the call (the handler also saves
    // its own); the game's state variables are what change.
    bool deliver_mouse_handler(Cpu& c, Mem& m, Hle& h,
                               std::string& err) {
        int ev = input.pending_event_mask & input.handler_mask;
        input.pending_event_mask = 0;
        if (!ev || !input.handler_seg) return true;
        uint16_t link = (uint16_t)(input.handler_seg - kBase);
        Runner runner = nullptr;
        uint32_t entry = input.handler_off;
        if (link == 0x0F54) {
            runner = resident_runner;
        } else {
            auto sub = subsegment_runners.end();
            for (auto it = subsegment_runners.begin();
                 it != subsegment_runners.end(); ++it)
                if (it->first <= link &&
                    (sub == subsegment_runners.end() ||
                     it->first > sub->first))
                    sub = it;
            if (sub == subsegment_runners.end() || link >= 0x0F54) {
                err = "mouse handler segment not lifted";
                return false;
            }
            runner = sub->second;
            entry = (uint32_t)(link - sub->first) * 16 +
                    input.handler_off;
        }
        if (!runner) { err = "mouse handler runner missing"; return false; }
        // Cpu is non-copyable (byte-register views); save fields.
        uint16_t sv[13] = {c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp,
                           c.sp, c.cs, c.ds, c.es, c.ss, c.ip};
        bool sf[8] = {c.cf, c.pf, c.af, c.zf, c.sf, c.of, c.df, c.ifl};
        c.push(m, 0xFFFF); c.push(m, 0x0000);  // far return sentinel
        c.ax = (uint16_t)ev;
        c.bx = (uint16_t)input.mouse_buttons;
        c.cx = (uint16_t)(input.mouse_x * 2);
        c.dx = (uint16_t)input.mouse_y;
        c.si = (uint16_t)input.motion_x;
        c.di = (uint16_t)input.motion_y;
        c.cs = input.handler_seg;
        irq_depth++;
        int rc = runner(c, m, h, entry, err);
        irq_depth--;
        input.handler_calls++;
        c.ax = sv[0]; c.bx = sv[1]; c.cx = sv[2]; c.dx = sv[3];
        c.si = sv[4]; c.di = sv[5]; c.bp = sv[6]; c.sp = sv[7];
        c.cs = sv[8]; c.ds = sv[9]; c.es = sv[10]; c.ss = sv[11];
        c.ip = sv[12];
        c.cf = sf[0]; c.pf = sf[1]; c.af = sf[2]; c.zf = sf[3];
        c.sf = sf[4]; c.of = sf[5]; c.df = sf[6]; c.ifl = sf[7];
        if (rc != 0) return false;
        return true;
    }

    // deliver=false while the guest has interrupts off: host input
    // state still changes (polling code sees it, exactly like a
    // real button release during a cli wait loop), but handler /
    // keyboard-IRQ delivery waits until IF is set again.
    bool run_script_events(Cpu& c, Mem& m, Hle& h, std::string& err,
                           bool deliver = true) {
        if (!script_parsed) parse_script();
        last_ifl = c.ifl;
        if (!service_esc_latch(c, m, h, err, deliver)) return false;
        std::vector<ScriptEvent> added;
        for (size_t i = 0; i < script.size(); i++) {
            ScriptEvent& e = script[i];
            if (e.done || tick_count < e.tick) continue;
            e.done = true;
            script_events_done++;
            state_log.push_back(snapshot("before", m));
            if (e.kind == "mouse") {
                input.host_mouse(e.a, e.b, e.c);
                if (deliver &&
                    !deliver_mouse_handler(c, m, h, err)) return false;
            } else if (e.kind == "keydown" || e.kind == "keyup" ||
                       e.kind == "key") {
                uint8_t scan = (uint8_t)(e.kind == "keyup" ? e.a | 0x80
                                                           : e.a);
                key_events_done++;
                if (scan == 0x81 && esc_latch.armed) {
                    // Break held by the latch; service_esc_latch
                    // sends it once the press takes effect.
                } else if (!deliver_scan(scan, c, m, h, err,
                                          deliver)) {
                    return false;
                }
                if (scan == 0x01 && esc_latch_enabled()) {
                    esc_latch.arm(tick_count,
                                  section_load_total,
                                  driver.text_events.size());
                    esc_latch_arms++;
                }
                if (e.kind == "key") {
                    ScriptEvent up{e.tick + 30, "keyup", e.a, 0, 0,
                                   false};
                    added.push_back(up);
                }
            }
            char tag[64];
            snprintf(tag, sizeof(tag), "after-%s", e.kind.c_str());
            state_log.push_back(snapshot(tag, m));
        }
        for (auto& e : added) script.push_back(e);
        return true;
    }

    void load_resident(Mem& m) {
        for (size_t i = 0; i < resident.size(); i++)
            m.m[(kBase << 4) + i] = resident[i];
        for (auto [off, seg] : mz_relocs) {
            uint16_t at = (uint16_t)(seg + kBase);
            m.w2(at, off, (uint16_t)(m.r2(at, off) + kBase));
        }
        install_driver_table(m);
        // A real DOS machine with a mouse driver has a nonzero
        // INT 33h vector; the game's mouse init checks exactly
        // that before calling AX=0000h.  Without it the game
        // honestly falls back to joystick/keyboard.  Host mouse
        // is present by default; FALCON_MOUSE_PRESENT=0 removes
        // the vector to reproduce the no-mouse path.
        const char* mp = getenv("FALCON_MOUSE_PRESENT");
        if (!mp || atoi(mp)) {
            m.w2(0, 0x33 * 4, 0x0033);
            m.w2(0, 0x33 * 4 + 2, 0xF000);
        }
    }

    // Resident driver table CS:0x29C0, 107 slots: sentinel pointers.
    void install_driver_table(Mem& m) {
        uint16_t rs = (uint16_t)(0x0F54 + kBase);
        for (int slot = 0; slot < 107; slot++) {
            m.w2(rs, (uint16_t)(0x29C0 + slot * 4), (uint16_t)slot);
            m.w2(rs, (uint16_t)(0x29C0 + slot * 4 + 2), kDriverSentinel);
        }
    }

    bool load_section(int idx, Mem& m, std::string& err) {
        auto it = sections.find(idx);
        if (it == sections.end()) {
            err = "section " + std::to_string(idx) + " not lifted";
            return false;
        }
        SectionRunner& s = it->second;
        if (s.father > 0 && sections.count(s.father))
            if (!load_section(s.father, m, err)) return false;
        if (s.loaded) return true;
        // same-address sibling eviction
        for (auto& kv : sections)
            if (kv.first != idx && kv.second.link_seg == s.link_seg)
                kv.second.loaded = false;
        uint16_t load_seg = (uint16_t)(s.link_seg + kBase);
        if (getenv("FALCON_SEC5_FLAG_WATCH") && tick_count >= 6000) {
            uint16_t fcs = (uint16_t)(kBase + (getenv("FALCON_SEC5_FCS_OFFSET") ? strtol(getenv("FALCON_SEC5_FCS_OFFSET"),nullptr,0) : 0x1f40));
            fprintf(stderr,
                    "SEC5FLAG load-sec%d tick=%u link=%04x "
                    "pre cs78=%02x cs7a=%02x cs37=%04x cs39=%04x "
                    "cs3f=%04x:%04x\n",
                    idx, tick_count, s.link_seg,
                    m.r1(fcs, 0x78), m.r1(fcs, 0x7a),
                    m.r2(fcs, 0x37), m.r2(fcs, 0x39),
                    m.r2(fcs, 0x41), m.r2(fcs, 0x3f));
        }
        for (size_t j = 0; j < s.pristine.size(); j++)
            m.m[((uint32_t)load_seg << 4) + j] = s.pristine[j];
        if (getenv("FALCON_SEC5_FLAG_WATCH") && tick_count >= 6000) {
            uint16_t fcs = (uint16_t)(kBase + (getenv("FALCON_SEC5_FCS_OFFSET") ? strtol(getenv("FALCON_SEC5_FCS_OFFSET"),nullptr,0) : 0x1f40));
            fprintf(stderr,
                    "SEC5FLAG load-sec%d-done tick=%u "
                    "post cs78=%02x cs7a=%02x cs37=%04x cs39=%04x "
                    "cs3f=%04x:%04x\n",
                    idx, tick_count,
                    m.r1(fcs, 0x78), m.r1(fcs, 0x7a),
                    m.r2(fcs, 0x37), m.r2(fcs, 0x39),
                    m.r2(fcs, 0x41), m.r2(fcs, 0x3f));
        }
        for (auto [off, seg] : s.relocs) {
            uint16_t at = (uint16_t)(seg + kBase);
            m.w2(at, off, (uint16_t)(m.r2(at, off) + kBase));
        }
        s.loaded = true;
        section_load_total++;
        if (section_load_log.size() < 100000)
            section_load_log.push_back(idx);
        return true;
    }

    int call_section(int idx, uint32_t entry, Cpu& c, Mem& m, Hle& h,
                     std::string& err) {
        if (!load_section(idx, m, err)) return -1000;
        SectionRunner& s = sections[idx];
        auto es = s.entry_seg.find(entry);
        uint16_t saved_cs = c.cs;
        c.cs = (uint16_t)((es == s.entry_seg.end() ? s.link_seg
                                                   : es->second) + kBase);
        if (getenv("FALCON_LOADER_WATCH") && idx == 5 && tick_count >= 6000)
            fprintf(stderr, "SEC5IN tick=%u entry=0x%x cs=%04x ip=%04x ds=%04x es=%04x ss=%04x sp=%04x stack=%04x %04x %04x %04x\n",
                    tick_count, entry, c.cs, c.ip, c.ds, c.es, c.ss, c.sp,
                    m.r2(c.ss,c.sp), m.r2(c.ss,(uint16_t)(c.sp+2)),
                    m.r2(c.ss,(uint16_t)(c.sp+4)), m.r2(c.ss,(uint16_t)(c.sp+6)));
        if (getenv("FALCON_SEC2_WATCH") && idx == 2 &&
            tick_count >= 6000)
            fprintf(stderr,
                    "SEC2IN tick=%u entry=0x%x cs=%04x ip=%04x "
                    "ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x "
                    "bp=%04x ds=%04x es=%04x ss=%04x sp=%04x stack=",
                    tick_count, entry, c.cs, c.ip, c.ax, c.bx, c.cx,
                    c.dx, c.si, c.di, c.bp, c.ds, c.es, c.ss, c.sp),
            [&] { for (int i = 0; i < 16; i++)
                      fprintf(stderr, "%04x ",
                              m.r2(c.ss, (uint16_t)(c.sp + 2 * i)));
                  fprintf(stderr, "\n"); }();
        // Instant14 sec2 stack guard (env-gated): decompress
        // workspace 72e3:43aa physically overlaps SS 7207 stack
        // (output chunk writes through the return frame; entry
        // stack is valid, exit stack is briefing text, bp/si/di/ds
        // all 0x4b4b).  Snapshot caller frame at entry; if the
        // section exits via a garbage pc beyond its image after
        // the write callback flushed, restore the caller frame
        // and return through the original far return address
        // (lret 0xc) instead of adjacent-routing into sec5
        // mid-instruction.  Success ax=4 per sec2 0xca8 epilogue
        // (dfb returns 0x306 -> ax=4).
        struct Sec2Snap { uint16_t ip, cs, sp, ss, ds, es, si, di,
                          bp, ax, bx, cx, dx; bool valid;
                          std::vector<uint8_t> stack; } snap{};
        if (getenv("FALCON_SEC2_STACK_GUARD") && idx == 2 &&
            entry == 0xD01 && tick_count >= 6000) {
            snap = {m.r2(c.ss, c.sp),
                    m.r2(c.ss, (uint16_t)(c.sp + 2)), c.sp, c.ss,
                    c.ds, c.es, c.si, c.di, c.bp, c.ax, c.bx, c.cx,
                    c.dx, true, {}};
            // Workspace output overwrites caller frames above
            // the sec2 frame too; snapshot 4 KiB of stack.
            int snap_bytes = 0x1000;
            if (const char* sb = getenv("FALCON_SEC2_SNAP_BYTES"))
                snap_bytes = (int)strtol(sb, nullptr, 0);
            snap.stack.resize(snap_bytes);
            for (int i = 0; i < snap_bytes; i++)
                snap.stack[i] = m.r1(c.ss, (uint16_t)(c.sp + i));
        }
        // Instant22 frame/workspace watch: identify the exact
        // caller words at offsets 24..27 and the physical stack
        // location relative to the dx:ax workspace pointer.
        auto framewatch = [&](const char* when) {
            if (!snap.valid || !getenv("FALCON_SEC2_FRAME_WATCH"))
                return;
            fprintf(stderr,
                    "SEC2FRAME %s tick=%u call=%d ss=%04x sp=%04x "
                    "phys=%05x ax=%04x bx=%04x cx=%04x dx=%04x "
                    "si=%04x di=%04x bp=%04x ds=%04x es=%04x "
                    "workspace=%04x:%04x wphys=%05x words=",
                    when, tick_count, sec2_guard_calls + 1, snap.ss,
                    snap.sp,
                    (unsigned)(((uint32_t)snap.ss << 4) + snap.sp),
                    c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp,
                    c.ds, c.es, snap.dx, snap.ax,
                    (unsigned)(((uint32_t)snap.dx << 4) + snap.ax));
            for (int i = 0; i < 32; i += 2)
                fprintf(stderr, "%02x:%04x/%04x ", i,
                        (unsigned)(snap.stack.size() >= (size_t)i + 2
                            ? snap.stack[i] |
                                  (snap.stack[i + 1] << 8) : 0),
                        m.r2(snap.ss, (uint16_t)(snap.sp + i)));
            fprintf(stderr, "\n");
        };
        framewatch("entry");
        // Instant21: sec5 flight flag/countdown watch.
        // sec5 main entry cs = kBase+0x1f40; cs:[0x78] flag,
        // cs:[0x79] exit code, cs:[0x7a] countdown,
        // cs:[0x37]/cs:[0x39] frame timing words.
        auto flagwatch = [&](const char* when) {
            if (!getenv("FALCON_SEC5_FLAG_WATCH")) return;
            uint16_t fcs = (uint16_t)(kBase + (getenv("FALCON_SEC5_FCS_OFFSET") ? strtol(getenv("FALCON_SEC5_FCS_OFFSET"),nullptr,0) : 0x1f40));
            fprintf(stderr,
                    "SEC5FLAG %s tick=%u idx=%d entry=0x%x "
                    "cs78=%02x cs79=%02x cs7a=%02x cs37=%04x "
                    "cs39=%04x cs3f=%04x:%04x ax=%04x dx=%04x "
                    "cf=%d sp=%04x cs=%04x ip=%04x ds=%04x\n",
                    when, tick_count, idx, entry,
                    m.r1(fcs, 0x78), m.r1(fcs, 0x79),
                    m.r1(fcs, 0x7a), m.r2(fcs, 0x37),
                    m.r2(fcs, 0x39), m.r2(fcs, 0x41),
                    m.r2(fcs, 0x3f), c.ax, c.dx, c.cf, c.sp, c.cs, c.ip, c.ds);
        };
        if (idx == 5 && entry == 0x15c0) flagwatch("entry-in");
        if (snap.valid) flagwatch("sec2-in");
        exec_stack.push_back(idx);
        int rc = s.runner(c, m, h, entry, err);
        exec_stack.pop_back();
        if (idx == 5 && entry == 0x15c0) flagwatch("entry-out");
        if (snap.valid) flagwatch("sec2-out-preguard");
        if (snap.valid && rc == -3) {
            int fsec = -1; unsigned fpc = 0;
            if (sscanf(err.c_str(), "target not lifted sec%d pc=0x%x",
                       &fsec, &fpc) == 2 &&
                fpc >= s.pristine.size()) {
                fprintf(stderr,
                        "SEC2GUARD tick=%u garbage pc=0x%x ax=%04x "
                        "restore ret=%04x:%04x sp=%04x->%04x\n",
                        tick_count, fpc, c.ax, snap.cs, snap.ip,
                        c.sp, (uint16_t)(snap.sp + 16));
                c.ip = snap.ip; c.cs = snap.cs;
                c.sp = (uint16_t)(snap.sp + 16 +
                    (getenv("FALCON_SEC2_GUARD_SP_EXTRA") ? atoi(getenv("FALCON_SEC2_GUARD_SP_EXTRA")) : 0) +
                    ((getenv("FALCON_SEC2_GUARD_SP_EXTRA_SEC5") &&
                      snap.stack.size() >= 24 &&
                      (snap.stack[22] | (snap.stack[23] << 8)) == 0x2740)
                         ? atoi(getenv("FALCON_SEC2_GUARD_SP_EXTRA_SEC5")) : 0));  // ret + 12 arg bytes
                c.ss = snap.ss;
                if (!getenv("FALCON_SEC2_GUARD_MIN")) {
                    c.ds = snap.ds; c.es = snap.es;
                    c.si = snap.si; c.di = snap.di; c.bp = snap.bp;
                    c.bx = snap.bx; c.cx = snap.cx; c.dx = snap.dx;
                }
                flagwatch("guard-pre-restore");
                framewatch("preguard");
                // Instant22 selective restore: snapshot may be
                // larger for diagnosis, but only the necessary
                // far-frame/caller words are written back.
                // FALCON_SEC2_RESTORE_BYTES sets one size;
                // FALCON_SEC2_RESTORE_SEQ=28,24 sets successive
                // guard invocations (last value repeats).
                size_t restore_bytes = snap.stack.size();
                if (const char* rb =
                        getenv("FALCON_SEC2_RESTORE_BYTES"))
                    restore_bytes = (size_t)strtol(rb, nullptr, 0);
                if (const char* seq =
                        getenv("FALCON_SEC2_RESTORE_SEQ")) {
                    std::vector<long> vals;
                    const char* p = seq;
                    while (*p) {
                        char* end = nullptr;
                        long v = strtol(p, &end, 0);
                        if (end == p) break;
                        vals.push_back(v);
                        p = (*end == ',') ? end + 1 : end;
                    }
                    if (!vals.empty()) {
                        size_t k = (size_t)sec2_guard_calls;
                        if (k >= vals.size()) k = vals.size() - 1;
                        restore_bytes = (size_t)vals[k];
                    }
                }
                if (restore_bytes > snap.stack.size())
                    restore_bytes = snap.stack.size();
                fprintf(stderr,
                        "SEC2RESTORE tick=%u call=%d sp=%04x "
                        "restore=%zu snap=%zu word24 snap=%04x "
                        "cur=%04x word26 snap=%04x cur=%04x "
                        "phys24=%05x\n",
                        tick_count, sec2_guard_calls + 1, snap.sp,
                        restore_bytes, snap.stack.size(),
                        snap.stack.size() >= 26
                            ? snap.stack[24] |
                                  (snap.stack[25] << 8) : 0,
                        m.r2(snap.ss, (uint16_t)(snap.sp + 24)),
                        snap.stack.size() >= 28
                            ? snap.stack[26] |
                                  (snap.stack[27] << 8) : 0,
                        m.r2(snap.ss, (uint16_t)(snap.sp + 26)),
                        (unsigned)(((uint32_t)snap.ss << 4) +
                                   snap.sp + 24));
                sec2_guard_calls++;
                for (size_t i = 0; i < restore_bytes; i++)
                    m.w1(snap.ss, (uint16_t)(snap.sp + i),
                         snap.stack[i]);
                framewatch("postrestore");
                flagwatch("guard-post-restore");
                c.ax = 4;
                rc = 0; err.clear();
                // Instant17 guard chain: setting ip/cs to the
                // manager return stub (1a80:0701) is not enough;
                // the far-hook caller resumes at its next
                // instruction and the stub + resident epilogue
                // (pop es/ds/lret in 0f54:7f91) never run, leaving
                // the es/ds frame on the stack (loader pop ds/ret
                // then consume 4c8b/8070).  Emulate the manager
                // stub (pop overlay table entry, lret to it) and
                // then run the resident epilogue entry it returns
                // to, so sp/ds/es end exactly as the original
                // lret 0xc -> manager -> epilogue chain leaves
                // them.  Instant18: default on (Instant17 A/B
                // showed loader returns correctly, no regression);
                // FALCON_SEC2_GUARD_CHAIN=0 disables for A/B.
                if ((!getenv("FALCON_SEC2_GUARD_CHAIN") ||
                     strcmp(getenv("FALCON_SEC2_GUARD_CHAIN"), "0")) &&
                    snap.cs == (uint16_t)(0x1A80 + kBase) &&
                    snap.ip == 0x0701) {
                    uint16_t mgr = (uint16_t)(0x1A80 + kBase);
                    uint16_t tptr = m.r2(mgr, 0x0A70);
                    uint16_t tseg = m.r2(mgr, 0x0A74);
                    uint16_t tbase = m.r2(mgr, 0x0A72);
                    if (tptr >= 6) {
                        uint16_t si = (uint16_t)(tptr - 6);
                        m.w2(mgr, 0x0A70, si);
                        uint16_t eoff = (uint16_t)(tbase + si);
                        uint16_t rip = m.r2(tseg, (uint16_t)(eoff + 2));
                        uint16_t rcs = m.r2(tseg, (uint16_t)(eoff + 4));
                        fprintf(stderr,
                                "SEC2CHAIN tick=%u table ptr=%04x->%04x "
                                "tseg=%04x base=%04x ret=%04x:%04x sp=%04x\n",
                                tick_count, tptr, si, tseg, tbase,
                                rcs, rip, c.sp);
                        c.ip = rip; c.cs = rcs;
                        if (resident_runner &&
                            rcs == (uint16_t)(0x0F54 + kBase)) {
                            std::string err2;
                            int rc2 = resident_runner(c, m, h, rip, err2);
                            fprintf(stderr,
                                    "SEC2CHAIN epi rc=%d err=%s cs=%04x "
                                    "ip=%04x ds=%04x es=%04x sp=%04x\n",
                                    rc2, err2.c_str(), c.cs, c.ip,
                                    c.ds, c.es, c.sp);
                            if (rc2 != 0) { rc = rc2; err = err2; }
                        }
                    }
                }
            }
        }
        if (getenv("FALCON_SEC2_WATCH") && idx == 2 &&
            tick_count >= 6000)
            fprintf(stderr,
                    "SEC2OUT tick=%u entry=0x%x rc=%d err=%s cs=%04x "
                    "ip=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x "
                    "di=%04x bp=%04x ds=%04x es=%04x ss=%04x sp=%04x "
                    "stack=",
                    tick_count, entry, rc, err.c_str(), c.cs, c.ip,
                    c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp, c.ds,
                    c.es, c.ss, c.sp),
            [&] { for (int i = 0; i < 16; i++)
                      fprintf(stderr, "%04x ",
                              m.r2(c.ss, (uint16_t)(c.sp + 2 * i)));
                  fprintf(stderr, "\n"); }();
        // Instant9: original overlay manager reloads a section
        // image when control returns to it after a same-address
        // sibling overlaid it, restoring its pristine data tail
        // (proven: sec30 instact.mis string at 5dc2:022f is
        // zeroed by sec30's own variable array at 5dc2:0220, and
        // only a pristine reload before the Instant setup strcpy
        // makes the filename non-empty).  Env-gated for A/B test.
        if (getenv("FALCON_RELOAD_ON_RETURN") && rc == 0 &&
            !exec_stack.empty()) {
            int parent = exec_stack.back();
            if (sections.count(parent) && !sections[parent].loaded) {
                std::string err2;
                if (load_section(parent, m, err2) &&
                    getenv("FALCON_SRCWATCH"))
                    fprintf(stderr, "RELOAD parent sec%d after sec%d tick=%u\n",
                            parent, idx, tick_count);
            }
        }
        // Instant6 sibling-tail routing (env-gated): same-address
        // siblings overlay only their own image; bytes beyond a
        // small sibling remain the previous larger sibling's tail.
        // A near ret/call to a pc beyond this section's image is
        // therefore tail code of a larger sibling (proven:
        // sec49 briefing returns to sec30 pc=0x6870, beyond
        // sec49's 0x3280 image; only sec30 has that label).
        // Route to a same-link sibling whose dispatch accepts pc;
        // an entry dispatch miss is side-effect free, so trying
        // candidates largest-first is safe.  No pristine reload:
        // memory state must survive.
        if (getenv("FALCON_SIBLING_TAIL")) {
            int cur = idx;
            for (int attempt = 0; attempt < 8 && rc == -3; attempt++) {
                int fsec = -1; unsigned fpc = 0;
                if (sscanf(err.c_str(),
                           "target not lifted sec%d pc=0x%x",
                           &fsec, &fpc) != 2) break;
                if (fpc < sections[cur].pristine.size()) break;
                // Instant11: also adjacent-area targets.  sec2
                // (link 0x1cd3, image 0x11a0) callback pc=0x4b4b
                // is physically sec5-area (link 0x1ded) pc=0x39ab;
                // the host expresses far targets relative to the
                // current section link.  Loaded candidates first
                // (sec5 is loaded on the flight-init path), then
                // largest; entry miss is side-effect free.
                struct Cand { int sec; unsigned pc; bool adjacent; };
                std::vector<Cand> cand;
                for (auto& kv : sections) {
                    if (kv.first == cur) continue;
                    if (kv.second.link_seg ==
                            sections[cur].link_seg &&
                        kv.second.pristine.size() > fpc)
                        cand.push_back({kv.first, fpc, false});
                    else if (kv.second.link_seg >
                                 sections[cur].link_seg) {
                        unsigned delta = (kv.second.link_seg -
                            sections[cur].link_seg) * 16;
                        if (fpc >= delta &&
                            kv.second.pristine.size() > fpc - delta)
                            cand.push_back({kv.first, fpc - delta,
                                            true});
                    }
                }
                std::sort(cand.begin(), cand.end(),
                          [&](const Cand& a, const Cand& b) {
                    if (sections[a.sec].loaded !=
                        sections[b.sec].loaded)
                        return sections[a.sec].loaded;
                    return sections[a.sec].pristine.size() >
                           sections[b.sec].pristine.size(); });
                bool progressed = false;
                for (auto cand_i : cand) {
                    int ci = cand_i.sec;
                    unsigned cpc = cand_i.pc;
                    std::string err2;
                    // Instant9: returning to a larger sibling's
                    // tail reloads that sibling's pristine image
                    // in the original overlay manager (restores
                    // sec30 data-tail strings zeroed by its own
                    // variable arrays).  Default on; set
                    // FALCON_SIBLING_TAIL_RELOAD=0 to reproduce
                    // the Instant8 empty-filename failure.
                    const char* tr = getenv("FALCON_SIBLING_TAIL_RELOAD");
                    // Adjacent-area code is already resident;
                    // reloading would wipe flight-init state.
                    if (!cand_i.adjacent &&
                        (!tr || tr[0] != '0'))
                        load_section(ci, m, err2);
                    c.cs = (uint16_t)(sections[ci].link_seg + kBase);
                    if (getenv("FALCON_CB_WATCH"))
                        fprintf(stderr,
                                "TAILW tick=%u sec%d pc=0x%x -> sec%d "
                                "cpc=0x%x cs=%04x ip=%04x ds=%04x "
                                "es=%04x ax=%04x bx=%04x cx=%04x "
                                "dx=%04x si=%04x di=%04x bp=%04x "
                                "ss=%04x sp=%04x stack=%04x %04x %04x "
                                "%04x %04x %04x ds4ab=%04x:%04x "
                                "ds23b=%04x ds479=%02x\n",
                                tick_count, cur, fpc, ci, cpc, c.cs,
                                c.ip, c.ds, c.es, c.ax, c.bx, c.cx,
                                c.dx, c.si, c.di, c.bp, c.ss, c.sp,
                                m.r2(c.ss, c.sp),
                                m.r2(c.ss, (uint16_t)(c.sp + 2)),
                                m.r2(c.ss, (uint16_t)(c.sp + 4)),
                                m.r2(c.ss, (uint16_t)(c.sp + 6)),
                                m.r2(c.ss, (uint16_t)(c.sp + 8)),
                                m.r2(c.ss, (uint16_t)(c.sp + 10)),
                                m.r2(c.ds, 0x4AD), m.r2(c.ds, 0x4AB),
                                m.r2(c.ds, 0x23B), m.r1(c.ds, 0x479));
                    int rc2 = sections[ci].runner(c, m, h, cpc, err2);
                    int fsec2 = -1; unsigned fpc2 = 0;
                    bool entry_miss = rc2 == -3 &&
                        sscanf(err2.c_str(),
                               "target not lifted sec%d pc=0x%x",
                               &fsec2, &fpc2) == 2 && fpc2 == cpc;
                    if (entry_miss) continue;
                    fprintf(stderr,
                            "SIBLINGTAIL sec%d pc=0x%x -> sec%d rc=%d\n",
                            cur, fpc, ci, rc2);
                    rc = rc2; err = err2; cur = ci;
                    progressed = true;
                    break;
                }
                if (!progressed) break;
            }
        }
        if (rc == 0) c.cs = saved_cs;
        if (rc != 0 && err == "target not lifted") {
            char buf[96];
            snprintf(buf, sizeof(buf),
                     "target not lifted sec%d pc=0x%zx", idx,
                     (size_t)entry);
            err = buf;
        }
        return rc;
    }

    uint8_t autokey_scan() {
        const char* v = getenv("FALCON_AUTOKEY_SCAN");
        return v ? (uint8_t)strtol(v, nullptr, 0) : 0x1C;
    }
    bool deliver_irq(int vec, Cpu& c, Mem& m, Hle& h,
                     std::string& err) {
        ivt_watch(c, m, h, vec == 8 ? "irq8" : "irq9");
        uint16_t off = m.r2(0, (uint16_t)(vec * 4));
        uint16_t seg = m.r2(0, (uint16_t)(vec * 4 + 2));
        if (!seg) return true;
        uint16_t link = (uint16_t)(seg - kBase);
        Runner runner = nullptr;
        if (link == 0x0F54) runner = resident_runner;
        else {
            auto sub = subsegment_runners.find(link);
            if (sub == subsegment_runners.end()) {
                // IVT-faithful delivery only.  The old keyboard
                // bypass (hardcoded resident 0x5C0D) is gone: the
                // IVT 8/9 filename overwrite was a host bug (DOS
                // default DTA modelled as 0000:0000 instead of
                // PSP:0080h; see Hle::ensure_dta), so the vectors
                // the guest installed now survive startup.  A
                // vector into an unlifted segment is dropped and
                // counted, never redirected to a guessed handler.
                irq_dropped_unlifted++;
                // Instant35: resident timer counter cs:0x2b60
                // is incremented by resident IRQ8 handler
                // 0x33d6 and read/cleared by 0x323b/0x326d
                // to scale cs37. Flight phase vector points
                // at unlifted/corrupted segment, host drops
                // every IRQ8, counter stays 0, 0x323b falls
                // back ax=0x100, cs37 low byte 0, div helper
                // 0x12d36 divisor 0. Compensate dropped
                // timer IRQs by advancing the counter, as
                // the resident handler would have.
                if (vec == 8 && !getenv("FALCON_NO_CNT_COMP"))
                    m.w2(0x1754, 0x2b60, (uint16_t)(m.r2(0x1754, 0x2b60) + 1));
                return true;
            }
            runner = sub->second;
        }
        if (!runner) return true;
        if (vec == 8) irq8_delivered++;
        else if (vec == 9) irq9_delivered++;
        // Instant94: formal cnt model.  In flight frames the
        // guest installs IRQ8 = res_676:0x2e0 (link 0x676) via
        // INT 21h AH=25h; that handler sends EOI and chains to
        // the saved old vector, but never increments resident
        // cnt cs:0x2b60, and the saved old vector in host state
        // is a garbage segment, so the chain never reaches the
        // resident 0x33d6 handler that increments cnt.  After
        // 0x326d clears cnt, 0x323b read 0 and returned the
        // ax=0x100 fallback (Instant93).  Model the timer
        // counter the same way as the dropped-IRQ compensation
        // above: every IRQ8 delivered to the res_676 handler
        // also advances resident cnt by one, as the chained
        // resident handler would have on the original machine.
        // FALCON_NO_CNT_COMP=1 disables both compensations
        // for A/B.  This replaces the Instant93 diagnostic
        // FALCON_DT93_POKE seed at 0x323b.
        if (vec == 8 && link == 0x0676 && off == 0x02E0 &&
            !getenv("FALCON_NO_CNT_COMP"))
            m.w2(0x1754, 0x2b60,
                 (uint16_t)(m.r2(0x1754, 0x2b60) + 1));
        uint16_t saved_cs = c.cs, saved_ip = c.ip, saved_sp = c.sp;
        uint16_t saved_flags = c.flags_word();
        c.push(m, saved_flags);
        c.push(m, saved_cs);
        c.push(m, saved_ip);
        c.ifl = false;
        irq_depth++;
        c.cs = seg;
        int rc = runner(c, m, h, off, err);
        irq_depth--;
        if ((vec == 9 && getenv("FALCON_AUTOKEY")) || getenv("FALCON_IRQ_TRACE")) {
            char buf[128];
            snprintf(buf, sizeof(buf),
                     "autokey tick=%u poll=%u scan=%02x vec=%04x:%04x rc=%d err=%s",
                     tick_count, poll_count, scancode, seg, off, rc, err.c_str());
            h.trace.push_back(buf);
        }
        if (rc == -3) {
            c.sp = saved_sp; c.cs = saved_cs; c.ip = saved_ip;
            c.ifl = true; err.clear();
            return true;
        }
        if (rc != 0) return false;
        c.cs = saved_cs; c.ip = saved_ip;
        // NOTE: do not restore SP here.  Slice-8 test showed the
        // timer/keyboard handlers legitimately leave SP changed
        // (startup dies at tick 340 with SP restored), so the
        // Esc stack damage is not a missing SP restore.
        // Synchronous IRQ delivery: the guest handler's iret (or a
        // tail jump to the chained BIOS handler, consumed by the
        // far hook) returns to the interrupted code with its flags,
        // including IF.  Without this, one delivery sampled inside
        // a cli region left IF=0 forever and later keyboard IRQs
        // were queued but never delivered (CONFIG Esc swallow).
        c.set_flags_word(saved_flags);
        return true;
    }

    // Page-flip clock (host timing model, same family as the
    // INT 33h poll clock): long drawing loops in lean-lifted
    // sec29 flip draw pages (driver slots 14/15) per plotted
    // point with no irq_tick site and no INT 33h poll, so host
    // time froze and scripted input never arrived.  Every 100
    // flips advance one host tick and process due script
    // events.  Ordinary menu drawing flips far less than
    // 100/tick, so normal timing barely moves; this is not
    // original-machine timing.
    bool page_flip_clock(int slot, Cpu& c, Mem& m, Hle& h,
                         std::string& err) {
        if (slot != 14 && slot != 15) return true;
        if (++page_flips % 100 != 0 || in_script || irq_depth)
            return true;
        in_script = true;
        tick_count++;
        bool ok = true;
        if (const char* st = getenv("FALCON_STOP_TICKS")) {
            if (tick_count > (uint32_t)atoi(st)) {
                err = "stop ticks (host limit)";
                ok = false;
            }
        }
        if (ok) ok = run_script_events(c, m, h, err, c.ifl);
        if (ok && c.ifl) ok = flush_pending_keys(c, m, h, err);
        if (ok && c.ifl && input.pending_event_mask)
            ok = deliver_mouse_handler(c, m, h, err);
        // Instant2 probe: the Instant Action entry animation
        // loops on slots 14/15 with no irq_tick site, so the
        // guest timer handler never ran and its counter never
        // advanced; only scripted Enter (flushed above) broke
        // the wait.  FALCON_FLIP_IRQ8=n delivers n timer IRQs
        // per flip-clock tick so the wait can finish on guest
        // time alone.  Default 0 keeps the old model for
        // comparison; the count is a host calibration knob,
        // not original-machine timing.
        if (ok && c.ifl) {
            int n = 0;
            if (const char* e = getenv("FALCON_FLIP_IRQ8"))
                n = atoi(e);
            // Instant3: flip IRQs during War Room menu waits
            // disturb squad/theater selection state, so allow
            // arming the flip clock only after a tick (the
            // Instant click), keeping menu timing untouched.
            if (const char* a = getenv("FALCON_FLIP_IRQ8_AFTER_TICK"))
                if (tick_count < (uint32_t)atoi(a)) n = 0;
            for (int i = 0; ok && i < n; i++)
                ok = deliver_irq(8, c, m, h, err);
        }
        in_script = false;
        return ok;
    }

    // Instant2 probe: sampled driver-slot watch.  Logs slot,
    // tick, caller cs:ip and the register contract for the
    // first calls and then every 5000th, so a looping slot's
    // parameters can be read without a raw trace.
    void driver_watch(int slot, Cpu& c) {
        const char* e = getenv("FALCON_DRIVER_WATCH");
        if (!e || atoi(e) != slot) return;
        static uint32_t n = 0;
        n++;
        if (n > 8 && n % 5000 != 0 && tick_count < 34000) return;
        fprintf(stderr,
                "DRIVERWATCH slot=%d n=%u tick=%u from=%04x:%04x "
                "ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x "
                "ds=%04x es=%04x ifl=%d\n",
                slot, n, tick_count, c.cs, c.ip, c.ax, c.bx,
                c.cx, c.dx, c.si, c.di, c.ds, c.es, c.ifl ? 1 : 0);
        fflush(stderr);
    }

    // Wire Hle hooks.  stub_all_far is the differential-test mode:
    // every far call out of a section becomes a boundary double so
    // the section's own logic can be compared against the original
    // bytes under unicorn with identical doubles.
    void wire(Hle& h, bool stub_all_far) {
        h.base = kBase;
        h.ensure_dta();  // DOS default DTA = PSP:0080h, never 0:0
        h.far_hook = [this, &h, stub_all_far](uint16_t seg, uint16_t off,
                                              Cpu& c, Mem& m,
                                              std::string& err) -> int {
            ivt_watch(c, m, h, "far");
            if (seg == 0x0F54 && off == 0x323B && getenv("FALCON_CNT_POKE") && m.r2(0x1754,0x2b60)==0) { m.w2(0x1754,0x2b60,(uint16_t)atoi(getenv("FALCON_CNT_POKE"))); fprintf(stderr,"CNTPOKE tick=%u val=%s\n",tick_count,getenv("FALCON_CNT_POKE")); }
            // Instant92: divisor source for sec5 pc0x12d41
            // div16(cx); helper 0x12d36 pushes ax (divisor),
            // calls resident 3568 for dividend in cx.
            if (getenv("FALCON_DIV92") && seg == 0x0F54 && off == 0x3568 && tick_count >= 30300) {
                fprintf(stderr, "DIV92 tick=%u cs=%04x ip=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x bp=%04x sp=%04x ds=%04x stack=", tick_count, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp, c.sp, c.ds);
                for (int i = 0; i < 0x20; i += 2) fprintf(stderr, " %04x", m.r2(c.ss, (uint16_t)(c.sp + i)));
                fprintf(stderr, " si_f=");
                for (int i = 0; i < 0x20; i += 2) fprintf(stderr, " %04x", m.r2(c.ds, (uint16_t)(c.si + i)));
                fprintf(stderr, " di_f=");
                for (int i = 0; i < 0x20; i += 2) fprintf(stderr, " %04x", m.r2(c.ds, (uint16_t)(c.di + i)));
                fprintf(stderr, "\n");
            }
            // Instant95: idiv16 overflow sec5 pc0xad6e.
            // Object ds4c8b:238a, +14 speed, +60/+6e/+70 from
            // type record; watch at resident 697f calls in
            // flight window, optional diagnostic speed cap
            // FALCON_IDIV95_CAP=n applied at far boundaries
            // from tick30383 (experiment only, not a model).
            if (getenv("FALCON_IDIV95_WATCH") && seg == 0x0F54 && off == 0x697F && tick_count >= 30380) {
                fprintf(stderr, "IDIV95 tick=%u from=%04x:%04x si=%04x f14=%04x f60=%04x f68=%04x f6a=%04x f6c=%04x f6e=%04x f70=%04x type=%02x ds135c=%04x cs39=%04x\n", tick_count, c.cs, c.ip, c.si, m.r2(0x4c8b,0x239e), m.r2(0x4c8b,0x23ea), m.r2(0x4c8b,0x23f2), m.r2(0x4c8b,0x23f4), m.r2(0x4c8b,0x23f6), m.r2(0x4c8b,0x23f8), m.r2(0x4c8b,0x23fa), m.r1(0x4c8b,0x23ff), m.r2(0x4c8b,0x135c), m.r2(0x2740,0x39));
            }
            if (getenv("FALCON_IDIV95_CAP") && tick_count >= 30383) {
                int cap = atoi(getenv("FALCON_IDIV95_CAP"));
                int16_t spd = (int16_t)m.r2(0x4c8b, 0x239e);
                if (spd > cap) {
                    m.w2(0x4c8b, 0x239e, (uint16_t)cap);
                    fprintf(stderr, "IDIV95CAP tick=%u far=%04x:%04x spd=%d->%d\n", tick_count, seg, off, spd, cap);
                }
            }
            // Instant93: dt jump. 326d clears cnt, 323b reads
            // it; cnt==0 -> ax=0x100 fallback, cs37 low byte 0.
            // Log both entries in flight window; optional
            // FALCON_DT93_POKE=n seeds cnt at 323b when 0
            // (host pacing compensation experiment only).
            if (seg == 0x0F54 && (off == 0x323B || off == 0x326D) && tick_count >= 30300) {
                if (getenv("FALCON_DT93_WATCH"))
                    fprintf(stderr, "DT93 tick=%u off=%04x cnt=%04x from=%04x:%04x ivt8=%04x:%04x ifl=%d irq8del=%u dropped=%u\n", tick_count, off, m.r2(0x1754,0x2b60), c.cs, c.ip, m.r2(0,0x22), m.r2(0,0x20), c.ifl, irq8_delivered, irq_dropped_unlifted);
                if (off == 0x323B && getenv("FALCON_DT93_POKE") && m.r2(0x1754,0x2b60)==0) {
                    m.w2(0x1754,0x2b60,(uint16_t)atoi(getenv("FALCON_DT93_POKE")));
                    fprintf(stderr, "DT93POKE tick=%u val=%s\n", tick_count, getenv("FALCON_DT93_POKE"));
                }
            }
            if (getenv("FALCON_CNT_WATCH") && seg == 0x0F54 && (off == 0x323B || off == 0x326D))
                fprintf(stderr, "CNTW tick=%u off=%04x cnt=%04x byte=%02x ivt8=%04x:%04x ifl=%d irq8del=%u dropped=%u\n", tick_count, off, m.r2(0x1754,0x2b60), m.r1(0x1754,0x2b8b), m.r2(0,0x22), m.r2(0,0x20), c.ifl, irq8_delivered, irq_dropped_unlifted);
            // Instant28: guest loader (1a80+base) dispatching the
            // sec5 callback after pristine reload+relocation.
            // Restore live image before callback executes so it
            // sees initialised state, as if no reload happened.
            if (loader_sync_snapshot &&
                c.cs == (uint16_t)(0x1A80 + kBase)) {
                uint32_t tgt = ((uint32_t)seg << 4) + off;
                if (tgt >= loader_sync_base &&
                    tgt < loader_sync_base + 257152) {
                    std::copy(loader_sync_image.begin(),
                              loader_sync_image.end(),
                              m.m.begin() + loader_sync_base + 0x1557);
                    if (!loader_sync_obj.empty())
                        std::copy(loader_sync_obj.begin(),
                                  loader_sync_obj.end(),
                                  m.m.begin() + loader_sync_obj_at);
                    loader_sync_snapshot = false;
                    loader_sync_image.clear();
                    loader_sync_obj.clear();
                    // Instant49 experiment: early DGLOW coord
                    // restore before callback, so flight grid
                    // (tick6692) never sees washed relative
                    // coords at DGROUP+0x20.
                    if (!loader_sync_dglow.empty() &&
                        getenv("FALCON_DGLOW_EARLY")) {
                        uint32_t a = strtoul(getenv("FALCON_DGLOW_EARLY"), nullptr, 16);
                        const char* colon = strchr(getenv("FALCON_DGLOW_EARLY"), ':');
                        uint32_t b = colon ? strtoul(colon + 1, nullptr, 16) : 0x40;
                        if (a < b && b <= loader_sync_dglow.size())
                            std::copy(loader_sync_dglow.begin() + a,
                                      loader_sync_dglow.begin() + b,
                                      m.m.begin() + (0x4c8bu << 4) + a);
                        fprintf(stderr, "DGLOW_EARLY tick=%u %x-%x\n", tick_count, a, b);
                    }
                    if (getenv("FALCON_OBJ_DUMP")) {
                        uint16_t obj = m.r2(0x4c8b, 0x48ba);
                        fprintf(stderr, "OBJDUMP restored obj=%04x", obj);
                        if (getenv("FALCON_TABLE_DUMP")) { for(int e=0;e<16;e++){uint16_t b=0x386f+e*0x5c; fprintf(stderr,"TABLE %s e=%d base=%04x w0=%04x w2=%04x w4=%04x w6=%04x w8=%04x wa=%04x wc=%04x we=%04x w10=%04x\n","restored",e,b,m.r2(0x4c8b,b),m.r2(0x4c8b,b+2),m.r2(0x4c8b,b+4),m.r2(0x4c8b,b+6),m.r2(0x4c8b,b+8),m.r2(0x4c8b,b+0xa),m.r2(0x4c8b,b+0xc),m.r2(0x4c8b,b+0xe),m.r2(0x4c8b,b+0x10));} }

                        for (int i = 0; i < 0x100; i += 2)
                            fprintf(stderr, " %04x", m.r2(0x4c8b, (uint16_t)(obj + i)));
                        fprintf(stderr, "\n");
                    }
                    fprintf(stderr,
                            "LOADER_SYNC restore-before-callback "
                            "tick=%u tgt=%04x:%04x\n",
                            tick_count, seg, off);
                }
            }
            if (const char* poke = getenv("FALCON_POKE8980")) {
                if (tick_count >= 6640 && m.r1(0x8070, 0x8980) == 0) {
                    for (int i = 0; poke[i]; i++)
                        m.w1(0x8070, (uint16_t)(0x8980 + i), poke[i]);
                    m.w1(0x8070, (uint16_t)(0x8980 + strlen(poke)), 0);
                    fprintf(stderr, "POKE8980 diagnostic name=%s name454=%s\n", poke);
                }
            }
            if (getenv("FALCON_BUF8980_WATCH")) {
                static uint32_t last8980 = 0xFFFFFFFF;
                uint32_t cur = m.r1(0x8070, 0x8980) |
                    (m.r1(0x8070, 0x8981) << 8) |
                    (m.r1(0x8070, 0x8982) << 16) |
                    ((uint32_t)m.r1(0x8070, 0x8983) << 24);
                if (cur != last8980) {
                    fprintf(stderr,
                        "BUF8980 tick=%u %08x->%08x far=%04x:%04x from=%04x:%04x ds=%04x es=%04x si=%04x di=%04x\n",
                        tick_count, last8980, cur, seg, off, c.cs, c.ip,
                        c.ds, c.es, c.si, c.di);
                    last8980 = cur;
                }
            }
            // Global far-call budget (FALCON_FAR_BUDGET): loops
            // that bounce between sections never reach the
            // per-invocation step limit or irq_tick, because each
            // nested runner resets its local step counter.
            if (const char* fb = getenv("FALCON_FAR_BUDGET")) {
                if (++far_call_total > (size_t)atol(fb)) {
                    err = "step limit (far-call budget)";
                    return -1;
                }
            }
            if (stub_all_far) {
                h.log_far(seg, off, c);
                auto it = h.stub_ax.find(((uint32_t)seg << 16) | off);
                c.ax = it == h.stub_ax.end() ? 0 : it->second;
                c.sp = (uint16_t)(c.sp + 4);  // consume far return
                return 1;
            }
            if (depth >= kMaxDepth) {
                err = "menu far-call depth limit";
                return -1;
            }
            far_counts[((uint32_t)seg << 16) | off]++;
            // Instant27: log far calls in a tick window
            // (FALCON_FAR_WATCH=lo:hi) to trace the sec5 reload.
            if (const char* fw = getenv("FALCON_FAR_WATCH")) {
                unsigned lo, hi;
                if (sscanf(fw, "%u:%u", &lo, &hi) == 2 &&
                    tick_count >= lo && tick_count <= hi)
                    fprintf(stderr,
                            "FARW tick=%u far=%04x:%04x from=%04x:%04x "
                            "ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x "
                            "es=%04x sp=%04x stack=%04x %04x %04x %04x\n",
                            tick_count, seg, off, c.cs, c.ip, c.ax,
                            c.bx, c.cx, c.dx, c.ds, c.es, c.sp,
                            m.r2(c.ss, c.sp),
                            m.r2(c.ss, (uint16_t)(c.sp + 2)),
                            m.r2(c.ss, (uint16_t)(c.sp + 4)),
                            m.r2(c.ss, (uint16_t)(c.sp + 6)));
            }
            // Instant26: divisor word cs37 = m.r2(0x2740,0x37)
            // (ds=link 0x1f40) sampled at every far call; log
            // changes with the flight-interface candidates.
            if (getenv("FALCON_CS37_WATCH")) {
                // Instant26 diagnostic poke only (not a fix):
                // FALCON_CS37_POKE=tick:value restores divisor.
                if (const char* pk = getenv("FALCON_CS37_POKE")) {
                    static bool poked = false;
                    unsigned pt; unsigned pv;
                    if (!poked && sscanf(pk, "%u:%x", &pt, &pv) == 2 &&
                        tick_count >= pt) {
                        m.w2(0x2740, 0x37, (uint16_t)pv);
                        m.w2(0x2740, 0x39, 0x19);
                        poked = true;
                        fprintf(stderr,
                                "CS37POKE tick=%u value=%04x\n",
                                tick_count, pv);
                    }
                }
                static uint32_t last37 = 0xFFFFFFFF;
                static uint32_t lastds[3] = {0xFFFFFFFF, 0xFFFFFFFF,
                                             0xFFFFFFFF};
                uint32_t cur37 = m.r2(0x2740, 0x37) |
                                 (m.r2(0x2740, 0x39) << 16);
                uint32_t curds[3] = {
                    (uint32_t)(m.r2(0x4c8b, 0x20) |
                               (m.r2(0x4c8b, 0x22) << 16)),
                    (uint32_t)(m.r2(0x4c8b, 0x24) |
                               (m.r2(0x4c8b, 0x26) << 16)),
                    (uint32_t)(m.r2(0x4c8b, 0x28) |
                               (m.r2(0x4c8b, 0x2a) << 16))};
                if (cur37 != last37 || curds[0] != lastds[0] ||
                    curds[1] != lastds[1] || curds[2] != lastds[2]) {
                    fprintf(stderr,
                        "CS37 tick=%u far=%04x:%04x from=%04x:%04x "
                        "cs37=%04x cs39=%04x ds20=%08x ds24=%08x "
                        "ds28=%08x cs78=%02x cs7a=%02x\n",
                        tick_count, seg, off, c.cs, c.ip,
                        m.r2(0x2740, 0x37), m.r2(0x2740, 0x39),
                        curds[0], curds[1], curds[2],
                        m.r1(0x2740, 0x78), m.r1(0x2740, 0x7a));
                    last37 = cur37;
                    lastds[0] = curds[0]; lastds[1] = curds[1];
                    lastds[2] = curds[2];
                }
            }
            // Instant33 deferred table restore: restoring at
            // callback (tick6690) breaks re-init (text 46,
            // div b=206 tick30362); restore just before the
            // first flight frame update loop instead.
            if (!loader_sync_table.empty() && tick_count >= 30000) {
                // Instant37: snapshot table had all 16 entries
                // populated (+6 object ptrs); restoring only e0
                // left e14/e15 active with +6=0, flight update
                // ran si=0 and divided by [si+0x30]=0 (sec5
                // pc0xb817). Restore whole table deferred, same
                // timing as own-entry restore. Env restores the
                // old own-only behaviour for comparison.
                std::copy(loader_sync_table.begin(),
                          loader_sync_table.begin() + 0x5c,
                          m.m.begin() + (0x4c8bu << 4) + 0x386f);
                // Whole-table restore breaks the tick30362 frame
                // (stale snapshot fields, div overflow b=206).
                // Post-reload init reactivates e14/e15 but never
                // rewrites +6; restore only those two +6 object
                // pointers from snapshot.
                if (!getenv("FALCON_TABLE_RESTORE_OWN_ONLY"))
                    for (int e = 14; e < 16; e++) {
                        size_t off = (size_t)e * 0x5c + 6;
                        std::copy(loader_sync_table.begin() + off,
                                  loader_sync_table.begin() + off + 2,
                                  m.m.begin() + (0x4c8bu << 4) + 0x386f + off);
                    }
                if (!loader_sync_objfull.empty()) { uint16_t o=m.r2(0x4c8b,0x48ba); std::copy(loader_sync_objfull.begin(),loader_sync_objfull.end(),m.m.begin()+(0x4c8bu<<4)+o); loader_sync_objfull.clear(); }
                // Instant43: entry template sources (e0 seg47e8
                // src28f4) were washed by pristine reload; first
                // frame copy (sec5 pc0xedde, 9 words) overwrites
                // own obj+0..+0x10 with zeros (coords/fuel), speed
                // decays to 0, sec5 pc0x90c5 div by [obj+0x4c]=0.
                if (!loader_sync_src.empty() && !getenv("FALCON_NO_SRC_RESTORE")) {
                    for (size_t i = 0; i + 22 <= loader_sync_src.size(); i += 22) {
                        uint16_t sg = loader_sync_src[i] | (loader_sync_src[i+1] << 8);
                        uint16_t so = loader_sync_src[i+2] | (loader_sync_src[i+3] << 8);
                        std::copy(loader_sync_src.begin() + i + 4,
                                  loader_sync_src.begin() + i + 22,
                                  m.m.begin() + ((uint32_t)sg << 4) + so);
                    }
                    fprintf(stderr, "SRC_RESTORE deferred tick=%u entries=%zu\n", tick_count, loader_sync_src.size() / 22);
                }
                loader_sync_src.clear();
                if (!loader_sync_amo.empty()) { std::copy(loader_sync_amo.begin(), loader_sync_amo.end(), m.m.begin() + (0x6157u << 4) + 0x1d); loader_sync_amo.clear(); }
                if (!loader_sync_bear.empty() && !getenv("FALCON_NO_BEAR_RESTORE")) { if (getenv("FALCON_BEAR_WHOLE_RESTORE")) std::copy(loader_sync_bear.begin(), loader_sync_bear.end(), m.m.begin() + (0x5dc0u << 4) + 0xdc); else { std::copy(loader_sync_bear.begin()+4, loader_sync_bear.begin()+10, m.m.begin() + (0x5dc0u << 4) + 0xe0); if (getenv("FALCON_BEAR_WP_RESTORE")) std::copy(loader_sync_bear.begin()+0x2d, loader_sync_bear.begin()+0x30, m.m.begin() + (0x5dc0u << 4) + 0x109); } fprintf(stderr,"BEAR_RESTORE deferred tick=%u ptr=%02x%02x:%02x%02x wp=%02x %02x %02x\n",tick_count,loader_sync_bear[5],loader_sync_bear[4],loader_sync_bear[7],loader_sync_bear[6],loader_sync_bear[0x2d],loader_sync_bear[0x2e],loader_sync_bear[0x2f]); }
                loader_sync_bear.clear();
                if (!loader_sync_wp.empty() && getenv("FALCON_WP_RESTORE")) { std::copy(loader_sync_wp.begin(), loader_sync_wp.end(), m.m.begin() + (0x5dc0u << 4)); fprintf(stderr,"WP_RESTORE deferred tick=%u\n",tick_count); }
                // Instant45: waypoint objects stride 0x3a in
                // 5dc0 (0068,00a2,00dc,...); pristine reload
                // zeroes every +4/+6 coord ptr and +2d wp
                // ptr/index, not just obj dc. Whole 0x4000
                // restore regresses; restore only those
                // fields where snapshot ptr seg=47e8 and
                // current ptr is zero.
                if (!loader_sync_wp.empty() && getenv("FALCON_WP_SELECTIVE")) { int n=0; uint32_t selmax=getenv("FALCON_WP_SEL_MAX")?strtoul(getenv("FALCON_WP_SEL_MAX"),nullptr,16):0x4000; int selmode=getenv("FALCON_WP_SEL_MODE")?atoi(getenv("FALCON_WP_SEL_MODE")):0; for (uint32_t off=0x2e; off+0x30<loader_sync_wp.size() && off<=selmax; off+=0x3a) { uint16_t sg=loader_sync_wp[off+4]|(loader_sync_wp[off+5]<<8); uint16_t cur=m.r2(0x5dc0,(uint16_t)(off+4))|m.r2(0x5dc0,(uint16_t)(off+6)); if (sg==0x47e8 && !cur) { if(selmode!=1) std::copy(loader_sync_wp.begin()+off+4, loader_sync_wp.begin()+off+10, m.m.begin()+(0x5dc0u<<4)+off+4); if(selmode!=2) std::copy(loader_sync_wp.begin()+off+0x2d, loader_sync_wp.begin()+off+0x30, m.m.begin()+(0x5dc0u<<4)+off+0x2d); n++; } } fprintf(stderr,"WP_SELECTIVE deferred tick=%u objects=%d\n",tick_count,n); }
                if (!loader_sync_bearcoord.empty() && getenv("FALCON_BEAR_COORD_RESTORE") && !getenv("FALCON_WP_LATE")) { std::copy(loader_sync_bearcoord.begin(), loader_sync_bearcoord.end(), m.m.begin()+(0x47e8u<<4)+0x2eea); fprintf(stderr,"BEAR_COORD_RESTORE deferred tick=%u\n",tick_count); }
                if (!loader_sync_wp.empty() && getenv("FALCON_WP_TABLE_RESTORE") && !getenv("FALCON_WP_LATE")) { uint32_t a=atoi(getenv("FALCON_WP_TABLE_RESTORE")); std::copy(loader_sync_wp.begin()+a, loader_sync_wp.end(), m.m.begin()+(0x5dc0u<<4)+a); fprintf(stderr,"WP_TABLE_RESTORE deferred tick=%u from=%x\n",tick_count,a); }
                if (!getenv("FALCON_WP_LATE")) loader_sync_wp.clear();
                if (!loader_sync_local.empty()) { std::copy(loader_sync_local.begin(), loader_sync_local.begin()+16, m.m.begin() + (0x5dc0u << 4) + 0x60); std::copy(loader_sync_local.begin()+16, loader_sync_local.end(), m.m.begin() + (0x5dc0u << 4) + 0x3970); loader_sync_local.clear(); }
                if (!loader_sync_cs0.empty()) { fprintf(stderr, "CS0_RESTORE deferred tick=%u cs0=%02x%02x cs2=%02x%02x\n", tick_count, loader_sync_cs0[0], loader_sync_cs0[1], loader_sync_cs0[2], loader_sync_cs0[3]); std::copy(loader_sync_cs0.begin(), loader_sync_cs0.end(), m.m.begin() + loader_sync_base + 0xd720); loader_sync_cs0.clear(); }
                if (!loader_sync_basis.empty() && !getenv("FALCON_NO_BASIS_RESTORE")) { fprintf(stderr, "BASIS_RESTORE deferred tick=%u basis=%02x%02x%02x%02x %02x%02x%02x%02x\n", tick_count, loader_sync_basis[0],loader_sync_basis[1],loader_sync_basis[2],loader_sync_basis[3],loader_sync_basis[4],loader_sync_basis[5],loader_sync_basis[6],loader_sync_basis[7]); std::copy(loader_sync_basis.begin(), loader_sync_basis.end(), m.m.begin() + loader_sync_base + 0x1d5fe); loader_sync_basis.clear(); }
                if (!loader_sync_owncoord.empty() && !getenv("FALCON_NO_SECTOR_RESTORE")) { std::copy(loader_sync_owncoord.begin(), loader_sync_owncoord.end(), m.m.begin() + (0x47e8u << 4) + 0x28f4); if (loader_sync_sectorkey >= 0) m.w1(0x5dc0, 0xa, (uint8_t)loader_sync_sectorkey); fprintf(stderr, "SECTOR_RESTORE deferred tick=%u key=%02x grid=%04x,%04x\n", tick_count, loader_sync_sectorkey, m.r2(0x09a3,0x84), m.r2(0x09a3,0x86)); loader_sync_owncoord.clear(); loader_sync_sectorkey = -1; }
                if (!loader_sync_coord.empty() && getenv("FALCON_COORD_SEG_RESTORE")) { std::copy(loader_sync_coord.begin(), loader_sync_coord.end(), m.m.begin() + (0x47e8u << 4) + 0x2000); fprintf(stderr, "COORD_SEG_RESTORE deferred tick=%u\n", tick_count); }
                if (!loader_sync_dglow.empty() && getenv("FALCON_DGLOW_RESTORE")) { uint32_t a=strtoul(getenv("FALCON_DGLOW_RESTORE"),nullptr,16); uint32_t b=getenv("FALCON_DGLOW_END")?strtoul(getenv("FALCON_DGLOW_END"),nullptr,16):0x40; fprintf(stderr, "DGLOW_CUR tick=%u", tick_count); for (int i=0;i<0x40;i+=2) fprintf(stderr, " %04x", m.r2(0x4c8b,(uint16_t)i)); fprintf(stderr, "\n"); std::copy(loader_sync_dglow.begin()+a, loader_sync_dglow.begin()+b, m.m.begin() + (0x4c8bu << 4) + a); fprintf(stderr, "DGLOW_RESTORE deferred tick=%u %x-%x\n", tick_count, a, b); }
                loader_sync_table.clear();
                fprintf(stderr, "TABLE_RESTORE deferred tick=%u\n", tick_count);
            }

            // Instant45 late waypoint restore: after early
            // frame tick30362, before tick30365 transform.
            if (getenv("FALCON_WP_LATE") && tick_count>=30363 && !loader_sync_wp.empty()) {
                int n=0; uint32_t selmax=getenv("FALCON_WP_SEL_MAX")?strtoul(getenv("FALCON_WP_SEL_MAX"),nullptr,16):0x4000;
                for (uint32_t off=0x2e; off+0x30<loader_sync_wp.size() && off<=selmax; off+=0x3a) { uint16_t sg=loader_sync_wp[off+4]|(loader_sync_wp[off+5]<<8); uint16_t cur=m.r2(0x5dc0,(uint16_t)(off+4))|m.r2(0x5dc0,(uint16_t)(off+6)); if (sg==0x47e8 && !cur) { std::copy(loader_sync_wp.begin()+off+4, loader_sync_wp.begin()+off+10, m.m.begin()+(0x5dc0u<<4)+off+4); std::copy(loader_sync_wp.begin()+off+0x2d, loader_sync_wp.begin()+off+0x30, m.m.begin()+(0x5dc0u<<4)+off+0x2d); n++; } if (sg==0x47e8 && getenv("FALCON_COORD_RESTORE")) { uint16_t co=loader_sync_wp[off+6]|(loader_sync_wp[off+7]<<8); if (co>=0x2000 && co+8<=0x4000) std::copy(loader_sync_coord.begin()+co-0x2000, loader_sync_coord.begin()+co-0x2000+8, m.m.begin()+(0x47e8u<<4)+co); if (!m.r2(0x5dc0,(uint16_t)(off+0x2d))) std::copy(loader_sync_wp.begin()+off+0x2d, loader_sync_wp.begin()+off+0x30, m.m.begin()+(0x5dc0u<<4)+off+0x2d); } }
                if (getenv("FALCON_WP_TABLE_RESTORE")) { uint32_t a=atoi(getenv("FALCON_WP_TABLE_RESTORE")); uint32_t e=getenv("FALCON_WP_TABLE_END")?strtoul(getenv("FALCON_WP_TABLE_END"),nullptr,16):loader_sync_wp.size(); std::copy(loader_sync_wp.begin()+a, loader_sync_wp.begin()+e, m.m.begin()+(0x5dc0u<<4)+a); }
                if (!loader_sync_bearcoord.empty() && getenv("FALCON_BEAR_COORD_RESTORE")) std::copy(loader_sync_bearcoord.begin(), loader_sync_bearcoord.end(), m.m.begin()+(0x47e8u<<4)+0x2eea);
                fprintf(stderr,"WP_LATE tick=%u objects=%d\n",tick_count,n); if(getenv("FALCON_WP_DUMP")){auto dump=[&](const char*tag,uint16_t off,int len){fprintf(stderr,"WPDUMP2 late-%s %04x:",tag,off); for(int i=0;i<len;i++) fprintf(stderr," %02x",m.r1(0x5dc0,(uint16_t)(off+i))); fprintf(stderr,"\n");}; dump("globals",0x60,0x10); dump("local3970",0x3970,0x10); fprintf(stderr,"WPDUMP2 sectorptr %04x:%04x data:",m.r2(0x5dc0,0x3970),m.r2(0x5dc0,0x3972)); for(int i=0;i<512;i++) fprintf(stderr," %02x",m.r1(m.r2(0x5dc0,0x3970),(uint16_t)(m.r2(0x5dc0,0x3972)+i))); fprintf(stderr,"\n"); for(uint16_t o:{0xa2,0xdc,0x116,0x150}) dump("obj",o,0x3a); dump("table",0x2190,0xc0);}
                loader_sync_wp.clear(); loader_sync_bearcoord.clear();
            }
            // Instant44: bearing entry 456b/445a/43d3/44e8 watch.
            if (getenv("FALCON_BEAR_WATCH") && seg == 0x0F54 && (off==0x456B||off==0x445A||off==0x43D3||off==0x44E8)) {
                fprintf(stderr,"BEARW tick=%u far=%04x from=%04x:%04x ds=%04x si=%04x es=%04x di=%04x ax=%04x bx=%04x cx=%04x dx=%04x scoord=%04x %04x %04x %04x %04x %04x dcoord=%04x %04x %04x %04x %04x %04x stack=%04x %04x %04x %04x %04x %04x %04x %04x\n",tick_count,off,c.cs,c.ip,c.ds,c.si,c.es,c.di,c.ax,c.bx,c.cx,c.dx,
                m.r2(c.ds,c.si),m.r2(c.ds,(uint16_t)(c.si+2)),m.r2(c.ds,(uint16_t)(c.si+4)),m.r2(c.ds,(uint16_t)(c.si+6)),m.r2(c.ds,(uint16_t)(c.si+8)),m.r2(c.ds,(uint16_t)(c.si+10)),
                m.r2(c.es,c.di),m.r2(c.es,(uint16_t)(c.di+2)),m.r2(c.es,(uint16_t)(c.di+4)),m.r2(c.es,(uint16_t)(c.di+6)),m.r2(c.es,(uint16_t)(c.di+8)),m.r2(c.es,(uint16_t)(c.di+10)),
                m.r2(c.ss,c.sp),m.r2(c.ss,(uint16_t)(c.sp+2)),m.r2(c.ss,(uint16_t)(c.sp+4)),m.r2(c.ss,(uint16_t)(c.sp+6)),m.r2(c.ss,(uint16_t)(c.sp+8)),m.r2(c.ss,(uint16_t)(c.sp+10)),m.r2(c.ss,(uint16_t)(c.sp+12)),m.r2(c.ss,(uint16_t)(c.sp+14)));
            }
            // Instant49: grid si source. res_1a3 entry 1805
            // (init, si=0x20) / 49b5 (flight, si=0x14) and the
            // si=0x20 calls 3032/30d2 just before flight grid.
            if (getenv("FALCON_GRID_WATCH") && seg == 0x01A3 &&
                (off==0x1805||off==0x49B5||off==0x3032||off==0x30D2)) {
                fprintf(stderr,"GRIDW tick=%u far=%04x from=%04x:%04x ds=%04x si=%04x coord=%04x %04x %04x %04x dglow=",
                    tick_count,off,c.cs,c.ip,c.ds,c.si,
                    m.r2(c.ds,c.si),m.r2(c.ds,(uint16_t)(c.si+2)),
                    m.r2(c.ds,(uint16_t)(c.si+4)),m.r2(c.ds,(uint16_t)(c.si+6)));
                for (int i=0;i<16;i++) fprintf(stderr,"%04x ",m.r2(0x4c8b,(uint16_t)(2*i)));
                fprintf(stderr,"grid=%04x,%04x key=%02x\n",m.r2(0x09a3,0x84),m.r2(0x09a3,0x86),m.r1(0x5dc0,0xa));
            }
            // Instant89 host compensation test (env-gated):
            // snapshot flight buffer+0 12000B after tick3074
            // transfer, restore before copy1 (tick6567).
            if (getenv("FALCON_BUF89_RESTORE")) {
                static std::vector<uint8_t> buf89;
                static bool buf89_done = false;
                if (buf89.empty() && tick_count >= 3075) {
                    buf89.assign(m.m.begin() + (0x8070u << 4),
                                 m.m.begin() + (0x8070u << 4) + 12000);
                    int valid = 0;
                    for (int i = 0; i < 256; i++)
                        if (m.r2(0x8070, (uint16_t)(2*i)) != 0xffff) valid++;
                    fprintf(stderr, "BUF89_SNAP tick=%u valid=%d ent0=%04x ent5a=%04x ent78=%04x\n",
                            tick_count, valid, m.r2(0x8070,0), m.r2(0x8070,0xb4), m.r2(0x8070,0xf0));
                }
                {
                    uint32_t dst = (uint32_t)atoi(getenv("FALCON_BUF89_RESTORE"));
                    uint32_t when = dst >= 60016 ? 6641 : (dst ? 6639 : 6566);
                    if (!buf89.empty() && !buf89_done && tick_count >= when) {
                        buf89_done = true;
                        fprintf(stderr, "BUF89_RESTORE tick=%u dst=%u before ent0=%04x ent5a=%04x\n",
                                tick_count, dst, m.r2(0x8070,(uint16_t)dst), m.r2(0x8070,(uint16_t)(dst+0xb4)));
                        std::copy(buf89.begin(), buf89.end(),
                                  m.m.begin() + (0x8070u << 4) + dst);
                    }
                }
            }
            // Instant90: other overwritten buffer regions.
            // Hash layout regions at key ticks; restore only
            // len bytes (89 restored 12000 at ea70, overshoot
            // past 4800 table into following regions).
            if (getenv("FALCON_BUF90_HASH")) {
                static const uint32_t bounds[] = {0,4800,8000,14400,21000,24000,28800,35200,37000,38000,48000,50000,60016,64816,72016};
                static const unsigned marks[] = {3075,3136,3200,6559,6566,6639,6641,6700,30350};
                static size_t mi = 0;
                if (mi < 9 && tick_count >= marks[mi]) {
                    fprintf(stderr, "BUF90HASH tick=%u", tick_count);
                    for (int r = 0; r < 14; r++) {
                        uint32_t hsh = 2166136261u; int nz = 0;
                        for (uint32_t i = bounds[r]; i < bounds[r+1]; i++) {
                            uint8_t b = m.m[(0x8070u << 4) + i];
                            hsh = (hsh ^ b) * 16777619u; if (b) nz++;
                        }
                        fprintf(stderr, " [%u-%u %08x nz%d]", bounds[r], bounds[r+1], hsh, nz);
                    }
                    fprintf(stderr, "\n"); mi++;
                }
            }
            if (getenv("FALCON_BUF90_RESTORE")) {
                static std::vector<uint8_t> buf90;
                static bool buf90_done = false;
                unsigned blen = 4800, btick = 6641; uint32_t bdst = 60016;
                sscanf(getenv("FALCON_BUF90_RESTORE"), "%u:%u:%u", &blen, &btick, &bdst);
                if (buf90.empty() && tick_count >= 3075)
                    buf90.assign(m.m.begin() + (0x8070u << 4),
                                 m.m.begin() + (0x8070u << 4) + 12000);
                bool setter = (seg == 0x0F54 && off == 0x7577 &&
                               c.cs == 0x2740 && c.ip == 0x4E58 &&
                               tick_count >= 6600 && tick_count <= 6700);
                if (!buf90.empty() && !buf90_done &&
                    (btick ? tick_count >= btick : setter)) {
                    buf90_done = true;
                    fprintf(stderr, "BUF90_RESTORE tick=%u len=%u dst=%u setter=%d ent0=%04x ent5a=%04x ent78=%04x\n",
                            tick_count, blen, bdst, setter ? 1 : 0,
                            m.r2(0x8070,(uint16_t)bdst),
                            m.r2(0x8070,(uint16_t)(bdst+0xb4)),
                            m.r2(0x8070,(uint16_t)(bdst+0xf0)));
                    std::copy(buf90.begin(), buf90.begin() + blen,
                              m.m.begin() + (0x8070u << 4) + bdst);
                }
            }
            // Instant91: transfer tail (buffer+4800..12000)
            // consumers. Snapshot 12000B at tick3075; modes:
            // 1=ea70 4800 + tail7200->28800 @6641
            // 2=tail only @6641  3=full12000->24000 @6639
            // 4=ea70+tail @6700  5=ea70+tail @30000
            if (getenv("FALCON_BUF91")) {
                static std::vector<uint8_t> buf91;
                static bool buf91_done = false;
                int mode = atoi(getenv("FALCON_BUF91"));
                if (buf91.empty() && tick_count >= 3075) {
                    buf91.assign(m.m.begin() + (0x8070u << 4),
                                 m.m.begin() + (0x8070u << 4) + 12000);
                    fprintf(stderr, "BUF91_SNAP tick=%u tailnz=", tick_count);
                    for (int r = 0; r < 18; r++) {
                        int nz = 0;
                        for (int i = 0; i < 400; i++)
                            if (buf91[4800 + r*400 + i]) nz++;
                        fprintf(stderr, "%d ", nz);
                    }
                    fprintf(stderr, "\nBUF91_TAILHEAD");
                    for (int i = 0; i < 32; i += 2)
                        fprintf(stderr, " %04x", buf91[4800+i] | (buf91[4801+i] << 8));
                    fprintf(stderr, "\n");
                }
                unsigned when = mode==3 ? 6639 : mode==4 ? 6700 :
                                mode==5 ? 30000 : 6641;
                if (!buf91.empty() && !buf91_done && tick_count >= when) {
                    buf91_done = true;
                    if (mode == 3) {
                        std::copy(buf91.begin(), buf91.end(),
                                  m.m.begin() + (0x8070u << 4) + 24000);
                    } else {
                        if (mode != 2)
                            std::copy(buf91.begin(), buf91.begin() + 4800,
                                      m.m.begin() + (0x8070u << 4) + 60016);
                        std::copy(buf91.begin() + 4800, buf91.end(),
                                  m.m.begin() + (0x8070u << 4) + 28800);
                    }
                    fprintf(stderr, "BUF91_RESTORE tick=%u mode=%d\n",
                            tick_count, mode);
                }
            }
            // Instant50: sector reload destination state.
            // 5dc0 key/64/66, sector ptr 3970/3972, table
            // entries al=0/5a/78 at ptr, count bytes at
            // ptr+entry. Log on change in init/flight windows.
            if (getenv("FALCON_SECTOR_WATCH") &&
                ((tick_count>=6550&&tick_count<=6700)||
                 (tick_count>=30350&&tick_count<=30370))) {
                uint16_t ps=m.r2(0x5dc0,0x3970), po=m.r2(0x5dc0,0x3972);
                uint32_t cur[10]={m.r1(0x5dc0,0xa),m.r2(0x5dc0,0x64),
                    m.r2(0x5dc0,0x66),ps,po,
                    m.r2(ps,po),m.r2(ps,(uint16_t)(po+0xb4)),
                    m.r2(ps,(uint16_t)(po+0xf0)),
                    m.r1(0x8070,0xea70),m.r1(0x8070,0xeb60)};
                static uint32_t lastsec[10]={0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff,0xffffffff};
                bool ch=false; for(int i=0;i<10;i++) if(cur[i]!=lastsec[i])ch=true;
                if(ch){fprintf(stderr,"SECTORW tick=%u far=%04x:%04x from=%04x:%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x ds=%04x es=%04x key=%02x d64=%04x d66=%04x ptr=%04x:%04x ent0=%04x ent5a=%04x ent78=%04x ea70=%02x eb60=%02x grid=%04x,%04x stack=%04x %04x %04x %04x %04x %04x %04x %04x\n",tick_count,seg,off,c.cs,c.ip,c.ax,c.bx,c.cx,c.dx,c.si,c.di,c.ds,c.es,cur[0],cur[1],cur[2],ps,po,cur[5],cur[6],cur[7],cur[8],cur[9],m.r2(0x09a3,0x84),m.r2(0x09a3,0x86),m.r2(c.ss,c.sp),m.r2(c.ss,(uint16_t)(c.sp+2)),m.r2(c.ss,(uint16_t)(c.sp+4)),m.r2(c.ss,(uint16_t)(c.sp+6)),m.r2(c.ss,(uint16_t)(c.sp+8)),m.r2(c.ss,(uint16_t)(c.sp+10)),m.r2(c.ss,(uint16_t)(c.sp+12)),m.r2(c.ss,(uint16_t)(c.sp+14))); for(int i=0;i<10;i++)lastsec[i]=cur[i];}
            }
            // Instant32: own-object watch. DGROUP=0x4c8b,
            // obj=ds:[0x48ba]; +0x14 feeds +0x4c divisor.
            if (getenv("FALCON_OBJ_WATCH") && tick_count >= 6000) {
                uint16_t obj = m.r2(0x4c8b, 0x48ba);
                static uint32_t lastobj[8] = {0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF,0xFFFFFFFF};
                uint32_t cur[8] = {obj, m.r2(0x4c8b,(uint16_t)(obj+0xc)), m.r2(0x4c8b,(uint16_t)(obj+0xe)), m.r2(0x4c8b,(uint16_t)(obj+0x10)), m.r2(0x4c8b,(uint16_t)(obj+0x14)), m.r2(0x4c8b,(uint16_t)(obj+0x4c)), m.r2(0x4c8b,(uint16_t)(obj+0xca)), (uint32_t)(m.r1(0x4c8b,0x82c) | (m.r1(0x4c8b,(uint16_t)(obj+0xd4))<<8) | (m.r2(0x2740,0x27)<<16))};
                bool ch=false; for(int i=0;i<8;i++) if(cur[i]!=lastobj[i]) ch=true; if (tick_count>=30000) ch=true;
                if (ch) { fprintf(stderr,"OBJW tick=%u far=%04x:%04x from=%04x:%04x obj=%04x c=%04x e=%04x f10=%04x f14=%04x f4c=%04x fca=%04x ds82c=%02x fd4=%02x cs27=%04x cs29=%04x\n",tick_count,seg,off,c.cs,c.ip,obj,cur[1],cur[2],cur[3],cur[4],cur[5],cur[6],m.r1(0x4c8b,0x82c),m.r1(0x4c8b,(uint16_t)(obj+0xd4)),m.r2(0x2740,0x27),m.r2(0x2740,0x29)); for(int i=0;i<8;i++) lastobj[i]=cur[i]; }
            }
            if (getenv("FALCON_TBL_WATCH") && tick_count >= 6600 && (tick_count < 30350 || getenv("FALCON_TBL_TRACE"))) {
                static uint16_t lasttbl[8]={0xffff,0xffff,0xffff,0xffff,0xffff,0xffff,0xffff,0xffff};
                bool ch=false; uint16_t cur[8];
                for(int i=0;i<8;i++){cur[i]= i<4?m.r2(0x6157,(uint16_t)(0x1d+2*i)):m.r2(0x5dc0,(uint16_t)(0x3970+2*(i-4))); if(cur[i]!=lasttbl[i])ch=true;}
                if(ch || (getenv("FALCON_TBL_TRACE") && tick_count>=30350)){fprintf(stderr,"TBLW tick=%u far=%04x:%04x from=%04x:%04x tbl=",tick_count,seg,off,c.cs,c.ip);
                for(int i=0;i<8;i++){fprintf(stderr,"%04x ",cur[i]);lasttbl[i]=cur[i];} fprintf(stderr,"\n");}
            }
            // Instant34: sec5 pc0x1df3a ja self if count byte
            // ds:[si]>0x28 (assert trap, not a wait). Log the
            // table lookup far calls feeding it.
            if (getenv("FALCON_LOOP_WATCH") && tick_count >= 30000 &&
                ((seg == 0x3BE9 && (off == 0x8E || off == 0xCE)) ||
                 (seg == 0x01A3 && (off == 0x3309 || off == 0x0D00)))) {
                fprintf(stderr, "LOOPW tick=%u far=%04x:%04x from=%04x:%04x ax=%04x bx=%04x cx=%04x si=%04x di=%04x ds=%04x es=%04x stack=%04x %04x %04x %04x tbl=",
                    tick_count, seg, off, c.cs, c.ip, c.ax, c.bx, c.cx, c.si, c.di, c.ds, c.es,
                    m.r2(c.ss,c.sp), m.r2(c.ss,(uint16_t)(c.sp+2)), m.r2(c.ss,(uint16_t)(c.sp+4)), m.r2(c.ss,(uint16_t)(c.sp+6)));
                for (int i=0;i<16;i++) fprintf(stderr,"%04x ",m.r2(c.ds,(uint16_t)(0x1d+2*i)));
                fprintf(stderr,"ds_si=%02x %02x %02x %02x ent=",m.r1(c.ds,c.si),m.r1(c.ds,(uint16_t)(c.si+1)),m.r1(c.ds,(uint16_t)(c.si+2)),m.r1(c.ds,(uint16_t)(c.si+3)));
                for (int i=0;i<16;i++){uint16_t e=m.r2(c.ds,(uint16_t)(0x1d+2*i)); fprintf(stderr,"%04x:%02x ",e, e==0xffff?0:m.r1(c.ds,(uint16_t)(e+0x1d)));}
                fprintf(stderr," d3970=%04x d3972=%04x d64=%04x d66=%04x da=%02x\n",m.r2(0x5dc0,0x3970),m.r2(0x5dc0,0x3972),m.r2(0x5dc0,0x64),m.r2(0x5dc0,0x66),m.r1(0x5dc0,0xa));
            }
            if (getenv("FALCON_DS_WATCH") && tick_count >= 6000 &&
                c.cs >= (uint16_t)(0x1DED + kBase) &&
                c.cs < (uint16_t)(0x5CB5 + kBase)) {
                uint32_t pc5 = (uint32_t)(c.cs - kBase - 0x1DED) * 16 + c.ip;
                if (pc5 >= 0x3400 && pc5 < 0x3900) {
                    fprintf(stderr, "DSW tick=%u pc=%05x far=%04x:%04x ds=%04x es=%04x ss=%04x sp=%04x ax=%04x bx=%04x cx=%04x dx=%04x stack=", tick_count, pc5, seg, off, c.ds, c.es, c.ss, c.sp, c.ax, c.bx, c.cx, c.dx);
                    for (int i=0;i<12;i++) fprintf(stderr,"%04x ",m.r2(c.ss,(uint16_t)(c.sp+2*i)));
                    fprintf(stderr,"es478=%02x\n", m.r1(c.es,0x478));
                }
            }
            // Instant9 probe: sec30 Instant setup writes the
            // mission filename (instact.mis/.les at 5dc2:022f/041d)
            // via far 39d3:0dcd from sec30 pc 0x1e1a, destination
            // far ptr [6869:1520]+0x2bc0.  Log that call and any
            // far call issued from sec30 setup range, with stack.
            if (getenv("FALCON_INSTACT_WATCH") &&
                ((seg == 0x39D3 && off == 0x0DCD) ||
                 (c.cs == (uint16_t)(0x567B + kBase) &&
                  c.ip >= 0x1B00 && c.ip < 0x2900) ||
                 (c.cs >= (uint16_t)(0x1DED + kBase) &&
                  c.cs < (uint16_t)(0x5CB5 + kBase) &&
                  ((uint32_t)(c.cs - kBase - 0x1DED) * 16 + c.ip) >= 0x1E00 &&
                  ((uint32_t)(c.cs - kBase - 0x1DED) * 16 + c.ip) < 0x2200))) {
                fprintf(stderr,
                    "INSTACTWATCH tick=%u far=%04x:%04x from=%04x:%04x "
                    "ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x "
                    "ds=%04x es=%04x stack=%04x %04x %04x %04x %04x %04x "
                    "flag6869_0=%04x dstptr=%04x:%04x buf8980=%02x%02x df=%d buf2bc0=%02x%02x%02x%02x src65c2=%02x%02x%02x%02x\n",
                    tick_count, seg, off, c.cs, c.ip, c.ax, c.bx,
                    c.cx, c.dx, c.si, c.di, c.ds, c.es,
                    m.r2(c.ss, c.sp), m.r2(c.ss, (uint16_t)(c.sp + 2)),
                    m.r2(c.ss, (uint16_t)(c.sp + 4)),
                    m.r2(c.ss, (uint16_t)(c.sp + 6)),
                    m.r2(c.ss, (uint16_t)(c.sp + 8)),
                    m.r2(c.ss, (uint16_t)(c.sp + 10)),
                    m.r2((uint16_t)(0x6869 + kBase), 0),
                    m.r2((uint16_t)(0x6869 + kBase), 0x1522),
                    m.r2((uint16_t)(0x6869 + kBase), 0x1520),
                    m.r1(0x8070, 0x8980), m.r1(0x8070, 0x8981),
                    c.df ? 1 : 0,
                    m.r1(0x8070, 0x2BC0), m.r1(0x8070, 0x2BC1),
                    m.r1(0x8070, 0x2BC2), m.r1(0x8070, 0x2BC3),
                    m.r1(0x65C2, 0x022F), m.r1(0x65C2, 0x0230),
                    m.r1(0x65C2, 0x0231), m.r1(0x65C2, 0x0232));
                fflush(stderr);
            }
            if (getenv("FALCON_SRCWATCH")) {
                static uint32_t last_src = 0xFFFFFFFF;
                uint32_t cur_src = m.r1(0x65C2, 0x022F) |
                    (m.r1(0x65C2, 0x0230) << 8) |
                    (m.r1(0x65C2, 0x0231) << 16) |
                    ((uint32_t)m.r1(0x65C2, 0x0232) << 24);
                if (cur_src != last_src) {
                    fprintf(stderr, "SRCWATCH tick=%u far=%04x:%04x from=%04x:%04x src=%08x\n",
                            tick_count, seg, off, c.cs, c.ip, cur_src);
                    last_src = cur_src;
                }
            }
            if (getenv("FALCON_LIST_WATCH") && seg == 0x0F54 &&
                off == 0x5634 && tick_count >= 3000) {
                static int list_watch_n = 0;
                if (list_watch_n < 24 || list_watch_n % 5000 == 0)
                    fprintf(stderr,
                            "LISTWATCH n=%d tick=%u from=%04x:%04x "
                            "ax=%04x bx=%04x cx=%04x dx=%04x si=%04x "
                            "di=%04x ds=%04x es=%04x sp=%04x "
                            "stack=%04x %04x %04x %04x %04x %04x "
                            "sec14=%d,%d,%d,%d text=%zu\n",
                            list_watch_n, tick_count, c.cs, c.ip,
                            c.ax, c.bx, c.cx, c.dx, c.si, c.di,
                            c.ds, c.es, c.sp, m.r2(c.ss, c.sp),
                            m.r2(c.ss, (uint16_t)(c.sp + 2)),
                            m.r2(c.ss, (uint16_t)(c.sp + 4)),
                            m.r2(c.ss, (uint16_t)(c.sp + 6)),
                            m.r2(c.ss, (uint16_t)(c.sp + 8)),
                            m.r2(c.ss, (uint16_t)(c.sp + 10)),
                            (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x54),
                            (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x56),
                            (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x58),
                            (int16_t)m.r2((uint16_t)(0x5DE7 + kBase), 0x5A),
                            driver.text_events.size());
                list_watch_n++;
            }
            last_far.push_back({seg, off});
            // Instant13: callback/state-machine watch.  Far calls
            // into the sec5 area (link 0x1DED..0x567B) with the
            // loader-state words from the caller's DS/ES.
            if (getenv("FALCON_CB_WATCH") && seg >= 0x1C00 &&
                seg < 0x6000 && tick_count >= 6000)
                fprintf(stderr,
                        "CBW tick=%u far=%04x:%04x from=%04x:%04x "
                        "ds=%04x es=%04x ax=%04x bx=%04x "
                        "ds23b=%04x ds451=%02x ds479=%02x "
                        "ds4ab=%04x:%04x es23b=%04x es478=%02x\n",
                        tick_count, seg, off, c.cs, c.ip, c.ds, c.es,
                        c.ax, c.bx, m.r2(c.ds, 0x23B), m.r1(c.ds, 0x451),
                        m.r1(c.ds, 0x479), m.r2(c.ds, 0x4AD),
                        m.r2(c.ds, 0x4AB), m.r2(c.es, 0x23B),
                        m.r1(c.es, 0x478));
            if (getenv("FALCON_SEC2_WATCH") && tick_count >= 6000 &&
                c.cs == (uint16_t)(0x1CD3 + kBase)) {
                static int sec2far_n = 0;
                if (sec2far_n < 8 || sec2far_n % 200 == 0)
                    fprintf(stderr,
                            "SEC2FAR n=%d tick=%u far=%04x:%04x "
                            "from=%04x:%04x ax=%04x bx=%04x cx=%04x "
                            "dx=%04x si=%04x di=%04x bp=%04x ds=%04x "
                            "es=%04x ss=%04x sp=%04x stack=%04x %04x "
                            "%04x %04x %04x %04x\n",
                            sec2far_n, tick_count, seg, off, c.cs,
                            c.ip, c.ax, c.bx, c.cx, c.dx, c.si, c.di,
                            c.bp, c.ds, c.es, c.ss, c.sp,
                            m.r2(c.ss, c.sp),
                            m.r2(c.ss, (uint16_t)(c.sp + 2)),
                            m.r2(c.ss, (uint16_t)(c.sp + 4)),
                            m.r2(c.ss, (uint16_t)(c.sp + 6)),
                            m.r2(c.ss, (uint16_t)(c.sp + 8)),
                            m.r2(c.ss, (uint16_t)(c.sp + 10)));
                sec2far_n++;
            }
            if (getenv("FALCON_SEC2_WATCH") && tick_count >= 6000 &&
                seg == 0x1A80 && (off == 0x1593 || off == 0x1589))
                fprintf(stderr,
                        "SEC2VEC tick=%u far=%04x:%04x from=%04x:%04x "
                        "ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x "
                        "bp=%04x ds=%04x es=%04x ss=%04x sp=%04x stack=",
                        tick_count, seg, off, c.cs, c.ip, c.ax, c.bx,
                        c.cx, c.dx, c.si, c.di, c.bp, c.ds, c.es, c.ss,
                        c.sp),
                [&] { for (int i = 0; i < 20; i++)
                          fprintf(stderr, "%04x ",
                                  m.r2(c.ss, (uint16_t)(c.sp + 2 * i)));
                      fprintf(stderr, "\n"); }();
            if (getenv("FALCON_EXIT_WATCH") && tick_count > 1900)
                fprintf(stderr, "FARWATCH tick=%u far %04x:%04x "
                        "from %04x:%04x depth=%d ax=%04x bx=%04x\n",
                        tick_count, seg, off, c.cs, c.ip, depth,
                        c.ax, c.bx);
            if (getenv("FALCON_EXIT_WATCH") &&
                ((seg == 0x0084 && off == 0x0013) ||
                 (seg == 0x0F54 && (off == 0x6799 || off == 0x678D ||
                                    off == 0x7D9F))))
                fprintf(stderr, "EXITWATCH tick=%u far %04x:%04x "
                        "from %04x:%04x depth=%d ptr29f8=%04x:%04x "
                        "ptr29fc=%04x:%04x\n",
                        tick_count, seg, off, c.cs, c.ip, depth,
                        m.r2((uint16_t)(0x0F54 + kBase), 0x29FA),
                        m.r2((uint16_t)(0x0F54 + kBase), 0x29F8),
                        m.r2((uint16_t)(0x0F54 + kBase), 0x29FE),
                        m.r2((uint16_t)(0x0F54 + kBase), 0x29FC));
            if (last_far.size() > 24)
                last_far.erase(last_far.begin());
            if (seg == 0x0F54 && off == 0x2EBB && getenv("FALCON_REOPEN_CLOSED")) {
                static std::map<int, std::string> closed_names;
                if (c.bx == 0x08) {
                    auto cit = h.vfs.handles.find(c.ax);
                    if (cit != h.vfs.handles.end())
                        closed_names[c.ax] = cit->second.name;
                } else if ((c.bx == 0x0A || c.bx == 0x0E) &&
                           !h.vfs.handles.count(c.ax) &&
                           closed_names.count(c.ax)) {
                    fprintf(stderr, "REOPEN tick=%u h=%d name=%s bx=%04x\n",
                            tick_count, c.ax, closed_names[c.ax].c_str(), c.bx);
                    h.vfs.handles[c.ax] = {closed_names[c.ax], 0, false};
                }
            }
            if (getenv("FALCON_LOADER_WATCH") && seg == 0x01A3 && tick_count >= 6000)
                fprintf(stderr, "FAR1A3 tick=%u off=%04x from=%04x:%04x ds=%04x es=%04x sp=%04x\n",
                        tick_count, off, c.cs, c.ip, c.ds, c.es, c.sp);
            if (getenv("FALCON_HANDLER_WATCH") && seg == 0x5DE7) {
                fprintf(stderr, "HANDLER tick=%u %04x:%04x from %04x:%04x ds=%04x ax=%04x bx=%04x sp=%04x\n",
                        tick_count, seg, off, c.cs, c.ip, c.ds, c.ax, c.bx, c.sp);
                fflush(stderr);
            }
            // Resident DOS dispatch open/create: log the name so
            // entry identification can use data files actually read.
            if (seg == 0x0F54 && off == 0x2EBB && getenv("FALCON_DOS_WATCH") && (tick_count >= 6000 || c.cs == 0x25ED))
                { fprintf(stderr, "DOSW tick=%u from=%04x:%04x ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x es=%04x ss=%04x sp=%04x ds478=%02x ds479=%02x es478=%02x ds0=%04x stack=",
                        tick_count, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.ds, c.es, c.ss, c.sp,
                        m.r1(c.ds,0x478), m.r1(c.ds,0x479), m.r1(c.es,0x478), m.r2(c.ds,0));
                  for (int i=0;i<10;i++) fprintf(stderr,"%04x ",m.r2(c.ss,(uint16_t)(c.sp+2*i)));
                  fprintf(stderr," name=%s name454=%s\n",
                        Vfs::upper(m.cstr(c.ds, c.dx)).c_str(), Vfs::upper(m.cstr(c.ds, 0x454)).c_str()); }
            if (seg == 0x0F54 && off == 0x2EBB &&
                ((c.ax >> 8) == 0x3C || (c.ax >> 8) == 0x3D)) {
                file_log.push_back(Vfs::upper(m.cstr(c.ds, c.dx)));
                if (getenv("FALCON_FILE_WATCH")) {
                    fprintf(stderr, "FILEOPEN tick=%u ah=%02x name=%s buf8980=%02x%02x%02x%02x\n",
                            tick_count, c.ax >> 8, file_log.back().c_str(),
                            m.r1(0x8070, 0x8980), m.r1(0x8070, 0x8981),
                            m.r1(0x8070, 0x8982), m.r1(0x8070, 0x8983));
                    if (getenv("FALCON_EMPTYNAME_WATCH") &&
                        (file_log.back().empty() || tick_count >= 6640)) {
                        fprintf(stderr,
                            "FILEOPEN2 tick=%u from=%04x:%04x ds=%04x dx=%04x "
                            "ax=%04x bx=%04x cx=%04x si=%04x di=%04x bp=%04x "
                            "ss=%04x sp=%04x stack=",
                            tick_count, c.cs, c.ip, c.ds, c.dx, c.ax, c.bx,
                            c.cx, c.si, c.di, c.bp, c.ss, c.sp);
                        for (int i = 0; i < 12; i++)
                            fprintf(stderr, "%04x ",
                                    m.r2(c.ss, (uint16_t)(c.sp + 2*i)));
                        fprintf(stderr, "buf=");
                        for (int i = 0; i < 64; i++) {
                            uint8_t b = m.r1(c.ds, (uint16_t)(c.dx + i));
                            fprintf(stderr, "%02x", b);
                        }
                        fprintf(stderr, " bufasc=");
                        for (int i = 0; i < 64; i++) {
                            uint8_t b = m.r1(c.ds, (uint16_t)(c.dx + i));
                            fputc(b >= 32 && b < 127 ? b : '.', stderr);
                        }
                        fprintf(stderr, "\n");
                        if (getenv("FALCON_SEGSCAN") && tick_count >= 6640 &&
                            file_log.back().empty()) {
                            fprintf(stderr, "SEGSCAN ds=%04x strings:", c.ds);
                            for (int off = 0; off < 0x10000; off++) {
                                int len = 0;
                                while (off + len < 0x10000) {
                                    uint8_t b = m.r1(c.ds, (uint16_t)(off + len));
                                    if (b < 32 || b >= 127) break;
                                    len++;
                                }
                                if (len >= 5) {
                                    fprintf(stderr, " %04x=", off);
                                    for (int i = 0; i < len; i++)
                                        fputc(m.r1(c.ds, (uint16_t)(off + i)), stderr);
                                    off += len;
                                }
                            }
                            fprintf(stderr, "\n");
                            // nonzero ranges
                            fprintf(stderr, "SEGSCAN nonzero:");
                            int start = -1;
                            for (int off = 0; off <= 0x10000; off++) {
                                bool nz = off < 0x10000 &&
                                    m.r1(c.ds, (uint16_t)off) != 0;
                                if (nz && start < 0) start = off;
                                if (!nz && start >= 0) {
                                    if (off - start >= 16)
                                        fprintf(stderr, " %04x-%04x", start, off - 1);
                                    start = -1;
                                }
                            }
                            fprintf(stderr, "\n");
                        }
                    }
                    fflush(stderr);
                }
            }
            // Slice-5 table watch: keyboard dispatch 0x5889 takes
            // DS:BX = handler-offset table, DS:DI = count+keys
            // from its caller; dump both so the table base and
            // filler can be identified from the call site.
            if (c.cs == 0x2740 && tick_count >= 6500 &&
                getenv("FALCON_SEC5_FAR_WATCH")) {
                static int far_n = 0;
                if (++far_n <= 100000)
                    fprintf(stderr,
                        "SEC5FAR n=%d tick=%u from=%04x:%04x to=%04x:%04x "
                        "ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x cs78=%02x cs7a=%02x cs37=%04x cs39=%04x\n",
                        far_n, tick_count, c.cs, c.ip, seg, off,
                        c.ax, c.bx, c.cx, c.dx, c.ds, m.r1(0x2740,0x78), m.r1(0x2740,0x7a), m.r2(0x2740,0x37), m.r2(0x2740,0x39));
            }
            // Instant24: all far calls after tick gate, with
            // ds:[0x28] interpolation state (ds=0x4c8b in flight).
            if (getenv("FALCON_DS28_WATCH") &&
                tick_count >= (uint32_t)atoi(getenv("FALCON_DS28_WATCH"))) {
                static int d28_n = 0;
                if ((off == 0x1ba6 || off == 0x59a1) && seg == 0x0f54) {
                    fprintf(stderr, "OBJFLAGS tick=%u off=%04x", tick_count, off);
                    for (int i = 0; i < 16; i++) {
                        uint16_t si = (uint16_t)(0x386f + i * 0x5c);
                        fprintf(stderr, " %d:%02x/%02x/%04x", i,
                                m.r1(0x4c8b, (uint16_t)(si + 8)),
                                m.r1(0x4c8b, (uint16_t)(si + 0x10)),
                                m.r2(0x4c8b, si));
                    }
                    fprintf(stderr, "\n");
                }
                if (++d28_n <= 20000)
                    fprintf(stderr,
                        "DS28FAR n=%d tick=%u from=%04x:%04x to=%04x:%04x "
                        "ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x "
                        "ds28=%04x%04x ds45f=%02x ds20=%04x%04x ds24=%04x%04x cs78=%02x cs7a=%02x\n",
                        d28_n, tick_count, c.cs, c.ip, seg, off,
                        c.ax, c.bx, c.cx, c.dx, c.ds,
                        m.r2(0x4c8b,0x2a), m.r2(0x4c8b,0x28),
                        m.r1(0x4c8b,0x45f),
                        m.r2(0x4c8b,0x22), m.r2(0x4c8b,0x20),
                        m.r2(0x4c8b,0x26), m.r2(0x4c8b,0x24),
                        m.r1(0x2740,0x78), m.r1(0x2740,0x7a));
            }
            if (seg == 0x0F54 && off == 0x572D &&
                getenv("FALCON_SEC5_LOOP_WATCH")) {
                static int loop_n = 0;
                if (++loop_n % 500 == 1 || loop_n > 7350)
                    fprintf(stderr,
                        "SEC5LOOP n=%d tick=%u from=%04x:%04x ds=%04x "
                        "cs78=%02x cs79=%02x cs7a=%02x cs37=%04x "
                        "cs39=%04x cs3f=%04x:%04x ax=%04x bx=%04x\n",
                        loop_n, tick_count, c.cs, c.ip, c.ds,
                        m.r1(0x2740,0x78), m.r1(0x2740,0x79),
                        m.r1(0x2740,0x7a), m.r2(0x2740,0x37),
                        m.r2(0x2740,0x39), m.r2(0x2740,0x41),
                        m.r2(0x2740,0x3f), c.ax, c.bx);
            }
            if (seg == 0x0F54 && off == 0x5889 &&
                getenv("FALCON_TABLE_WATCH")) {
                int cnt = m.r1(c.ds, c.di);
                fprintf(stderr,
                        "TABLECALL tick=%u from=%04x:%04x ds=%04x "
                        "bx=%04x di=%04x ax=%04x cnt=%d keys=",
                        tick_count, c.cs, c.ip, c.ds, c.bx, c.di,
                        c.ax, cnt);
                for (int i = 0; i < cnt && i < 64; i++)
                    fprintf(stderr, "%02x ", m.r1(c.ds, c.di + 1 + i));
                fprintf(stderr, "vals=");
                for (int i = 0; i < cnt && i < 64; i++)
                    fprintf(stderr, "%04x ", m.r2(c.ds, c.bx + 2 * i));
                fprintf(stderr, "\n");
                fflush(stderr);
            }
            {
                char buf[128];
                snprintf(buf, sizeof(buf),
                         "far %04x:%04x from %04x:%04x ax=%04x bx=%04x cx=%04x "
                         "dx=%04x ds=%04x es=%04x ss=%04x sp=%04x bp=%04x",
                         seg, off, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.ds, c.es, c.ss, c.sp, c.bp);
                if (h.trace.size() < 2000000) h.trace.push_back(buf);
                ivt_last_event = std::string(buf) + " dta=" +
                    Hle::hexn(h.dta_seg, 4) + ":" +
                    Hle::hexn(h.dta_off, 4);
                if (seg == 0x0F54 && off == 0x2EBB &&
                    (c.bx == 0x10 || c.bx == 0x12 ||
                     ((c.ax >> 8) == 0x3C || (c.ax >> 8) == 0x3D)))
                    ivt_last_event += " file=" +
                        Vfs::upper(m.cstr(c.ds, c.dx));
            }
            // FALCON_AUTOKEY_UNTIL_TICK stops the intro-dismiss
            // autokey once the War Room is reached, so scripted
            // keyboard tests are not polluted by it.
            const char* aut = getenv("FALCON_AUTOKEY_UNTIL_TICK");
            if (getenv("FALCON_AUTOKEY") && seg == 0 && off == 0x16C &&
                !irq_depth &&
                (!aut || tick_count < (uint32_t)atoi(aut))) {
                // Keyboard IRQ1 can arrive while the game polls;
                // tick-based delivery alone misses the wait loop
                // (its runner is already near the step limit).
                if (++poll_count % 200 == 0) {
                    scancode = autokey_scan();
                    if (!deliver_irq(9, c, m, h, err)) return -1;
                }
            }
            // Instant36 diagnostic: sample far calls after OBJECTS
            // open to locate the post-seed loop (env-gated).
            if (getenv("FALCON_FAR_SAMPLE") && tick_count >= 31452) {
                static uint32_t sample_count = 0;
                if (++sample_count % 200000 == 0)
                    fprintf(stderr, "FARSAMPLE n=%u tick=%u far=%04x:%04x from=%04x:%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x ds=%04x es=%04x sp=%04x\n",
                            sample_count, tick_count, seg, off, c.cs, c.ip,
                            c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.ds, c.es, c.sp);
            }
            // Instant37 diagnostic: trace si near the sec5
            // divide-by-zero (env-gated, tick window from env).
            if (const char* sw = getenv("FALCON_SI_WATCH")) {
                unsigned lo = (unsigned)atoi(sw);
                if (tick_count >= lo)
                    fprintf(stderr, "SIW tick=%u far=%04x:%04x from=%04x:%04x ax=%04x bx=%04x si=%04x di=%04x ds=%04x sp=%04x\n",
                            tick_count, seg, off, c.cs, c.ip, c.ax, c.bx, c.si, c.di, c.ds, c.sp);
            }
            // Instant7: host time must advance inside far-call
            // poll loops (flight briefing wait: resident 0x5957
            // keyboard-matrix poll + 0x598F mouse poll via far
            // 0:0x16C).  Lifted steps reset per runner invocation,
            // so the steps%5000 irq_tick almost never fires there
            // and the script timeline freezes (tick stuck 6644,
            // scripted key at 12000 never arrives).  With
            // FALCON_FARCALL_TICK=N, every N far calls advance one
            // host tick through the same irq_hook as irq_tick.
            if (const char* ft = getenv("FALCON_FARCALL_TICK")) {
                int n = atoi(ft);
                const char* fa = getenv("FALCON_FARCALL_TICK_AFTER");
                if (n > 0 &&
                    (!fa || tick_count >= (uint32_t)atoi(fa)) &&
                    ++farcall_count % (uint32_t)n == 0) {
                    // The wait loop runs nested inside IRQ delivery
                    // (irq_depth > 0), where irq_hook returns early
                    // without advancing time; advance the script
                    // timeline directly here.  No extra IRQ8 burst:
                    // the guest is already inside its timer path.
                    tick_count++;
                    if (!run_script_events(c, m, h, err, c.ifl))
                        return -1;
                    if (c.ifl && !flush_pending_keys(c, m, h, err))
                        return -1;
                }
            }
            if (seg >= 0xF000) {
                // Chained old BIOS handler (timer/keyboard chain):
                // reached by tail jump or pushf+lcall, so the stack
                // holds an iret frame (ip, cs, flags); pop all 6
                // bytes, registers preserved.
                c.sp = (uint16_t)(c.sp + 6);
                return 1;
            }
            uint16_t sp_entry = c.sp;
            auto consume_if_needed = [&]() {
                if (c.sp == sp_entry) c.sp = (uint16_t)(c.sp + 4);
            };
            struct Guard {
                int& d;
                Guard(int& d_) : d(d_) { d++; }
                ~Guard() { d--; }
            } guard(depth);
            if (seg == driver_link()) {
                driver_watch(off, c);
                bool ok = driver.dispatch_regs(off, c, m, err);
                if (ok) consume_if_needed();
                if (ok && !page_flip_clock(off, c, m, h, err))
                    return -1;
                return ok ? 1 : -1;
            }
            // Far call into the loaded VGRAPH driver image: the
            // offset is a header entry offset; slot = its index
            // (proven by the driver49 installation-chain trace).
            if (h.driver_load_seg &&
                (uint16_t)(seg + kBase) == h.driver_load_seg) {
                for (size_t slot = 0; slot < h.driver_entries.size();
                     slot++)
                    if (h.driver_entries[slot] == off) {
                        driver_watch((int)slot, c);
                        bool ok = driver.dispatch_regs((uint16_t)slot, c,
                                                       m, err);
                        if (ok) consume_if_needed();
                        if (ok && !page_flip_clock((int)slot, c, m, h,
                                                   err))
                            return -1;
                        return ok ? 1 : -1;
                    }
                err = "driver entry offset not in header";
                return -1;
            }
            uint32_t lin = (uint32_t)seg * 16 + off;
            auto st = stubs.find(lin);
            if (st != stubs.end()) {
                auto [sec, entry, eseg] = st->second;
                if (!sections.count(sec)) {
                    char buf[128];
                    snprintf(buf, sizeof(buf),
                             "farhook stub-unlifted %04x:%04x sec=%d",
                             seg, off, sec);
                    h.trace.push_back(buf);
                    return 0;  // honest gate
                }
                sections[sec].entry_seg[entry] = eseg;
                int rc = call_section(sec, entry, c, m, h, err);
                if (rc == 0) consume_if_needed();
                return rc == 0 ? 1 : -1;
            }
            // Subsegment alias routing: far target seg may be an
            // alias inside a lifted subsegment (e.g. 0xF4F:0 inside
            // res_be7).  Pick largest link seg <= target seg.
            auto sub = subsegment_runners.end();
            for (auto it = subsegment_runners.begin();
                 it != subsegment_runners.end(); ++it)
                if (it->first <= seg &&
                    (sub == subsegment_runners.end() ||
                     it->first > sub->first))
                    sub = it;
            // res_1a80 (startup segment) sits above resident;
            // its alias range is 0x1A80..0x1CD3.
            bool sub_ok = sub != subsegment_runners.end() &&
                (seg < 0x0F54 ||
                 (sub->first == 0x1A80 && seg < 0x1CD3));
            if (sub_ok) {
                uint16_t saved_cs = c.cs;
                c.cs = (uint16_t)(seg + kBase);
                uint32_t entry = (uint32_t)(seg - sub->first) * 16 + off;
                int rc = sub->second(c, m, h, entry, err);
                if (rc != 0) {
                    char buf[200];
                    snprintf(buf, sizeof(buf),
                             "farhook subseg rc=%d %04x:%04x entry=%x err=%s cs=%04x ip=%04x sp=%04x",
                             rc, seg, off, entry, err.c_str(), c.cs, c.ip, c.sp);
                    h.trace.push_back(std::string(buf) +
                                      " lastfar:" + last_far_str());
                }
                if (rc == 0) { consume_if_needed(); c.cs = saved_cs; return 1; }
                if (rc == -3 && err.rfind("target not lifted", 0) == 0) {
                    char buf[160];
                    snprintf(buf, sizeof(buf),
                             "farhook unlifted subseg %04x:%04x entry=%x",
                             seg, off, entry);
                    h.trace.push_back(buf);
                    return 0;
                }
                return -1;
            }
            if (seg == 0x0F54) {
                if (!resident_runner) return 0;
                uint16_t saved_cs = c.cs;
                c.cs = (uint16_t)(0x0F54 + kBase);
                if (getenv("FALCON_DS28_WATCH") && off == 0x7949 &&
                    tick_count >= (uint32_t)atoi(getenv("FALCON_DS28_WATCH"))) {
                    fprintf(stderr, "STACK7949IN tick=%u ss=%04x sp=%04x", tick_count, c.ss, c.sp);
                    for (int i = 0; i < 10; i++)
                        fprintf(stderr, " %04x", m.r2(c.ss, (uint16_t)(c.sp + 2 * i)));
                    fprintf(stderr, " objptr=%04x:%04x di27=%02x di26=%02x di24=%04x di22=%04x di20=%04x\n",
                            m.r2(0x47e8, 0x3a), m.r2(0x47e8, 0x38),
                            m.r1(m.r2(0x47e8, 0x3a), (uint16_t)(m.r2(0x47e8, 0x38) + 0x27)),
                            m.r1(m.r2(0x47e8, 0x3a), (uint16_t)(m.r2(0x47e8, 0x38) + 0x26)),
                            m.r2(m.r2(0x47e8, 0x3a), (uint16_t)(m.r2(0x47e8, 0x38) + 0x24)),
                            m.r2(m.r2(0x47e8, 0x3a), (uint16_t)(m.r2(0x47e8, 0x38) + 0x22)),
                            m.r2(m.r2(0x47e8, 0x3a), (uint16_t)(m.r2(0x47e8, 0x38) + 0x20)));
                }
                // Instant42 host compensation: resident draw
                // workspace lives in DGROUP (link 0x6ae3) at
                // 0x43aa..0x50be, while SS is sec1 DGROUP (link
                // 0x6a07), 0xdc paragraphs lower.  At the flight
                // stack top (sp=0x5e6a, constant from tick 6673)
                // a max-size scaled blit (24x48, dest ends DGROUP
                // 0x50be = SS offset 0x5e7e) overwrites the live
                // stack frame by 0x14 bytes and saved registers
                // become pixel data.  Relocate the live stack
                // image into resident DGROUP at sort/draw entry
                // (frames preserved byte-for-byte, sp unchanged);
                // the workspace then clears the stack by 0xdac
                // bytes.  FALCON_NO_SS_RELOC=1 disables for A/B.
                if (off == 0x1c5c && !getenv("FALCON_NO_SS_RELOC")) {
                    uint16_t dg = (uint16_t)(0x6ae3 + kBase);
                    if (c.ss != dg) {
                        if (getenv("FALCON_SORT_WATCH"))
                            fprintf(stderr, "SSRELOC tick=%u ss=%04x->%04x sp=%04x\n",
                                    tick_count, c.ss, dg, c.sp);
                        for (int i = 0; i < 0x800; i++)
                            m.w1(dg, (uint16_t)(c.sp + i),
                                 m.r1(c.ss, (uint16_t)(c.sp + i)));
                        c.ss = dg;
                    }
                }
                if (getenv("FALCON_SORT_WATCH") && off == 0x1c5c) {
                    uint16_t dg = (uint16_t)(0x6ae3 + kBase);
                    fprintf(stderr,
                        "SORTIN tick=%u from=%04x:%04x cnt1=%u ptr1=%04x end1=%04x cnt2=%u ptr2=%04x end2=%04x ds=%04x sp=%04x\n",
                        tick_count, saved_cs, c.ip,
                        m.r2(dg, 0x1fe2), m.r2(dg, 0x1fe4),
                        m.r2(dg, 0x1fe6), m.r2(dg, 0xf74),
                        m.r2(dg, 0xf76), m.r2(dg, 0xf78), c.ds, c.sp);
                    if (getenv("FALCON_SORT_SS_DG") &&
                        tick_count >= (uint32_t)atoi(getenv("FALCON_SORT_SS_DG")))
                        c.ss = dg;
                    if (getenv("FALCON_SORT_DUMP") &&
                        tick_count >= (uint32_t)atoi(getenv("FALCON_SORT_DUMP"))) {
                        int n = m.r2(dg, 0xf74);
                        for (int i = 0; i < n && i < 32; i++) {
                            uint16_t idx = m.r2(dg, (uint16_t)(0x1d8a + 2 * i));
                            uint16_t rec = (uint16_t)(idx + 0xf7a);
                            uint16_t oseg = m.r2(dg, (uint16_t)(rec + 4));
                            uint16_t ooff = m.r2(dg, (uint16_t)(rec + 2));
                            fprintf(stderr,
                              "SORTENT i=%d idx=%04x depth=%04x obj=%04x:%04x f26=%04x f34=%04x f36=%04x\n",
                              i, idx, m.r2(dg, (uint16_t)(idx + 0xf7a)),
                              oseg, ooff, m.r2(oseg, (uint16_t)(ooff + 26)),
                              m.r2(oseg, (uint16_t)(ooff + 34)),
                              m.r2(oseg, (uint16_t)(ooff + 36)));
                            uint16_t f34 = m.r2(oseg, (uint16_t)(ooff + 34));
                            uint16_t spseg = m.r2(dg, (uint16_t)(0x3052 + f34 * 4 + 2));
                            uint16_t spoff = m.r2(dg, (uint16_t)(0x3052 + f34 * 4));
                            fprintf(stderr,
                              "SORTSPR i=%d spr=%04x:%04x hdr=%04x %04x %04x %04x %04x %04x\n",
                              i, spseg, spoff, m.r2(spseg, spoff),
                              m.r2(spseg, (uint16_t)(spoff + 2)),
                              m.r2(spseg, (uint16_t)(spoff + 4)),
                              m.r2(spseg, (uint16_t)(spoff + 6)),
                              m.r2(spseg, (uint16_t)(spoff + 8)),
                              m.r2(spseg, (uint16_t)(spoff + 10)));
                            // Instant39: inline model header (f36 bit4 clear:
                            // si=f34 offset in obj seg) + obj scale fields
                            fprintf(stderr,
                              "SORTINL i=%d inl=%04x:%04x hdr=%04x %04x %04x %04x %04x %04x f1a=%04x f18=%04x f10=%04x f12=%04x f14=%04x f16=%04x\n",
                              i, oseg, f34, m.r2(oseg, f34),
                              m.r2(oseg, (uint16_t)(f34 + 2)),
                              m.r2(oseg, (uint16_t)(f34 + 4)),
                              m.r2(oseg, (uint16_t)(f34 + 6)),
                              m.r2(oseg, (uint16_t)(f34 + 8)),
                              m.r2(oseg, (uint16_t)(f34 + 10)),
                              m.r2(oseg, (uint16_t)(ooff + 26)),
                              m.r2(oseg, (uint16_t)(ooff + 24)),
                              m.r2(oseg, (uint16_t)(ooff + 16)),
                              m.r2(oseg, (uint16_t)(ooff + 18)),
                              m.r2(oseg, (uint16_t)(ooff + 20)),
                              m.r2(oseg, (uint16_t)(ooff + 22)));
                        }
                        // Instant39: simulate resident bubble sort
                        // (descending depth) to get actual draw order
                        {
                            int nn = n < 32 ? n : 32;
                            uint16_t ord[32];
                            for (int i = 0; i < nn; i++)
                                ord[i] = m.r2(dg, (uint16_t)(0x1d8a + 2 * i));
                            for (int pass = 0; pass < nn; pass++) {
                                bool sw = false;
                                for (int i = 0; i + 1 < nn - pass; i++) {
                                    uint16_t da = m.r2(dg, (uint16_t)(ord[i] + 0xf7a));
                                    uint16_t db = m.r2(dg, (uint16_t)(ord[i+1] + 0xf7a));
                                    if (da < db) { uint16_t t = ord[i]; ord[i] = ord[i+1]; ord[i+1] = t; sw = true; }
                                }
                                if (!sw) break;
                            }
                            fprintf(stderr, "SORTORD tick=%u", tick_count);
                            for (int i = 0; i < nn; i++)
                                fprintf(stderr, " %04x/%04x", ord[i],
                                        m.r2(dg, (uint16_t)(ord[i] + 0xf7a)));
                            fprintf(stderr, "\n");
                        }
                    }
                }
                // Instant105 host model: horizon 0xf54:0x069b has
                // no caller anywhere in the EXE (Instant97-104);
                // call it from the host right before the painter
                // (0x1c5c) to verify slot74.  Env
                // FALCON_HORIZON_HOST=<start tick>; default off.
                // Near-ret function: push 0xffff sentinel, the
                // runner dispatch-fails on it (rc=-3) after the
                // ret pops it.  Registers/flags/sp restored so
                // only memory + driver side effects remain.
                if (off == 0x1c5c && getenv("FALCON_HORIZON_HOST") &&
                    tick_count >= (uint32_t)atoi(getenv("FALCON_HORIZON_HOST"))) {
                    static int hz_calls = 0;
                    uint16_t s_ax=c.ax,s_bx=c.bx,s_cx=c.cx,s_dx=c.dx,
                             s_si=c.si,s_di=c.di,s_bp=c.bp,s_sp=c.sp,
                             s_cs=c.cs,s_ds=c.ds,s_es=c.es,s_ss=c.ss,
                             s_ip=c.ip;
                    bool s_cf=c.cf,s_pf=c.pf,s_af=c.af,s_zf=c.zf,
                         s_sf=c.sf,s_of=c.of,s_df=c.df;
                    size_t drv0 = driver.call_sequence.size();
                    int s74_0 = 0;
                    for (int s : driver.call_sequence) if (s == 74) s74_0++;
                    if (hz_calls < 20) {
                        uint16_t dg0 = (uint16_t)(0x6ae3 + kBase);
                        uint16_t rs0 = (uint16_t)(0x0F54 + kBase);
                        fprintf(stderr, "CAM106 pre tick=%u cs=", tick_count);
                        for (int i = 0; i < 0x24; i++)
                            fprintf(stderr, "%04x ", m.r2(rs0, (uint16_t)(2*i)));
                        fprintf(stderr, "dg3452=");
                        for (int i = 0; i < 16; i++)
                            fprintf(stderr, "%04x ", m.r2(dg0, (uint16_t)(0x3452 + 2*i)));
                        fprintf(stderr, "dg3874=%04x %04x %04x dg8b=", m.r2(dg0,0x3874), m.r2(dg0,0x3876), m.r2(dg0,0x3878));
                        for (int i = 0; i < 8; i++)
                            fprintf(stderr, "%04x ", m.r2(dg0, (uint16_t)(0x8b + 2*i)));
                        fprintf(stderr, "dg3688=");
                        for (int i = 0; i < 8; i++)
                            fprintf(stderr, "%04x ", m.r2(dg0, (uint16_t)(0x3688 + 2*i)));
                        fprintf(stderr, "dg3840=");
                        for (int i = 0; i < 16; i++)
                            fprintf(stderr, "%04x ", m.r2(dg0, (uint16_t)(0x3840 + 2*i)));
                        fprintf(stderr, "dg35d0=");
                        for (int i = 0; i < 16; i++)
                            fprintf(stderr, "%04x ", m.r2(dg0, (uint16_t)(0x35d0 + 2*i)));
                        fprintf(stderr, "\n");
                    }
                    std::string err2;
                    int rc2;
                    // Instant108: bias removal formalised as the
                    // host model.  HORIZON_HOST on => mode2
                    // (cs42=bx-0xabcd) by default;
                    // FALCON_HORIZON_BIAS=-1 restores the raw
                    // 0x069b call (control), 0/1 keep Instant107
                    // diagnostic modes.
                    const char* bias_env = getenv("FALCON_HORIZON_BIAS");
                    int bias_mode = bias_env ? atoi(bias_env) : 2;
                    if (bias_mode >= 0) {
                        // Instant107: decompose horizon so cs:0x42
                        // can be corrected after 0x00a9 (which feeds
                        // the +0xabcd-biased proj y into clamp
                        // 0x0bff) and before 0x0fa6 reads cs:0x42.
                        // BIAS=0: cs42:=0.  BIAS=1: cs42:=
                        // clamp(bx-0xabcd-cs:0x16); failure
                        // constants bx=0xfe70/0x190 keep original
                        // clamp(bx-cs:0x16).
                        uint16_t dg1 = (uint16_t)(0x6ae3 + kBase);
                        uint16_t rs1 = (uint16_t)(0x0F54 + kBase);
                        c.ds = dg1; c.es = dg1; c.cs = rs1;
                        c.push(m, 0xffff);
                        int rc_a = resident_runner(c, m, h, 0x00a9, err2);
                        uint16_t bx_a = c.bx;
                        int cs16 = (int16_t)m.r2(rs1, 0x16);
                        int cs42_old = (int16_t)m.r2(rs1, 0x42);
                        int cs42_new;
                        if (bias_mode == 0) {
                            cs42_new = 0;
                        } else if (bias_mode == 2) {
                            cs42_new = (bx_a == 0xfe70 || bx_a == 0x0190)
                                ? (int16_t)bx_a
                                : (int)(int16_t)(bx_a - 0xabcd);
                        } else if (bx_a == 0xfe70 || bx_a == 0x0190) {
                            cs42_new = (int16_t)bx_a - cs16;
                        } else {
                            cs42_new = (int)(int16_t)(bx_a - 0xabcd) - cs16;
                        }
                        if (cs42_new < -450) cs42_new = -450;
                        if (cs42_new > 450) cs42_new = 450;
                        m.w2(rs1, 0x42, (uint16_t)cs42_new);
                        c.ds = dg1; c.es = dg1; c.cs = rs1;
                        c.push(m, 0xffff);
                        int rc_b = resident_runner(c, m, h, 0x1069, err2);
                        uint16_t ee4 = m.r2(dg1, 0xee4), ee6 = m.r2(dg1, 0xee6);
                        uint16_t ee8 = m.r2(dg1, 0xee8), eea = m.r2(dg1, 0xeea);
                        c.ds = dg1; c.es = dg1; c.cs = rs1;
                        c.push(m, 0xffff); c.push(m, s_ds); c.push(m, s_es);
                        rc2 = resident_runner(c, m, h, 0x06a7, err2);
                        if (hz_calls < 20 || hz_calls % 25 == 0)
                            fprintf(stderr, "FRAME108 tick=%u call=%d mode=%d rc_a=%d rc_b=%d rc_c=%d bx_a=%04x bx_rel=%d cs16=%d cs42=%d->%d ee4=%04x %04x %04x %04x dg3460=%04x att=%04x %04x %04x drv0=%zu\n",
                                    tick_count, hz_calls, bias_mode,
                                    rc_a, rc_b, rc2, bx_a,
                                    (int)(int16_t)(bx_a - 0xabcd), cs16,
                                    cs42_old, cs42_new, ee4, ee6, ee8, eea,
                                    m.r2(dg1, 0x3460),
                                    m.r2(dg1, 0x3874), m.r2(dg1, 0x3876),
                                    m.r2(dg1, 0x3878), drv0);
                    } else {
                        c.push(m, 0xffff);
                        rc2 = resident_runner(c, m, h, 0x069b, err2);
                    }
                    int s74_1 = 0;
                    for (int s : driver.call_sequence) if (s == 74) s74_1++;
                    hz_calls++;
                    if (hz_calls <= 20 || rc2 != -3) {
                        uint16_t dg = (uint16_t)(0x6ae3 + kBase);
                        fprintf(stderr,
                          "HORIZON105 call=%d tick=%u rc=%d err=%s sp=%04x->%04x drv=%zu->%zu slot74=%d->%d ret ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x dg_ee4=%04x %04x %04x %04x buf5d0e=",
                          hz_calls, tick_count, rc2, err2.c_str(),
                          s_sp, c.sp, drv0,
                          driver.call_sequence.size(), s74_0, s74_1,
                          c.ax, c.bx, c.cx, c.dx, c.si, c.di,
                          m.r2(dg, 0xee4), m.r2(dg, 0xee6),
                          m.r2(dg, 0xee8), m.r2(dg, 0xeea));
                        for (int i = 0; i < 16; i++)
                            fprintf(stderr, "%04x ",
                                    m.r2(dg, (uint16_t)(0x5d0e + 2 * i)));
                        fprintf(stderr, "cam3452=");
                        for (int i = 0; i < 16; i++)
                            fprintf(stderr, "%04x ",
                                    m.r2(dg, (uint16_t)(0x3452 + 2 * i)));
                        fprintf(stderr, "cs42=%04x cs20=%04x dg3874=%04x %04x %04x ",
                                m.r2((uint16_t)(0x0F54 + kBase), 0x42),
                                m.r2((uint16_t)(0x0F54 + kBase), 0x20),
                                m.r2(dg,0x3874), m.r2(dg,0x3876), m.r2(dg,0x3878));
                        fprintf(stderr, "corn238=");
                        for (int i = 0; i < 12; i++)
                            fprintf(stderr, "%04x ",
                                    m.r2(dg, (uint16_t)(0x238 + 2 * i)));
                        fprintf(stderr, "\n");
                    }
                    c.ax=s_ax;c.bx=s_bx;c.cx=s_cx;c.dx=s_dx;c.si=s_si;
                    c.di=s_di;c.bp=s_bp;c.sp=s_sp;c.cs=s_cs;c.ds=s_ds;
                    c.es=s_es;c.ss=s_ss;c.ip=s_ip;
                    c.cf=s_cf;c.pf=s_pf;c.af=s_af;c.zf=s_zf;c.sf=s_sf;
                    c.of=s_of;c.df=s_df;
                }
                int rc = resident_runner(c, m, h, off, err);
                // Instant24 overlay return trampoline: resident
                // 151b lcall 1a80:166f thunk -> guest loader
                // rewrites the return frame to 1a80:0701 -> ljmp
                // sec5 callback.  The callback lret lands on the
                // 0701 stub, which restores the original return
                // (resident 1918) and reloads the previous
                // section.  Generated ljmp returns from the
                // resident runner instead, so resume the stub and
                // then the resident tail here; without this the
                // guest stack frame (di/es/ds/bx) is popped as a
                // far return by the caller and flight exits CF0.
                if (rc == 0 && !getenv("FALCON_NO_TRAMPOLINE")) {
                    for (int hop = 0; hop < 8; hop++) {
                        if (c.cs == (uint16_t)(0x1A80 + kBase) &&
                            c.ip == 0x0701 &&
                            subsegment_runners.count(0x1A80)) {
                            rc = subsegment_runners[0x1A80](
                                c, m, h, 0x0701, err);
                            if (rc != 0) break;
                            continue;
                        }
                        if (c.cs == (uint16_t)(0x0F54 + kBase) &&
                            c.ip >= 0x1900 && c.ip < 0x1A00) {
                            rc = resident_runner(c, m, h, c.ip, err);
                            if (rc != 0) break;
                            continue;
                        }
                        break;
                    }
                }
                if (rc == 0 && off == 0x7949 && loader_sync_snapshot) {
                    std::copy(loader_sync_image.begin(),
                              loader_sync_image.end(),
                              m.m.begin() + loader_sync_base + 0x1557);
                    if (!loader_sync_obj.empty())
                        std::copy(loader_sync_obj.begin(),
                                  loader_sync_obj.end(),
                                  m.m.begin() + loader_sync_obj_at);
                    loader_sync_snapshot = false;
                    loader_sync_image.clear();
                    loader_sync_obj.clear();
                    fprintf(stderr,
                            "LOADER_SYNC restore tick=%u base=%05x\n",
                            tick_count, loader_sync_base);
                }
                if (getenv("FALCON_DS28_WATCH") &&
                    tick_count >= (uint32_t)atoi(getenv("FALCON_DS28_WATCH")) &&
                    (off == 0x7949 || off == 0x59a1 || off == 0x1c5c ||
                     off == 0x312c || off == 0x3233 || off == 0x1ba6))
                    fprintf(stderr,
                        "DS28RET tick=%u off=%04x rc=%d cf=%d ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x sp=%04x err=%s\n",
                        tick_count, off, rc, c.cf, c.ax, c.bx, c.cx,
                        c.dx, c.ds, c.sp, err.c_str());
                if (rc != 0) {
                    char buf[200];
                    snprintf(buf, sizeof(buf),
                             "farhook resident rc=%d %04x:%04x err=%s cs=%04x ip=%04x sp=%04x",
                             rc, seg, off, err.c_str(), c.cs, c.ip, c.sp);
                    h.trace.push_back(std::string(buf) +
                                      " lastfar:" + last_far_str());
                }
                if (rc == 0) { consume_if_needed(); c.cs = saved_cs; return 1; }
                if (rc == -3 && err.rfind("target not lifted", 0) == 0) {
                    char buf[160];
                    snprintf(buf, sizeof(buf),
                             "farhook unlifted resident %04x:%04x", seg, off);
                    h.trace.push_back(buf);
                    return 0;
                }
                return -1;
            }
            // Direct far call to a lifted section entry (startup
            // calls sec1 this way, not through a vector stub).
            // Sibling sections share a link segment, so match the
            // exact (entry_seg, offset) pair from the vector table.
            for (auto& kv : sections) {
                SectionRunner& s = kv.second;
                for (auto& es : s.entry_seg) {
                    uint32_t entry = es.first;
                    uint16_t eseg = es.second;
                    if (eseg == seg &&
                        entry == (uint32_t)(seg - s.link_seg) * 16 + off) {
                        int rc = call_section(kv.first, entry, c, m, h,
                                              err);
                        if (rc == 0) consume_if_needed();
                        return rc == 0 ? 1 : -1;
                    }
                }
            }
            // Direct far call to a loaded partial section at its
            // link segment (sec13 helpers called from sec14/15 as
            // 5DDB:offset; sec12 shares that link segment but the
            // siblings evict each other, so at most one is loaded).
            if (seg >= 0x567B) {
                for (auto& kv : sections) {
                    SectionRunner& s = kv.second;
                    if (s.link_seg == seg && s.loaded) {
                        // Instant31: guest data (coordinate table
                        // 0280/000a/0380) overwrites sec6's base
                        // jump table before its first flight-frame
                        // entry 0x18, so call cs:[bx+0x10] read
                        // 0x0280 (an lret function) instead of
                        // pristine 0x0816 and left cs on the stack
                        // (delta=2), polluting every later return.
                        // The overlay section is reloaded on entry
                        // in the original; restore its pristine
                        // table bytes (0x00..0x1D) before dispatch.
                        if (kv.first == 6 && off == 0x18) {
                            uint16_t load_seg =
                                (uint16_t)(seg + kBase);
                            for (size_t i = 0;
                                 i < 0x1E && i < s.pristine.size();
                                 i++)
                                m.w1(load_seg, (uint16_t)i,
                                     s.pristine[i]);
                        }
                        sections[kv.first].entry_seg[off] = seg;
                        int rc = call_section(kv.first, off, c, m, h,
                                              err);
                        if (rc == 0) consume_if_needed();
                        return rc == 0 ? 1 : -1;
                    }
                }
            }
            if (seg >= 0x1DED && seg < 0x567B && sections.count(29)) {
                uint32_t entry = (uint32_t)(seg - 0x1DED) * 16 + off;
                // Same-address slot: sec5/sec27/sec29 share link
                // 0x1DED; route to whichever sibling is loaded.
                int slot_idx = 29;
                for (int cand : {5, 27, 29})
                    if (sections.count(cand) && sections[cand].loaded)
                        slot_idx = cand;
                sections[slot_idx].entry_seg[entry] = seg;
                int rc = call_section(slot_idx, entry, c, m, h, err);
                if (rc == 0) consume_if_needed();
                return rc == 0 ? 1 : -1;
            }
            // Slice-6 sound-driver HLE (env-gated, default off):
            // resident wrappers 0x678D/0x6799 indirect-call
            // through CS:[0x29F8]/CS:[0x29FC], proven to hold
            // physical 7D81:1AC6 / 7D81:1AD2 (link seg 0x7581),
            // the runtime-loaded sound/music driver image.
            // The host has no sound device yet, so serving
            // these entries as register-preserving no-ops is
            // the honest HLE boundary; it does not claim the
            // driver's internal semantics or any audio output.
            if (seg == 0x7581 && getenv("FALCON_SOUND_HLE")) {
                consume_if_needed();
                return 1;
            }
            char buf[64];
            snprintf(buf, sizeof(buf),
                     "far_call_to_unserved_segment %04x:%04x", seg, off);
            err = buf;
            {
                char tbuf[128];
                snprintf(tbuf, sizeof(tbuf),
                         "farhook unserved %04x:%04x", seg, off);
                h.trace.push_back(tbuf);
            }
            return 0;  // unlifted boundary: honest gate / stub double
        };
        h.interrupt_hook = [this, &h](int n, Cpu& c, Mem& m,
                                  std::string& err) -> int {
            ivt_watch(c, m, h, "int");
            {
                char buf[256];
                snprintf(buf, sizeof(buf),
                         "int %02x ax=%04x bx=%04x cx=%04x dx=%04x "
                         "ds=%04x es=%04x cs=%04x ip=%04x dta=%04x:%04x",
                         n, c.ax, c.bx, c.cx, c.dx, c.ds, c.es, c.cs,
                         c.ip, h.dta_seg, h.dta_off);
                ivt_last_event = buf;
                if (n == 0x21 && ((c.ax >> 8) == 0x4E ||
                                  (c.ax >> 8) == 0x3C ||
                                  (c.ax >> 8) == 0x3D))
                    ivt_last_event += " file=" +
                        Vfs::upper(m.cstr(c.ds, c.dx));
            }
            int_counts[n]++;
            // Instant52: EMS call watch (ea70 fill step hunt).
            if (n == 0x67 && getenv("FALCON_INT67_WATCH"))
                fprintf(stderr, "INT67W tick=%u ah=%02x al=%02x bx=%04x cx=%04x dx=%04x ds=%04x si=%04x es=%04x di=%04x from=%04x:%04x\n",
                    tick_count, (unsigned)(c.ax >> 8), (unsigned)c.al,
                    (unsigned)c.bx, (unsigned)c.cx, (unsigned)c.dx,
                    (unsigned)c.ds, (unsigned)c.si, (unsigned)c.es,
                    (unsigned)c.di, (unsigned)c.cs, (unsigned)c.ip);
            // Instant28 loader-state sync: host dispatch already
            // loaded sec5 and guest init ran (cs37=10 at tick6640);
            // guest overlay loader, unaware, re-reads the pristine
            // sec5 image from FALCON3.EXE (offset 155472, len
            // 257152) at tick6684, wiping initialised state.
            // Sync by snapshot/restore: skipping the write alone
            // lets guest relocation corrupt live data (idiv d=97),
            // so snapshot the live sec5 image at the first reload
            // read and restore it when the enclosing resident
            // 0x7949 call returns (loader+relocation+callback
            // done). FALCON_LOADER_SYNC=0 disables.
            {
                const char* ls = getenv("FALCON_LOADER_SYNC");
                if (n == 0x21 && (c.ax >> 8) == 0x3F &&
                    (!ls || atoi(ls) != 0) && !loader_sync_snapshot) {
                    auto hit = h.vfs.handles.find(c.bx);
                    if (hit != h.vfs.handles.end() &&
                        hit->second.name == "FALCON3.EXE" &&
                        hit->second.pos == 155472) {
                        loader_sync_base =
                            ((uint32_t)c.ds << 4) + c.dx;
                        // Only the initialised state-word block
                        // cs27..cs43 (sec5+0x1557, 30 bytes):
                        // cs37/cs39 divisor (Instant28) plus
                        // cs2f/cs31 far source pointer for the
                        // slot40 blit at sec5 0x99a1 (Instant30,
                        // ds was 0 after pristine reload).
                        // Whole-image restore reverts host
                        // relocations and breaks idiv (d=97).
                        loader_sync_image.assign(
                            m.m.begin() + loader_sync_base + 0x1557,
                            m.m.begin() + loader_sync_base + 0x1557 + 30);
                        // Instant32: own object (DGROUP 0x4c8b,
                        // obj=ds:[0x48ba]) also lives inside the
                        // sec5 image range; pristine reload wipes
                        // obj+0x14 (0x00c8 at tick6640 -> 0),
                        // and obj+0x4c divisor derives from it
                        // (sec5 0xa832), so sec5 0x90c5 div-by-0.
                        // Snapshot obj first 0x60 bytes: whole 0x100
                        // restore stopped sec12 (next-object ptrs).
                        {
                            uint16_t obj = m.r2(0x4c8b, 0x48ba);
                            loader_sync_obj_at =
                                (0x4c8bu << 4) + obj + 0x14;
                            loader_sync_obj.assign(
                                m.m.begin() + loader_sync_obj_at,
                                m.m.begin() + loader_sync_obj_at + 2);
                            // Instant33: object table DGROUP
                            // 0x386f, 16 entries stride 0x5c,
                            // active bit [entry+0xa]&1 (sec5
                            // 0xe0d5 loop). Pristine reload
                            // zeroes whole table, update loop
                            // skips every object incl. own.
                            loader_sync_objfull.assign(m.m.begin()+(0x4c8bu<<4)+obj, m.m.begin()+(0x4c8bu<<4)+obj+0x100);
                            loader_sync_table.assign(
                                m.m.begin() + (0x4c8bu << 4) + 0x386f,
                                m.m.begin() + (0x4c8bu << 4) + 0x386f + 16 * 0x5c);
                            // Instant43: snapshot each entry's
                            // template source (seg=[e+2],
                            // src=[e+4], 9 words copied to
                            // obj=[e+6] each frame, sec5
                            // pc0xedde).
                            loader_sync_src.clear();
                            for (int e = 0; e < 16; e++) {
                                uint16_t b = (uint16_t)(0x386f + e * 0x5c);
                                uint16_t sg = m.r2(0x4c8b, (uint16_t)(b + 2));
                                uint16_t so = m.r2(0x4c8b, (uint16_t)(b + 4));
                                if (!sg) continue;
                                loader_sync_src.push_back(sg & 0xFF);
                                loader_sync_src.push_back(sg >> 8);
                                loader_sync_src.push_back(so & 0xFF);
                                loader_sync_src.push_back(so >> 8);
                                uint32_t at = ((uint32_t)sg << 4) + so;
                                loader_sync_src.insert(loader_sync_src.end(),
                                    m.m.begin() + at, m.m.begin() + at + 18);
                            }
                            // Instant34: AMO pointer table at
                            // ds 0x6157:0x1d (sec5 pc0x1dece,
                            // entry=al, 0xffff=empty, count
                            // byte at entry+0x1d must be <=0x28
                            // or pc0x1df3a ja-self assert trap).
                            // Init ffff tick6640, pristine reload
                            // zeroes it, never refilled; later
                            // coordinate pattern overwrites it.
                            loader_sync_amo.assign(
                                m.m.begin() + (0x6157u << 4) + 0x1d,
                                m.m.begin() + (0x6157u << 4) + 0x1d + 0x200);
                            // LOCAL table state ds 0x5dc0:
                            // +0x64/+0x66 counts, +0xa last key,
                            // +0x3970 far ptr 8070:ea70 (sec5
                            // pc0x1d57d es=ds:[3970]). Reload
                            // zeroes ptr, record writes then
                            // land on the AMO table (pattern
                            // 0280/0380) and pc0x1df3a traps.
                            loader_sync_local.assign(
                                m.m.begin() + (0x5dc0u << 4) + 0x60,
                                m.m.begin() + (0x5dc0u << 4) + 0x70);
                            loader_sync_local.insert(loader_sync_local.end(),
                                m.m.begin() + (0x5dc0u << 4) + 0x3970,
                                m.m.begin() + (0x5dc0u << 4) + 0x3980);
                            // Instant44: bearing object 5dc0:00dc
                            // +4/+6 coord far ptr (47e8:2eea) and
                            // +2d/+2f waypoint idx washed by
                            // pristine reload; bearing 456b then
                            // reads coords at 0:0 vs es:1, atan
                            // helper 38a7 div overflow bx=1.
                            loader_sync_bear.assign(
                                m.m.begin() + (0x5dc0u << 4) + 0xdc,
                                m.m.begin() + (0x5dc0u << 4) + 0x110);
                            if (getenv("FALCON_WP_DUMP")) { auto dump=[&](const char*tag,uint16_t off,int len){fprintf(stderr,"WPDUMP2 %s %04x:",tag,off); for(int i=0;i<len;i++) fprintf(stderr," %02x",m.r1(0x5dc0,(uint16_t)(off+i))); fprintf(stderr,"\n");}; dump("globals",0x60,0x10); for(uint16_t o:{0xa2,0xdc,0x116,0x150}) dump("obj",o,0x3a); dump("table",0x2190,0xc0); fprintf(stderr,"WPDUMP dc="); for(int i=0;i<0x34;i+=2) fprintf(stderr,"%04x ",m.r2(0x5dc0,(uint16_t)(0xdc+i))); fprintf(stderr,"\nWPDUMP wp21a0="); for(int i=0;i<0x40;i+=2) fprintf(stderr,"%04x ",m.r2(0x5dc0,(uint16_t)(0x21a0+i))); fprintf(stderr,"\nWPDUMP base0="); for(int i=0;i<0x20;i+=2) fprintf(stderr,"%04x ",m.r2(0x5dc0,(uint16_t)i)); fprintf(stderr,"\n"); }
                            loader_sync_bearcoord.assign(m.m.begin()+(0x47e8u<<4)+0x2eea, m.m.begin()+(0x47e8u<<4)+0x2eea+8);
                            loader_sync_wp.assign(
                                m.m.begin() + (0x5dc0u << 4),
                                m.m.begin() + (0x5dc0u << 4) + 0x4000);
                            loader_sync_coord.assign(
                                m.m.begin() + (0x47e8u << 4) + 0x2000,
                                m.m.begin() + (0x47e8u << 4) + 0x4000);
                            // Instant35: div helper sec5
                            // 0x12d36 divisor = caller ax =
                            // cs:[0] low byte scaled by
                            // [si+0x14]; caller segment base
                            // sec5+0xd720 (cs335f ip5623 at
                            // pc0x12d41). Pristine word 0,
                            // init value washed by reload.
                            loader_sync_cs0.assign(
                                m.m.begin() + loader_sync_base + 0xd720,
                                m.m.begin() + loader_sync_base + 0xd720 + 16);
                            // Instant47: sector basis globals
                            // cs:[0x1c5e..0x1c67] live in sec5
                            // padding at image+0x1d5fe, set by
                            // pc0x1d606 from sector index al.
                            // Pristine reload zeroes them and
                            // sector-change check ds:[0xa] does
                            // not rerun 1d606, so decode 1d7dc
                            // adds basis 0 and coords become
                            // relative-small vs waypoint dest.
                            loader_sync_basis.assign(
                                m.m.begin() + loader_sync_base + 0x1d5fe,
                                m.m.begin() + loader_sync_base + 0x1d5fe + 8);
                            // Instant48: own coord struct
                            // 47e8:28f4 and sector key ds:[0xa]
                            // washed by reload; grid recompute
                            // (res_1a3 pc0x1bd0) then yields
                            // wrong sector index and sector
                            // check reloads wrong sector.
                            loader_sync_owncoord.assign(
                                m.m.begin() + (0x47e8u << 4) + 0x28f4,
                                m.m.begin() + (0x47e8u << 4) + 0x28f4 + 16);
                            loader_sync_sectorkey = m.r1(0x5dc0, 0xa);
                            loader_sync_dglow.assign(m.m.begin() + (0x4c8bu << 4), m.m.begin() + (0x4c8bu << 4) + 0x40);
                            fprintf(stderr, "DGLOW_SNAP tick=%u", tick_count); for (int i=0;i<0x40;i+=2) fprintf(stderr, " %04x", m.r2(0x4c8b,(uint16_t)i)); fprintf(stderr, "\n");
                            fprintf(stderr, "SECTOR_SNAP tick=%u key=%02x grid=%04x,%04x own=%04x %04x %04x %04x\n", tick_count, loader_sync_sectorkey, m.r2(0x09a3,0x84), m.r2(0x09a3,0x86), m.r2(0x47e8,0x28f4), m.r2(0x47e8,0x28f6), m.r2(0x47e8,0x28f8), m.r2(0x47e8,0x28fa));
                        }
                        if (getenv("FALCON_OBJ_DUMP")) {
                            uint16_t obj = m.r2(0x4c8b, 0x48ba);
                            fprintf(stderr, "OBJDUMP snapshot obj=%04x", obj);
                        if (getenv("FALCON_TABLE_DUMP")) { for(int e=0;e<16;e++){uint16_t b=0x386f+e*0x5c; fprintf(stderr,"TABLE %s e=%d base=%04x w0=%04x w2=%04x w4=%04x w6=%04x w8=%04x wa=%04x wc=%04x we=%04x w10=%04x\n","snapshot",e,b,m.r2(0x4c8b,b),m.r2(0x4c8b,b+2),m.r2(0x4c8b,b+4),m.r2(0x4c8b,b+6),m.r2(0x4c8b,b+8),m.r2(0x4c8b,b+0xa),m.r2(0x4c8b,b+0xc),m.r2(0x4c8b,b+0xe),m.r2(0x4c8b,b+0x10));} }

                            for (int i = 0; i < 0x100; i += 2)
                                fprintf(stderr, " %04x", m.r2(0x4c8b, (uint16_t)(obj + i)));
                            fprintf(stderr, "\n");
                        }
                        loader_sync_snapshot = true;
                        fprintf(stderr,
                                "LOADER_SYNC snapshot tick=%u base=%05x obj14=%04x\n",
                                tick_count, loader_sync_base,
                                loader_sync_obj.size() >= 2 ?
                                (loader_sync_obj[0] | (loader_sync_obj[1] << 8)) : 0);
                    }
                }
            }
            // Instant51: MAPOBJ/SMAPOBJ read/seek destination.
            if (n == 0x21 && getenv("FALCON_MAPOBJ_WATCH") &&
                ((c.ax >> 8) == 0x42 || (c.ax >> 8) == 0x3F)) {
                auto hit = h.vfs.handles.find(c.bx);
                if (hit != h.vfs.handles.end() &&
                    hit->second.name.find("MAPOBJ") != std::string::npos)
                    fprintf(stderr, "MAPOBJW tick=%u ah=%02x al=%02x name=%s pos=%ld cx=%04x dsdx=%04x:%04x from=%04x:%04x ptr3970=%04x:%04x key=%02x d64=%04x\n",
                        tick_count, (unsigned)(c.ax >> 8), (unsigned)c.al,
                        hit->second.name.c_str(), (long)hit->second.pos,
                        (unsigned)c.cx, (unsigned)c.ds, (unsigned)c.dx,
                        (unsigned)c.cs, (unsigned)c.ip,
                        (unsigned)m.r2(0x5dc0,0x3970), (unsigned)m.r2(0x5dc0,0x3972),
                        (unsigned)m.r1(0x5dc0,0xa), (unsigned)m.r2(0x5dc0,0x64));
            }
            if (n == 0x21 && getenv("FALCON_READ_WATCH") &&
                ((c.ax >> 8) == 0x42 || ((c.ax >> 8) == 0x3F && c.bx >= 100)))
                fprintf(stderr,
                        "INT21W tick=%u ah=%02x al=%02x bx=%u cx=%04x dx=%04x from=%04x:%04x ret=%04x:%04x sp=%04x stack=%04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x\n",
                        tick_count, (unsigned)(c.ax >> 8), (unsigned)c.al, (unsigned)c.bx, (unsigned)c.cx, (unsigned)c.dx, (unsigned)c.cs, (unsigned)c.ip,
                        (unsigned)m.r2(c.ss, (uint16_t)(c.sp+2)), (unsigned)m.r2(c.ss, c.sp), (unsigned)c.sp,
                        (unsigned)m.r2(c.ss,c.sp),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+2)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+4)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+6)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+8)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+10)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+12)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+0)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+2)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+4)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+6)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+8)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+10)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+12)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+14)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+16)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+18)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+20)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+22)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+24)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+26)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+28)),(unsigned)m.r2(c.ss,(uint16_t)(c.sp+30)));
            if (n == 0x21 && ((c.ax >> 8) == 0x3C ||
                              (c.ax >> 8) == 0x3D)) {
                file_log.push_back(Vfs::upper(m.cstr(c.ds, c.dx)));
                if (getenv("FALCON_FILE_WATCH")) {
                    fprintf(stderr, "FILEOPEN tick=%u ah=%02x name=%s buf8980=%02x%02x%02x%02x\n",
                            tick_count, c.ax >> 8, file_log.back().c_str(),
                            m.r1(0x8070, 0x8980), m.r1(0x8070, 0x8981),
                            m.r1(0x8070, 0x8982), m.r1(0x8070, 0x8983));
                    if (getenv("FALCON_EMPTYNAME_WATCH") &&
                        (file_log.back().empty() || tick_count >= 6640)) {
                        fprintf(stderr,
                            "FILEOPEN2 tick=%u from=%04x:%04x ds=%04x dx=%04x "
                            "ax=%04x bx=%04x cx=%04x si=%04x di=%04x bp=%04x "
                            "ss=%04x sp=%04x stack=",
                            tick_count, c.cs, c.ip, c.ds, c.dx, c.ax, c.bx,
                            c.cx, c.si, c.di, c.bp, c.ss, c.sp);
                        for (int i = 0; i < 12; i++)
                            fprintf(stderr, "%04x ",
                                    m.r2(c.ss, (uint16_t)(c.sp + 2*i)));
                        fprintf(stderr, "buf=");
                        for (int i = 0; i < 64; i++) {
                            uint8_t b = m.r1(c.ds, (uint16_t)(c.dx + i));
                            fprintf(stderr, "%02x", b);
                        }
                        fprintf(stderr, " bufasc=");
                        for (int i = 0; i < 64; i++) {
                            uint8_t b = m.r1(c.ds, (uint16_t)(c.dx + i));
                            fputc(b >= 32 && b < 127 ? b : '.', stderr);
                        }
                        fprintf(stderr, "\n");
                        if (getenv("FALCON_SEGSCAN") && tick_count >= 6640 &&
                            file_log.back().empty()) {
                            fprintf(stderr, "SEGSCAN ds=%04x strings:", c.ds);
                            for (int off = 0; off < 0x10000; off++) {
                                int len = 0;
                                while (off + len < 0x10000) {
                                    uint8_t b = m.r1(c.ds, (uint16_t)(off + len));
                                    if (b < 32 || b >= 127) break;
                                    len++;
                                }
                                if (len >= 5) {
                                    fprintf(stderr, " %04x=", off);
                                    for (int i = 0; i < len; i++)
                                        fputc(m.r1(c.ds, (uint16_t)(off + i)), stderr);
                                    off += len;
                                }
                            }
                            fprintf(stderr, "\n");
                            // nonzero ranges
                            fprintf(stderr, "SEGSCAN nonzero:");
                            int start = -1;
                            for (int off = 0; off <= 0x10000; off++) {
                                bool nz = off < 0x10000 &&
                                    m.r1(c.ds, (uint16_t)off) != 0;
                                if (nz && start < 0) start = off;
                                if (!nz && start >= 0) {
                                    if (off - start >= 16)
                                        fprintf(stderr, " %04x-%04x", start, off - 1);
                                    start = -1;
                                }
                            }
                            fprintf(stderr, "\n");
                        }
                    }
                    fflush(stderr);
                }
            }
            if (n == 0x1A) {  // BIOS time: AH=0 read tick CX:DX
                if ((c.ax >> 8) == 0) {
                    uint32_t t = tick_count * 500;
                    c.cx = (uint16_t)(t >> 16); c.dx = (uint16_t)t;
                    c.ax = (uint16_t)(c.ax & 0xFF00);
                    return 1;
                }
                if ((c.ax >> 8) == 1) return 1;  // set tick: accept
                return 0;
            }
            if (n == 0x21 && ((c.ax >> 8) == 0x4E || (c.ax >> 8) == 0x4F)) {
                h.ensure_dta();
                // DOS findfirst/findnext over the virtual FS.
                // Pattern DS:DX with * and ? wildcards; DTA gets
                // attribute/time/date/size/name at standard offsets.
                static std::vector<std::string> found;
                static size_t found_idx = 0;
                if ((c.ax >> 8) == 0x4E) {
                    std::string pat = Vfs::upper(m.cstr(c.ds, c.dx));
                    found.clear(); found_idx = 0;
                    auto wild = [](const std::string& p,
                                   const std::string& v) {
                        size_t pi = 0, vi = 0, star = std::string::npos,
                               mark = 0;
                        while (vi < v.size()) {
                            if (pi < p.size() &&
                                (p[pi] == '?' || p[pi] == v[vi])) {
                                pi++; vi++;
                            } else if (pi < p.size() && p[pi] == '*') {
                                star = pi++; mark = vi;
                            } else if (star != std::string::npos) {
                                pi = star + 1; vi = ++mark;
                            } else return false;
                        }
                        while (pi < p.size() && p[pi] == '*') pi++;
                        return pi == p.size();
                    };
                    for (auto& kv : h.vfs.files)
                        if (wild(pat, kv.first)) found.push_back(kv.first);
                }
                if (found_idx < found.size()) {
                    std::string name = found[found_idx++];
                    size_t sz = h.vfs.files[name].size();
                    m.w1(h.dta_seg, (uint16_t)(h.dta_off + 21), 0x20);
                    m.w2(h.dta_seg, (uint16_t)(h.dta_off + 22), 0x6000);
                    m.w2(h.dta_seg, (uint16_t)(h.dta_off + 24), 0x5D92);
                    m.w2(h.dta_seg, (uint16_t)(h.dta_off + 26),
                         (uint16_t)(sz & 0xFFFF));
                    m.w2(h.dta_seg, (uint16_t)(h.dta_off + 28),
                         (uint16_t)(sz >> 16));
                    for (size_t i = 0; i < name.size() && i < 12; i++)
                        m.w1(h.dta_seg, (uint16_t)(h.dta_off + 30 + i),
                             (uint8_t)name[i]);
                    m.w1(h.dta_seg,
                         (uint16_t)(h.dta_off + 30 + name.size()), 0);
                    c.ax = 0; c.cf = false;
                } else {
                    c.ax = 18; c.cf = true;  // no more files
                }
                return 1;
            }
            uint16_t ax_in = c.ax;
            int r = input.interrupt(n, c, m, err);
            // Poll clock (host timing model): some guest wait
            // loops run in lean-lifted code with no irq_tick site
            // and poll INT 33h AX=3 tightly (wait-for-release).
            // Every 100 such polls advance host time one tick and
            // process due script events, so a scripted release
            // arrives instead of step-limiting.  Normal menu
            // polling is ~0.5 polls/tick, so this barely moves
            // ordinary timing; it is not original-machine timing.
            // AX=3 position poll and AX=5/6 button press/release
            // polls are both tight wait loops (the sec54 input
            // wait polls AX=6 via the mouse-library struct).
            if (r == 1 && n == 0x33 &&
                (ax_in == 3 || ax_in == 5 || ax_in == 6) &&
                !in_script && !irq_depth &&
                input.int33_calls % 100 == 0) {
                in_script = true;
                tick_count++;
                bool ok = true;
                if (const char* st = getenv("FALCON_STOP_TICKS")) {
                    if (tick_count > (uint32_t)atoi(st)) {
                        err = "stop ticks (host limit)";
                        ok = false;
                    }
                }
                if (ok) ok = run_script_events(c, m, h, err, c.ifl);
                if (ok && c.ifl) ok = flush_pending_keys(c, m, h, err);
                if (ok && c.ifl && input.pending_event_mask)
                    ok = deliver_mouse_handler(c, m, h, err);
                in_script = false;
                if (!ok) return -1;
            }
            return r;
        };
        h.port_hook = [this, &h](bool out, uint16_t port, int width, Cpu& c,
                           std::string& err) -> int {
            (void)width; (void)err;
            if (port == 0x60) { if (!out) c.al = scancode; return 1; }
            if (port == 0x61) { if (!out) c.al = 0; return 1; }
            if (port == 0x330 || port == 0x331) {
                // MPU-401: no incoming data, ready to accept.
                if (!out) c.al = 0x80;
                return 1;
            }
            if (port == 0x201) {  // gameport: no joystick axes/buttons
                if (!out) c.al = 0xFF;
                if (h.trace.size() < 2000000)
                    h.trace.push_back(std::string("port ") +
                                      (out ? "out" : "in") + " 0201");
                return 1;
            }
            return 0;
        };
        h.irq_hook = [this, &h](Cpu& c, Mem& m,
                                std::string& err) -> bool {
            ivt_watch(c, m, h, "tick");
            if (irq_depth) return true;
            // Host time passes even while the guest has interrupts
            // off; only IRQ/handler delivery waits for IF.  Without
            // this a cli wait-for-button-release loop freezes the
            // script timeline and the release never arrives.
            tick_count++;
            if (getenv("FALCON_TICK_PC_WATCH") &&
                tick_count >= (uint32_t)atoi(getenv("FALCON_TICK_PC_WATCH")))
                fprintf(stderr,
                    "TICKPC tick=%u cs=%04x ip=%04x ds=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x sp=%04x ds28=%04x%04x cs78=%02x cs7a=%02x\n",
                    tick_count, c.cs, c.ip, c.ds, c.ax, c.bx, c.cx,
                    c.dx, c.si, c.di, c.sp, m.r2(0x4c8b,0x2a),
                    m.r2(0x4c8b,0x28), m.r1(0x2740,0x78),
                    m.r1(0x2740,0x7a));
            // Instant19: BIOS tick dword at 0040:006C (linear
            // 0x46C) is incremented by the BIOS IRQ8 handler on
            // real hardware; host has no BIOS handler, so guest
            // waits polling [0x46C] (sec12 0x7fb: wait tick+4,
            // four rounds) never finish.  Model it: +1 per host
            // tick in irq_hook.  Gated for A/B evaluation.
            if (getenv("FALCON_BIOS_TICK")) {
                uint16_t lo = (uint16_t)(m.r2(0, 0x46C) + 1);
                m.w2(0, 0x46C, lo);
                if (!lo) m.w2(0, 0x46E, (uint16_t)(m.r2(0, 0x46E) + 1));
            }
            if (const char* st = getenv("FALCON_STOP_TICKS")) {
                if (tick_count > (uint32_t)atoi(st)) {
                    err = "stop ticks (host limit)";
                    return false;
                }
            }
            if (!run_script_events(c, m, h, err, c.ifl)) return false;
            if (!c.ifl) return true;
            if (input.pending_event_mask &&
                !deliver_mouse_handler(c, m, h, err)) return false;
            if (!flush_pending_keys(c, m, h, err)) return false;
            const char* pi = getenv("FALCON_PROGRESS");
            if (pi && tick_count % (atoi(pi) > 0 ? atoi(pi) : 2000) == 0) {
                fprintf(stderr, "PROGRESS ticks=%u cs=%04x ip=%04x driver=%zu text=%zu mouse=%d key=%d trace=%zu\n",
                        tick_count, c.cs, c.ip, driver.call_sequence.size(),
                        driver.text_events.size(), input.mouse_polls,
                        input.key_polls, h.trace.size());
                fflush(stderr);
            }
            // Host time runs faster than lifted-step count: one
            // tick delivers several timer IRQs so sound/timer
            // waits (intro song) finish inside the step limit.
            // FALCON_IRQ8_PER_TICK overrides the count for
            // calibration: the Esc horizon-span table generation
            // runs inside the IRQ8 handler, so 500 deliveries per
            // tick amplify its cost ~500x and freeze the mainline.
            int irq8_n = 500;
            if (const char* e = getenv("FALCON_IRQ8_PER_TICK"))
                irq8_n = atoi(e);
            // FALCON_IRQ8_LATE="tick:count" switches the count
            // after a tick, so intro timing keeps 500/tick while
            // the Esc span-table handler can be de-amplified.
            if (const char* e = getenv("FALCON_IRQ8_LATE")) {
                int at = atoi(e);
                const char* colon = strchr(e, ':');
                if (colon && tick_count > (uint32_t)at)
                    irq8_n = atoi(colon + 1);
            }
            for (int i = 0; i < irq8_n; i++)
                if (!deliver_irq(8, c, m, h, err)) return false;
            // Keyboard autokey is poll-driven only (far 0:0x16C);
            // tick-driven makes latched/consumed too early and the
            // handler eventually step-limits in timer waits.
            return true;
        };
    }
};

}  // namespace falcon_menu
