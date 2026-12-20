// Differential/smoke harness for lifted Falcon menu sections (own code).
// Reads a local blob (resident + lifted section images extracted from
// the player's own EXE by verify_menu.py; never distributed) and a
// case file, runs the lifted native code, prints final state.
//
// Modes per case:
//   route=1 stub=0  production routing (resident/father/vector/driver
//                   host); unlifted boundaries fail honestly.
//   route=0 stub=1  differential mode: every far call out of the
//                   section is a boundary double (preset AX, other
//                   registers preserved), identical to the unicorn
//                   side in verify_menu.py.  This verifies the
//                   section's own logic, not target semantics.
//
// Build (generated headers stay local):
//   g++ -O2 -std=c++17 -I tools -I <gen-dir> -o menu_harness \
//       tools/menu_harness.cpp
// Run: ./menu_harness blob.bin cases.txt
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>
#include <map>
#include "lift_runtime.h"
#include "falcon_menu_host.h"
#include "menu_runtime.h"
#include "menu_gen.h"

using namespace falcon_menu;

static std::vector<uint8_t> read_file(const char* path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)),
                                 std::istreambuf_iterator<char>());
}
static uint32_t fnv(const uint8_t* p, size_t n, uint32_t h = 2166136261u) {
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}
static std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> v;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
        v.push_back((uint8_t)strtol(s.substr(i, 2).c_str(), nullptr, 16));
    return v;
}

struct Reader {
    const std::vector<uint8_t>& b; size_t p = 0;
    uint16_t u16() { uint16_t v = b[p] | (b[p + 1] << 8); p += 2; return v; }
    uint32_t u32() { uint32_t v = u16(); return v | ((uint32_t)u16() << 16); }
};

int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: %s blob.bin cases.txt\n", argv[0]); return 2; }
    auto raw = read_file(argv[1]);
    Reader r{raw};
    if (const char* b = getenv("FALCON_BASE"))
        MenuRuntime::kBase = (uint16_t)strtol(b, nullptr, 0);
    MenuRuntime rt;
    uint32_t res_len = r.u32();
    rt.resident.assign(raw.begin() + r.p, raw.begin() + r.p + res_len);
    r.p += res_len;
    int n = r.u16();
    for (int i = 0; i < n; i++) {
        uint16_t o = r.u16(), s = r.u16();
        rt.mz_relocs.push_back({o, s});
    }
    int nsec = r.u16();
    for (int i = 0; i < nsec; i++) {
        SectionRunner s;
        s.index = r.u16(); s.link_seg = r.u16();
        s.mem_para = r.u16(); s.father = (int16_t)r.u16();
        uint32_t len = r.u32();
        s.pristine.assign(raw.begin() + r.p, raw.begin() + r.p + len);
        r.p += len;
        int nr = r.u16();
        for (int j = 0; j < nr; j++) {
            uint16_t o = r.u16(), sg = r.u16();
            s.relocs.push_back({o, sg});
        }
        int ne = r.u16();
        for (int j = 0; j < ne; j++) {
            uint32_t e = r.u32(); uint16_t sg = r.u16();
            s.entry_seg[e] = sg;
        }
        rt.sections[s.index] = std::move(s);
    }
    int nstub = r.u16();
    for (int i = 0; i < nstub; i++) {
        uint32_t lin = r.u32(); uint16_t sec = r.u16();
        uint32_t entry = r.u32(); uint16_t eseg = r.u16();
        rt.stubs[lin] = {sec, entry, eseg};
    }
    auto runner_for = [](int idx) {
        switch (idx) {
        case 1: return &sec1_run;
        case 2: return &sec2_run;
        case 3: return &sec3_run;
        case 4: return &sec4_run;
        case 6: return &sec6_run;
        case 7: return &sec7_run;
        case 8: return &sec8_run;
        case 9: return &sec9_run;
        case 10: return &sec10_run;
        case 16: return &sec16_run;
        case 17: return &sec17_run;
        case 18: return &sec18_run;
        case 19: return &sec19_run;
        case 20: return &sec20_run;
        case 21: return &sec21_run;
        case 22: return &sec22_run;
        case 23: return &sec23_run;
        case 24: return &sec24_run;
        case 25: return &sec25_run;
        case 26: return &sec26_run;
        case 11: return &sec11_run;
        case 12: return &sec12_run;
        case 13: return &sec13_run;
        case 14: return &sec14_run;
        case 15: return &sec15_run;
        case 27: return &sec27_run;
        case 28: return &sec28_run;
        case 29: return &sec29_run;
        case 30: return &sec30_run;
        case 31: return &sec31_run;
        case 32: return &sec32_run;
        case 33: return &sec33_run;
        case 34: return &sec34_run;
        case 35: return &sec35_run;
        case 36: return &sec36_run;
        case 43: return &sec43_run;
        case 44: return &sec44_run;
        case 45: return &sec45_run;
        case 48: return &sec48_run;
        case 49: return &sec49_run;
        case 50: return &sec50_run;
        case 51: return &sec51_run;
        case 52: return &sec52_run;
        case 53: return &sec53_run;
        case 54: return &sec54_run;
        case 55: return &sec55_run;
        case 56: return &sec56_run;
        case 63: return &sec63_run;
        case 64: return &sec64_run;
        case 65: return &sec65_run;
        default: return &sec54_run;
        }
    };
    for (auto& kv : rt.sections) kv.second.runner = runner_for(kv.first);
    if (rt.sections.count(5))
        // sec5 flight slice 1 only: cleanup 0xE5A + Instant
        // Action flight entry 0x1FE84 first reachable logic.
        rt.sections[5].runner = &sec5slice_run;
    rt.resident_runner = &resident_run;
    rt.subsegment_runners = {
        {0x0000, &res_0_run}, {0x0021, &res_21_run},
        {0x0084, &res_84_run}, {0x0101, &res_101_run}, {0x013F, &res_13f_run},
        {0x01A3, &res_1a3_run}, {0x0676, &res_676_run}, {0x07DD, &res_7dd_run}, {0x07F7, &res_7f7_run},
        {0x0B95, &res_b95_run}, {0x0BE7, &res_be7_run}, {0x1A80, &res_1a80_run},
        {0x016E, &res_16e_run},
    };

    std::ifstream cf(argv[2]);
    std::string line, id;
    int section = 43, stub = 1, route = 0;
    uint32_t entry = 0x15;
    std::map<uint32_t, uint16_t> stub_ax;
    struct Poke { uint16_t seg, off; std::vector<uint8_t> bytes; };
    std::vector<Poke> pokes;
    std::map<std::string, int> regpreset;
    std::vector<uint16_t> args;
    auto run_case = [&]() {
        Mem m;
        rt.load_resident(m);
        for (auto& kv : rt.sections) kv.second.loaded = false;
        rt.driver = DriverHost();
        rt.far_call_total = 0;  // per-case loop budget
        rt.section_load_total = 0;
        rt.section_load_log.clear();
        rt.input = InputHost();
        if (const char* mx = getenv("FALCON_MOUSE_X")) rt.input.mouse_x = atoi(mx);
        if (const char* my = getenv("FALCON_MOUSE_Y")) rt.input.mouse_y = atoi(my);
        if (const char* mb = getenv("FALCON_MOUSE_B")) rt.input.mouse_buttons = atoi(mb);
        if (const char* mp = getenv("FALCON_MOUSE_PRESENT"))
            rt.input.mouse_present = atoi(mp) != 0;
        if (const char* ts = getenv("FALCON_TIMER_STEP")) rt.input.timer_step = atoi(ts);
        if (const char* keys = getenv("FALCON_KEYS")) {
            std::stringstream ks(keys); std::string tok;
            while (std::getline(ks, tok, ','))
                if (!tok.empty()) rt.input.push_key(strtol(tok.c_str(), nullptr, 0));
        }
        Hle h;
        if (const char* sl = getenv("FALCON_STEP_LIMIT"))
            h.step_limit = (uint32_t)strtoul(sl, nullptr, 0);
        // Heap arena must sit above the game's stack segment
        // (SS 0x7207, SP up to 0xFFFE -> linear 0x8206E); starting
        // at 0x8000 let file buffers overwrite return addresses.
        h.alloc_next = 0x8208;
        if (const char* vfs_dir = getenv("FALCON_VFS_DIR")) {
            std::error_code ec;
            // Recursive: game data lives in subdirectories
            // (MUSIC\*.ADL etc.); VFS keys are basenames because
            // Vfs::upper strips paths on open.
            for (auto& e : std::filesystem::recursive_directory_iterator(vfs_dir, ec)) {
                if (!e.is_regular_file(ec)) continue;
                auto bytes = read_file(e.path().string().c_str());
                std::string name = e.path().filename().string();
                for (auto& ch : name) if (ch >= 'a' && ch <= 'z') ch -= 32;
                h.vfs.files[name] = bytes;
            }
        }
        rt.wire(h, route == 0);
        if (getenv("FALCON_FAR_SP_WATCH")) {
            auto inner = h.far_hook;
            h.far_hook = [inner, &rt](uint16_t seg, uint16_t off, Cpu& c,
                                 Mem& m, std::string& err) -> int {
                uint16_t sp0 = c.sp, cs0 = c.cs, ip0 = c.ip;
                if (seg == 0x5CB5 && off == 0x18)
                    fprintf(stderr,
                            "SEC6IN tick=%u bx=%04x ds=%04x es=%04x "
                            "loaded6=%d loaded7=%d loaded8=%d "
                            "mem10=%04x %04x %04x %04x mem00=%04x %04x %04x %04x dump=%04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x %04x\n",
                            rt.tick_count, c.bx, c.ds, c.es,
                            rt.sections.count(6) && rt.sections[6].loaded,
                            rt.sections.count(7) && rt.sections[7].loaded,
                            rt.sections.count(8) && rt.sections[8].loaded,
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x10),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x12),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x14),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x16),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x0),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x2),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x4),
                            m.r2((uint16_t)(seg + MenuRuntime::kBase), 0x6),
                            m.r2(0x64B5, 0x20), m.r2(0x64B5, 0x22),
                            m.r2(0x64B5, 0x24), m.r2(0x64B5, 0x26),
                            m.r2(0x64B5, 0x28), m.r2(0x64B5, 0x2A),
                            m.r2(0x64B5, 0x2C), m.r2(0x64B5, 0x2E),
                            m.r2(0x64B5, 0x30), m.r2(0x64B5, 0x32),
                            m.r2(0x64B5, 0x34), m.r2(0x64B5, 0x36));
                static uint32_t last_mem10 = 0xFFFFFFFF;
                uint32_t cur_mem10 =
                    m.r2(0x64B5, 0x10) | (m.r2(0x64B5, 0x12) << 16);
                if (cur_mem10 != last_mem10) {
                    fprintf(stderr,
                            "MEM10 tick=%u %08x->%08x far=%04x:%04x from=%04x:%04x ds=%04x es=%04x\n",
                            rt.tick_count, last_mem10, cur_mem10,
                            seg, off, cs0, ip0, c.ds, c.es);
                    last_mem10 = cur_mem10;
                }
                if (seg == 0x5CB5 && off == 0x18 &&
                    getenv("FALCON_SEC6_TABLE_RESTORE") &&
                    rt.sections.count(6)) {
                    // Diagnostic: guest data overwrote sec6 jump
                    // table at its base (mem10 0816 -> 0280);
                    // restore pristine table bytes before entry.
                    auto& pr = rt.sections[6].pristine;
                    for (size_t i = 0; i < 0x1E && i < pr.size(); i++)
                        m.w1(0x64B5, (uint16_t)i, pr[i]);
                    fprintf(stderr, "SEC6TABLE restore tick=%u\n",
                            rt.tick_count);
                }
                int r = inner(seg, off, c, m, err);
                {
                    uint32_t after_mem10 =
                        m.r2(0x64B5, 0x10) | (m.r2(0x64B5, 0x12) << 16);
                    if (after_mem10 != last_mem10) {
                        fprintf(stderr,
                                "MEM10AFTER tick=%u %08x->%08x far=%04x:%04x from=%04x:%04x r=%d ds=%04x es=%04x ax=%04x bx=%04x\n",
                                rt.tick_count, last_mem10, after_mem10,
                                seg, off, cs0, ip0, r, c.ds, c.es,
                                c.ax, c.bx);
                        last_mem10 = after_mem10;
                    }
                }
                int delta = (int)(int16_t)(c.sp - sp0);
                if (r > 0 && delta != 4)
                    fprintf(stderr,
                            "FARSP far=%04x:%04x from=%04x:%04x "
                            "sp=%04x->%04x delta=%d stack=%04x %04x %04x %04x\n",
                            seg, off, cs0, ip0, sp0, c.sp, delta,
                            m.r2(c.ss, c.sp),
                            m.r2(c.ss, (uint16_t)(c.sp + 2)),
                            m.r2(c.ss, (uint16_t)(c.sp + 4)),
                            m.r2(c.ss, (uint16_t)(c.sp + 6)));
                return r;
            };
        }
        h.stub_far_calls = stub != 0;
        h.coverage_enabled = true;
        h.covered_bitmap.assign(0x40000, 0);
        h.stub_ax = stub_ax;
        std::string err;
        if (section >= 0 && !rt.load_section(section, m, err)) {
            printf("CASE %s rc=-1000 err=%s\nENDCASE\n", id.c_str(), err.c_str());
            return;
        }
        for (auto& pk : pokes)
            for (size_t i = 0; i < pk.bytes.size(); i++)
                m.w1(pk.seg, (uint16_t)(pk.off + i), pk.bytes[i]);
        Cpu c;
        g_watch_cs = &c.cs; g_watch_ip = &c.ip; g_watch_ds = &c.ds; g_watch_si = &c.si; g_watch_di = &c.di; g_watch_es = &c.es; g_watch_ax = &c.ax; g_watch_bx = &c.bx;
        g_watch_tick = &rt.tick_count;
        c.ss = 0x7000; c.sp = 0x8000; c.es = 0x6000; c.di = 0x0100;
        c.ds = 0x6100; c.bx = 0xB001; c.cx = 0xC002; c.dx = 0xD003;
        c.si = 0x5104; c.bp = 0xB005; c.ax = 0xA006;
        for (auto& kv : regpreset) {
            uint16_t v = (uint16_t)kv.second;
            if (kv.first == "ax") c.ax = v;
            else if (kv.first == "bx") c.bx = v;
            else if (kv.first == "cx") c.cx = v;
            else if (kv.first == "dx") c.dx = v;
            else if (kv.first == "si") c.si = v;
            else if (kv.first == "di") c.di = v;
            else if (kv.first == "bp") c.bp = v;
            else if (kv.first == "ds") c.ds = v;
            else if (kv.first == "es") c.es = v;
            else if (kv.first == "ss") c.ss = v;
            else if (kv.first == "sp") c.sp = v;
        }
        for (int i = (int)args.size() - 1; i >= 0; i--) c.push(m, args[i]);
        c.push(m, 0xFFFF); c.push(m, 0x0000);
        int rc;
        if (section < 0) {
            // Resident startup entry (MZ CS:IP 1A80:076C) with a
            // real DOS initial state: PSP just below the resident
            // image, environment block below the PSP, command tail
            // in the PSP, MZ SS:SP (7500:0800 link) and BX:CX =
            // executable file size as DOS presents them.
            const uint16_t psp = (uint16_t)(MenuRuntime::kBase - 0x10);
            const uint16_t env_seg = 0x0600;
            const char* tail = getenv("FALCON_ARGS");
            if (!tail) tail = "";
            // environment block: vars, double NUL, count, prog path
            {
                std::string env =
                    std::string("COMSPEC=C:\\COMMAND.COM\0", 23) +
                    std::string("PATH=C:\\;C:\\FALCON3\0", 20) +
                    std::string("PROMPT=$P$G\0", 12) +
                    std::string("\0", 1) +
                    std::string("\x01\x00", 2) +
                    "C:\\FALCON3\\FALCON3.EXE";
                for (size_t i = 0; i < env.size(); i++)
                    m.w1(env_seg, (uint16_t)i, (uint8_t)env[i]);
                m.w1(env_seg, (uint16_t)env.size(), 0);
            }
            // PSP
            m.w1(psp, 0x00, 0xCD); m.w1(psp, 0x01, 0x20);  // INT 20h
            // top of allocation: image paras + minalloc (MZ header)
            m.w2(psp, 0x02, 0xA000);  // maxalloc=FFFF: DOS grants all conventional
            m.w2(psp, 0x0A, 0x0000); m.w2(psp, 0x0C, 0xFFFF);
            m.w2(psp, 0x0E, 0x0000); m.w2(psp, 0x10, 0xFFFF);
            m.w2(psp, 0x12, 0x0000); m.w2(psp, 0x14, 0xFFFF);
            m.w2(psp, 0x16, psp);  // parent PSP (self, shell-like)
            for (int i = 0; i < 20; i++)
                m.w1(psp, (uint16_t)(0x18 + i),
                     (uint8_t)(i < 5 ? i : 0xFF));
            m.w2(psp, 0x2C, env_seg);
            m.w2(psp, 0x32, 20);
            m.w2(psp, 0x34, 0x0018); m.w2(psp, 0x36, psp);
            m.w1(psp, 0x50, 0xCD); m.w1(psp, 0x51, 0x21);
            m.w1(psp, 0x52, 0xCB);
            // command tail at PSP:80 (length, text, CR)
            {
                std::string t = tail;
                if (t.size() > 126) t.resize(126);
                m.w1(psp, 0x80, (uint8_t)t.size());
                for (size_t i = 0; i < t.size(); i++)
                    m.w1(psp, (uint16_t)(0x81 + i), (uint8_t)t[i]);
                m.w1(psp, (uint16_t)(0x81 + t.size()), 0x0D);
            }
            c.ds = c.es = psp;
            c.ss = (uint16_t)(0x7500 + MenuRuntime::kBase);
            c.sp = 0x0800; c.ax = 0;
            c.bx = 0x0014; c.cx = 0xF1A7;  // FALCON3.EXE size BX:CX
            c.dx = psp; c.si = 0x0100; c.di = 0x0800; c.bp = 0x091C;
            c.cs = (uint16_t)(0x1A80 + MenuRuntime::kBase);
            rc = res_1a80_run(c, m, h, entry, err);
        } else {
            rc = rt.call_section(section, entry, c, m, h, err);
        }
        std::string err_out = err;
        for (auto& ch : err_out) if (ch == ' ') ch = '_';
        printf("CASE %s rc=%d exited=%d err=%s\n", id.c_str(), rc,
               h.exited ? 1 : 0, err_out.c_str());
        printf("REGS ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x "
               "bp=%04x sp=%04x cs=%04x ds=%04x es=%04x ss=%04x ip=%04x "
               "flags=%04x\n",
               c.ax, c.bx, c.cx, c.dx, c.si, c.di, c.bp, c.sp, c.cs,
               c.ds, c.es, c.ss, c.ip, c.flags_word());
        if (getenv("FALCON_CRASH_DUMP")) {
            fprintf(stderr, "CRASHDUMP stack ss=%04x sp=%04x:", c.ss, c.sp);
            for (int i = 0; i < 0x40; i += 2)
                fprintf(stderr, " %04x", m.r2(c.ss, (uint16_t)(c.sp + i)));
            fprintf(stderr, "\nCRASHDUMP ds=%04x [0..5e]:", c.ds);
            for (int i = 0; i < 0x60; i += 2)
                fprintf(stderr, " %04x", m.r2(c.ds, (uint16_t)i));
            fprintf(stderr, "\nCRASHDUMP cs=%04x [20..3e]:", c.cs);
            for (int i = 0x20; i < 0x40; i += 2)
                fprintf(stderr, " %04x", m.r2(c.cs, (uint16_t)i));
            uint16_t obj = m.r2(0x4c8b, 0x48ba);
            fprintf(stderr, "\nCRASHDUMP obj=%04x fields:", obj);
            for (int i = 0; i < 0xe0; i += 2)
                fprintf(stderr, " %04x", m.r2(0x4c8b, (uint16_t)(obj + i)));
            fprintf(stderr, "\n");
            for (int e = 0; e < 16; e++) {
                uint16_t b = (uint16_t)(0x386f + e * 0x5c);
                fprintf(stderr, "CRASHDUMP table e=%d base=%04x:", e, b);
                for (int i = 0; i < 0x5c; i += 2)
                    fprintf(stderr, " %04x", m.r2(0x4c8b, (uint16_t)(b + i)));
                fprintf(stderr, "\n");
            }
            fprintf(stderr, "CRASHDUMP ds135c=%04x ds449=%02x cs27=%04x cs29=%04x cs2b=%04x\n",
                    m.r2(0x4c8b, 0x135c), m.r1(0x4c8b, 0x449),
                    m.r2(c.cs, 0x27), m.r2(c.cs, 0x29), m.r2(c.cs, 0x2b));
        }
        uint32_t hash = 2166136261u;
        hash = fnv(m.m.data(), 0x70000, hash);
        hash = fnv(m.m.data() + 0x80000, 0x20000, hash);
        hash = fnv(m.m.data() + 0xB0000, 0x50000, hash);
        printf("MEMHASH %08x\n", hash);
        printf("STACK %08x\n", fnv(&m.m[0x78000], 0x1000));
        printf("DRIVER");
        for (int s : rt.driver.call_sequence) printf(" %d", s);
        printf("\nTEXT %zu %08x\n", rt.driver.text_events.size(),
               [&] { uint32_t hh = 2166136261u;
                     for (auto& e : rt.driver.text_events) {
                         hh = fnv((const uint8_t*)e.original.data(),
                                  e.original.size(), hh);
                         hh = fnv((const uint8_t*)&e.x, 4, hh);
                         hh = fnv((const uint8_t*)&e.y, 4, hh);
                     } return hh; }());
        printf("INPUT mouse_polls=%d key_polls=%d timer=%u ticks=%u vfs_files=%zu printed=%zu\n",
               rt.input.mouse_polls, rt.input.key_polls,
               rt.input.timer_ticks, rt.tick_count, h.vfs.files.size(),
               h.vfs.printed.size());
        printf("PAGEA %08x PAGEB %08x FLIPS %d TRANS %d\n",
               fnv(rt.driver.page_a.px.data(), rt.driver.page_a.px.size()),
               fnv(rt.driver.page_b.px.data(), rt.driver.page_b.px.size()),
               rt.driver.flips, rt.driver.transitions);
        size_t cov_n = 0;
        for (uint8_t b : h.covered_bitmap) cov_n += b;
        printf("COVERED %zu\n", cov_n);
        printf("COVEREDPCS");
        for (size_t i = 0; i < h.covered_bitmap.size(); i++)
            if (h.covered_bitmap[i]) printf(" %zx", i);
        printf("\n");
        std::vector<std::string> shown_trace;
        for (auto& t : h.trace) {
            if (getenv("FALCON_TRACE_NOPORT") &&
                t.rfind("port ", 0) == 0) continue;
            shown_trace.push_back(t);
        }
        size_t skip = 0;
        if (const char* sk = getenv("FALCON_TRACE_SKIP")) skip = atoi(sk);
        else if (getenv("FALCON_TRACE_TAIL") && shown_trace.size() > 5000)
            skip = shown_trace.size() - 5000;
        for (size_t i = skip; i < shown_trace.size() && i < skip + 5000; i++)
            printf("TRACE %s\n", shown_trace[i].c_str());
        if (getenv("FALCON_DUMP")) {
            for (auto& e : rt.driver.text_events)
                printf("TEXTEVENT x=%d y=%d len=%zu hash=%08x\n", e.x, e.y,
                       e.original.size(),
                       fnv((const uint8_t*)e.original.data(),
                           e.original.size()));
            printf("STACKWORDS");
            for (int i = 0; i < 64; i++) printf(" %04x", m.r2(c.ss, (uint16_t)(c.sp + i*2)));
            printf("\nDSWORDS");
            for (int i = 0; i < 64; i++) printf(" %04x", m.r2(c.ds, (uint16_t)(i*2)));
            printf("\nESWORDS");
            for (int i = 0; i < 32; i++) printf(" %04x", m.r2(c.es, (uint16_t)(0x43a0 + i*2)));
            printf("\nKBMATRIX");
            uint16_t ks = (uint16_t)(0x0F54 + MenuRuntime::kBase);
            for (int i = 0; i < 11; i++) printf(" %02x", m.r1(ks, (uint16_t)(0x56F2 + i)));
            printf(" |");
            for (int i = 0; i < 11; i++) printf(" %02x", m.r1(ks, (uint16_t)(0x5BF3 + i)));
            printf(" |");
            for (int i = 0; i < 11; i++) printf(" %02x", m.r1(ks, (uint16_t)(0x5BFE + i)));
            printf("\nSOUNDWORDS");
            uint16_t ss2 = (uint16_t)(0x6747 + MenuRuntime::kBase);
            for (int i = 0; i < 16; i++) printf(" %04x", m.r2(ss2, (uint16_t)(0x410 + i*2)));
            printf("\nCS8200");
            uint16_t rs = (uint16_t)(0x0F54 + MenuRuntime::kBase);
            for (int i = 0; i < 16; i++) printf(" %04x", m.r2(rs, (uint16_t)(0x8200 + i*2)));
            printf("\n");
        }
        printf("TRACETOTAL %zu\n", h.trace.size());
        printf("IVTWATCH %zu irq8_delivered=%u irq9_delivered=%u "
               "irq_dropped_unlifted=%u dta=%04x:%04x\n",
               rt.ivt_watch_log.size(), rt.irq8_delivered,
               rt.irq9_delivered, rt.irq_dropped_unlifted,
               h.dta_seg, h.dta_off);
        for (auto& line : rt.ivt_watch_log)
            printf("IVTWATCHLOG %s\n", line.c_str());
        printf("INPUTSTATE %s\n", rt.snapshot("end", m).c_str());
        printf("SCRIPT done=%d keys=%d int33=%d handler_calls=%d "
               "cursor=%d,%d saves=%d draws=%d blits=%zu\n",
               rt.script_events_done, rt.key_events_done,
               rt.input.int33_calls, rt.input.handler_calls,
               rt.driver.cursor_x, rt.driver.cursor_y,
               rt.driver.cursor_saves, rt.driver.cursor_draws,
               rt.driver.blits.size());
        for (auto& line : rt.state_log)
            printf("STATELOG %s\n", line.c_str());
        printf("FILELOG");
        for (auto& f : rt.file_log) printf(" %s", f.c_str());
        printf("\nSECTIONLOADS");
        for (int idx : rt.section_load_log) printf(" %d", idx);
        printf("\nINTHIST");
        for (auto& kv : rt.int_counts) printf(" %02x:%d", kv.first, kv.second);
        printf("\nFARHIST");
        {
            std::vector<std::pair<int, uint32_t>> v;
            for (auto& kv : rt.far_counts) v.push_back({kv.second, kv.first});
            std::sort(v.rbegin(), v.rend());
            for (size_t i = 0; i < v.size() && i < 40; i++)
                printf(" %04x:%04x=%d", v[i].second >> 16,
                       v[i].second & 0xFFFF, v[i].first);
        }
        printf("\nBLITHIST");
        {
            std::map<std::string, int> bh;
            for (auto& b : rt.driver.blits) {
                char kb[64];
                snprintf(kb, sizeof(kb), "%d@%d,%d %dx%d", b.slot, b.x,
                         b.y, b.w, b.h);
                bh[kb]++;
            }
            std::vector<std::pair<int, std::string>> v;
            for (auto& kv : bh) v.push_back({kv.second, kv.first});
            std::sort(v.rbegin(), v.rend());
            for (size_t i = 0; i < v.size() && i < 40; i++)
                printf(" [%s]=%d", v[i].second.c_str(), v[i].first);
        }
        printf("\n");
        if (getenv("FALCON_DUMP_TEXT_STR")) {
            // Local calibration only: original strings never ship.
            for (auto& e : rt.driver.text_events)
                printf("TEXTSTR slot=%d x=%d y=%d [%s]\n", e.slot, e.x,
                       e.y, e.original.c_str());
        }
        if (const char* pp = getenv("FALCON_DUMP_PAGE")) {
            // Local calibration only: reconstructed page pixels
            // from the player's own files, never shipped.
            FILE* f = fopen(pp, "wb");
            if (f) {
                const Page& pg = rt.driver.shown_page();
                fprintf(f, "P6\n%d %d\n255\n", pg.width, pg.height);
                for (uint8_t idx : pg.px) {
                    uint8_t rgb[3];
                    for (int k = 0; k < 3; k++) {
                        int v = rt.driver.palette[idx][k] << 2;
                        rgb[k] = (uint8_t)(v > 255 ? 255 : v);
                    }
                    fwrite(rgb, 1, 3, f);
                }
                fclose(f);
            }
        }
        printf("ENDCASE\n");
    };
    while (std::getline(cf, line)) {
        std::istringstream iss(line);
        std::string tag; iss >> tag;
        if (tag == "CASE") {
            stub_ax.clear(); pokes.clear(); regpreset.clear(); args.clear();
            stub = 1; route = 0;
            iss >> id;
            std::string kv;
            while (iss >> kv) {
                auto eq = kv.find('=');
                std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
                if (k == "section") section = atoi(v.c_str());
                else if (k == "entry") entry = strtol(v.c_str(), nullptr, 0);
                else if (k == "stub") stub = atoi(v.c_str());
                else if (k == "route") route = atoi(v.c_str());
                else regpreset[k] = strtol(v.c_str(), nullptr, 0);
            }
        } else if (tag == "STUB") {
            std::string spec; iss >> spec;
            auto colon = spec.find(':'), eq = spec.find('=');
            uint32_t seg = strtol(spec.substr(0, colon).c_str(), nullptr, 0);
            uint32_t off = strtol(spec.substr(colon + 1, eq - colon - 1).c_str(), nullptr, 0);
            stub_ax[(seg << 16) | off] =
                (uint16_t)strtol(spec.substr(eq + 1).c_str(), nullptr, 0);
        } else if (tag == "POKE") {
            std::string spec, hex; iss >> spec >> hex;
            auto colon = spec.find(':');
            Poke pk;
            pk.seg = (uint16_t)strtol(spec.substr(0, colon).c_str(), nullptr, 0);
            pk.off = (uint16_t)strtol(spec.substr(colon + 1).c_str(), nullptr, 0);
            pk.bytes = unhex(hex);
            pokes.push_back(pk);
        } else if (tag == "ARGS") {
            std::string v;
            while (iss >> v) args.push_back((uint16_t)strtol(v.c_str(), nullptr, 0));
        } else if (tag == "END") {
            run_case();
        }
    }
    return 0;
}
