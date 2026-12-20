// Falcon native overlay runtime (own code, no game code/assets).
//
// Shape proven by the earlier native_dispatch slice, now carrying real
// lifted sections:
//   - sections keep their fixed link segment; same-address siblings
//     evict each other; reload re-reads the pristine image and applies
//     relocations exactly once (never double-applies);
//   - cross-section entry goes through vector-style dispatch that loads
//     the ancestor chain on demand;
//   - far calls into the resident library segment (link 0x0F54) land on
//     the HLE gate.  Entries whose semantics have been read and
//     reimplemented are served natively; anything else fails honestly
//     with an error string, never fake success.
//
// Resident entries reimplemented so far (semantics read from the
// player's own executable, behaviour verified differentially):
//   0x2EA4  return in-DOS flag byte CS:0x2B8B in AX
//   0x2EAD  set byte CS:0x2B8A = 1        (dispatch post-check arm)
//   0x2EB4  set byte CS:0x2B8A = 0        (dispatch post-check disarm)
//   0x2EBB  DOS service dispatch, BX = slot*2, 16 slots:
//             0 alloc 2 free 4 create 6 open 8 close A read C write
//             E seek 10 findfirst 12 findnext 14 get-DTA 16 memcpy
//             18 memset 1A print-$ 1C delete 1E file-size
//           File slots run over a virtual file system supplied by the
//           host; error byte CS:0x2B88 / error code CS:0x2B89 follow
//           the resident convention (bit0 set + code, AX=0xFFFF).
//   0x315B  itoa16: AX -> decimal field at DS:SI, CL = signed width
//           (negative = zero-pad), length byte + sign/space + digits
//           + NUL; registers preserved.
//   0x30F6/0x30FD set/clear byte CS:0x2B86; 0x3104..0x312B get/set
//           four resident global words CS:0x2B7E..0x2B84.
//   0x13DD/0x676E/0x6773/0x7577 resident global get/set (sec1 surface).
// Indirect-pointer entries (lcall CS:[ptr]) are NOT served: their
// target is installed at runtime (driver/VGRAPH style) and must be
// classified before anyone pretends they work.  sec1 touches six of
// them (0x5E8E/0x6006/0x62A8/0x678D/0x6793/0x6799), twenty overlay
// vector stubs at link 0x1A80 (mostly sec16 settings get/set, one
// sec5, two sec3) and resident startup 0x0084:0x0013: all fail
// honestly at the gate by default.  A test harness may inject
// boundary doubles (Hle::stub_far_calls, default OFF) to verify the
// lifted section's own logic past those calls; that is a test
// double, never a claim the target semantics are implemented.
//
// INT / port / x87 gates (sec1 surface):
//   INT 21h file services over the same virtual FS (AH 3C/3D/3E/3F/
//     40/42), get/set vector (35/25, IVT in memory), setblock (4A,
//     recorded, success), exit (4C, Hle::exited).  Other AH fail.
//   INT 10h AH=00 mode set and AX=1017 palette read: recorded in
//     the trace only, no rendering claimed.  Other functions fail.
//   Ports: VGA indexed registers 3C4/3C5, 3CE/3CF, 3D4/3D5
//     (index+data register file), PIC mask 21 read/write, PIT
//     40/43 and PIC EOI 20 write-recorded.  Anything else fails.
//   x87: WAIT, FNINIT, FNSTCW, FLDCW, FNSTSW (mem/AX) with a
//     control/status word model (FNINIT -> CW 0x037F, SW 0).
//     Other ESC opcodes fail honestly.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

// Instant27 write watch (env FALCON_CS37_WRITE_WATCH): log
// value-changing byte writes to the cs37/cs39 divisor words
// (physical 0x27437..0x2743A) with the writing cs:ip.  Pointers
// are wired by the harness; unset in selftests (watch inert).
inline const uint16_t* g_watch_cs = nullptr;
inline const uint16_t* g_watch_ip = nullptr;
inline const uint16_t* g_watch_ds = nullptr;
inline const uint16_t* g_watch_si = nullptr;
inline const uint16_t* g_watch_di = nullptr;
inline const uint16_t* g_watch_es = nullptr;
inline const uint16_t* g_watch_ax = nullptr;
inline const uint16_t* g_watch_bx = nullptr;
inline const uint32_t* g_watch_tick = nullptr;

struct Mem {
    std::vector<uint8_t> m = std::vector<uint8_t>(1u << 20, 0);
    static uint32_t lin(uint16_t seg, uint16_t off) {
        return ((uint32_t(seg) << 4) + off) & 0xFFFFF;
    }
    uint8_t r1(uint16_t seg, uint16_t off) const { return m[lin(seg, off)]; }
    uint16_t r2(uint16_t seg, uint16_t off) const {
        return r1(seg, off) | (r1(seg, (uint16_t)(off + 1)) << 8);
    }
    void w1(uint16_t seg, uint16_t off, uint8_t v) {
        uint32_t p = lin(seg, off);
        if (p >= 0x27437 && p <= 0x2743A && m[p] != v &&
            getenv("FALCON_CS37_WRITE_WATCH"))
            fprintf(stderr,
                    "CS37WRITE tick=%u phys=%05x %02x->%02x "
                    "at=%04x:%04x ds=%04x via=%04x:%04x\n",
                    g_watch_tick ? *g_watch_tick : 0, p, m[p], v,
                    g_watch_cs ? *g_watch_cs : 0,
                    g_watch_ip ? *g_watch_ip : 0,
                    g_watch_ds ? *g_watch_ds : 0, seg, off);
        // Instant40 generic write watch:
        // FALCON_MEM_WRITE_WATCH=physhex:tickmin:len
        {
            static const char* mw = getenv("FALCON_MEM_WRITE_WATCH");
            if (mw && m[p] != v) {
                static uint32_t lo = 0, tmin = 0, len = 2;
                static bool parsed = false;
                if (!parsed) {
                    parsed = true;
                    lo = strtoul(mw, nullptr, 16);
                    const char* c1 = strchr(mw, ':');
                    if (c1) tmin = strtoul(c1 + 1, nullptr, 10);
                    const char* c2 = c1 ? strchr(c1 + 1, ':') : nullptr;
                    if (c2) len = strtoul(c2 + 1, nullptr, 10);
                }
                uint32_t tick = g_watch_tick ? *g_watch_tick : 0;
                if (p >= lo && p < lo + len && tick >= tmin)
                    fprintf(stderr,
                            "MEMWRITE tick=%u phys=%05x %02x->%02x "
                            "at=%04x:%04x ds=%04x via=%04x:%04x si=%04x di=%04x es=%04x ax=%04x bx=%04x\n",
                            tick, p, m[p], v,
                            g_watch_cs ? *g_watch_cs : 0,
                            g_watch_ip ? *g_watch_ip : 0,
                            g_watch_ds ? *g_watch_ds : 0, seg, off,
                            g_watch_si ? *g_watch_si : 0, g_watch_di ? *g_watch_di : 0,
                            g_watch_es ? *g_watch_es : 0, g_watch_ax ? *g_watch_ax : 0,
                            g_watch_bx ? *g_watch_bx : 0);
            }
        }
        m[p] = v;
    }
    void w2(uint16_t seg, uint16_t off, uint16_t v) {
        w1(seg, off, v & 0xFF); w1(seg, (uint16_t)(off + 1), v >> 8);
    }
    std::string cstr(uint16_t seg, uint16_t off, size_t maxn = 128) const {
        std::string s;
        for (size_t i = 0; i < maxn; i++) {
            uint8_t ch = r1(seg, (uint16_t)(off + i));
            if (!ch) break;
            s += (char)ch;
        }
        return s;
    }
};

struct Cpu {
    uint16_t ax=0,bx=0,cx=0,dx=0,si=0,di=0,bp=0,sp=0;
    uint16_t cs=0,ds=0,es=0,ss=0,ip=0;
    bool cf=false,pf=false,af=false,zf=false,sf=false,of=false;
    bool df=false,ifl=true;
    uint8_t iopl=0; bool nt=false;  // 386 FLAGS bits 12-14
    // byte register views (little-endian host layout trick avoided:
    // explicit accessors via union-free macros below)
    struct ByteRef { uint16_t* w; bool hi;
        operator uint8_t() const { return hi ? (*w >> 8) : (*w & 0xFF); }
        ByteRef& operator=(uint8_t v) {
            *w = hi ? ((*w & 0x00FF) | (v << 8)) : ((*w & 0xFF00) | v);
            return *this;
        } };
    ByteRef al{&ax,false}, ah{&ax,true}, bl{&bx,false}, bh{&bx,true};
    ByteRef cl{&cx,false}, ch{&cx,true}, dl{&dx,false}, dh{&dx,true};

    // ByteRef members point at this object's registers: never copy.
    Cpu() = default;
    Cpu(const Cpu&) = delete;
    Cpu& operator=(const Cpu&) = delete;
    void reset() {
        ax=bx=cx=dx=si=di=bp=sp=cs=ds=es=ss=ip=0;
        cf=pf=af=zf=sf=of=df=false; ifl=true; iopl=0; nt=false;
    }
    void push(Mem& m, uint16_t v) { sp -= 2; m.w2(ss, sp, v); }
    uint16_t pop(Mem& m) { uint16_t v = m.r2(ss, sp); sp += 2; return v; }

    static bool parity(uint8_t v) { return !__builtin_parity(v); }
    template <typename T> T set_szp(T r) {
        sf = (r >> (sizeof(T) * 8 - 1)) & 1; zf = (r == 0);
        pf = parity((uint8_t)r); return r;
    }
    uint8_t add8(uint8_t a, uint8_t b, int carry) {
        uint32_t r = a + b + carry;
        cf = r > 0xFF; af = ((a ^ b ^ r) & 0x10) != 0;
        of = ((~(a ^ b) & (a ^ r)) & 0x80) != 0;
        return set_szp<uint8_t>((uint8_t)r);
    }
    uint16_t add16(uint16_t a, uint16_t b, int carry) {
        uint32_t r = (uint32_t)a + b + carry;
        cf = r > 0xFFFF; af = ((a ^ b ^ r) & 0x10) != 0;
        of = ((~(a ^ b) & (a ^ r)) & 0x8000) != 0;
        return set_szp<uint16_t>((uint16_t)r);
    }
    uint8_t sub8(uint8_t a, uint8_t b, int carry) {
        uint32_t r = (uint32_t)a - b - carry;
        cf = (int32_t)r < 0; af = ((a ^ b ^ r) & 0x10) != 0;
        of = (((a ^ b) & (a ^ r)) & 0x80) != 0;
        return set_szp<uint8_t>((uint8_t)r);
    }
    uint16_t sub16(uint16_t a, uint16_t b, int carry) {
        uint32_t r = (uint32_t)a - b - carry;
        cf = (int32_t)r < 0; af = ((a ^ b ^ r) & 0x10) != 0;
        of = (((a ^ b) & (a ^ r)) & 0x8000) != 0;
        return set_szp<uint16_t>((uint16_t)r);
    }
    uint8_t logic8(uint8_t r) { cf = of = af = false; return set_szp<uint8_t>(r); }
    uint16_t logic16(uint16_t r) { cf = of = af = false; return set_szp<uint16_t>(r); }
    uint8_t inc8(uint8_t a) { bool c = cf; uint8_t r = add8(a, 1, 0); cf = c; return r; }
    uint16_t inc16(uint16_t a) { bool c = cf; uint16_t r = add16(a, 1, 0); cf = c; return r; }
    uint8_t dec8(uint8_t a) { bool c = cf; uint8_t r = sub8(a, 1, 0); cf = c; return r; }
    uint16_t dec16(uint16_t a) { bool c = cf; uint16_t r = sub16(a, 1, 0); cf = c; return r; }
    uint8_t neg8(uint8_t a) { uint8_t r = sub8(0, a, 0); cf = (a != 0); return r; }
    uint16_t neg16(uint16_t a) { uint16_t r = sub16(0, a, 0); cf = (a != 0); return r; }

    template <typename T> T shift_impl(const char* mn, T v, unsigned cnt) {
        if (cnt == 0) return v;
        const int bits = sizeof(T) * 8;
        std::string s = mn;
        T r = v;
        if (s == "rol" || s == "ror") {
            unsigned n = cnt % bits;
            if (n) r = (s == "rol") ? (T)((v << n) | (v >> (bits - n)))
                                    : (T)((v >> n) | (v << (bits - n)));
            cf = (s == "rol") ? (r & 1) : (r >> (bits - 1)) & 1;
            if (cnt == 1) of = cf ^ ((r >> (bits - 1)) & 1);
            return r;
        }
        if (s == "rcl" || s == "rcr") {
            for (unsigned i = 0; i < cnt; i++) {
                bool nc = (s == "rcl") ? ((r >> (bits - 1)) & 1) : (r & 1);
                r = (s == "rcl") ? (T)((r << 1) | (cf ? 1 : 0))
                                 : (T)((r >> 1) | (cf ? (1u << (bits - 1)) : 0));
                cf = nc;
            }
            if (cnt == 1) of = cf ^ ((r >> (bits - 1)) & 1);
            return r;
        }
        if (s == "shl" || s == "sal") {
            if (cnt <= (unsigned)bits) cf = (v >> (bits - cnt)) & 1;
            else cf = false;
            r = cnt >= (unsigned)bits ? 0 : (T)(v << cnt);
            set_szp<T>(r); af = false;
            if (cnt == 1) of = cf ^ sf;
            return r;
        }
        if (s == "shr") {
            if (cnt <= (unsigned)bits) cf = (v >> (cnt - 1)) & 1;
            else cf = false;
            r = cnt >= (unsigned)bits ? 0 : (T)(v >> cnt);
            set_szp<T>(r); af = false;
            if (cnt == 1) of = (v >> (bits - 1)) & 1;
            return r;
        }
        // sar
        {
            bool sign = (v >> (bits - 1)) & 1;
            if (cnt >= (unsigned)bits) { cf = sign; r = sign ? (T)~0 : 0; }
            else {
                cf = (v >> (cnt - 1)) & 1;
                r = (T)((typename std::make_signed<T>::type)v >> cnt);
            }
            set_szp<T>(r); af = false;
            if (cnt == 1) of = false;
            return r;
        }
    }
    uint8_t shift8(const char* mn, uint8_t v, unsigned c) { return shift_impl<uint8_t>(mn, v, c); }
    uint16_t shift16(const char* mn, uint16_t v, unsigned c) { return shift_impl<uint16_t>(mn, v, c); }

    bool mul8(uint8_t b, std::string&) {
        uint16_t r = (uint16_t)al * b; ax = r;
        cf = of = (ah != 0); set_szp<uint8_t>(al); af = false; return true;
    }
    bool mul16(uint16_t b, std::string&) {
        uint32_t r = (uint32_t)ax * b; ax = r & 0xFFFF; dx = r >> 16;
        cf = of = (dx != 0); set_szp<uint16_t>(ax); af = false; return true;
    }
    bool imul8(uint8_t b, std::string&) {
        int16_t r = (int16_t)(int8_t)al * (int8_t)b; ax = (uint16_t)r;
        cf = of = (r != (int8_t)r); set_szp<uint8_t>(al); af = false; return true;
    }
    bool imul16(uint16_t b, std::string&) {
        int32_t r = (int32_t)(int16_t)ax * (int16_t)b;
        ax = r & 0xFFFF; dx = (uint32_t)r >> 16;
        cf = of = (r != (int16_t)r); set_szp<uint16_t>(ax); af = false; return true;
    }
    uint16_t imul16_2(uint16_t a, uint16_t b) {
        int32_t r = (int32_t)(int16_t)a * (int16_t)b;
        cf = of = (r != (int16_t)r); set_szp<uint16_t>((uint16_t)r); af = false;
        return (uint16_t)r;
    }
    // Instant96: guest INT0 handler (resident 0x33c2, installed
    // tick159) saturates ax=32767 and skips the divide insn
    // (286+ path adds 2 to return IP).  Host div helpers model
    // it directly; FALCON_NO_INT0_SAT=1 restores trapping.
    bool div_sat(const char* kind, long n, long d) {
        if (getenv("FALCON_NO_INT0_SAT")) return false;
        static unsigned cnt = 0;
        if (++cnt <= 20 || cnt % 1000 == 0)
            fprintf(stderr, "DIVSAT96 #%u %s tick? cs=%04x ip=%04x n=%ld d=%ld ax->7fff\n", cnt, kind, cs, ip, n, d);
        ax = 0x7FFF;
        return true;
    }
    bool div8(uint8_t b, std::string& err) {
        if (!b || ax / b > 0xFF) { if (div_sat("div8", ax, b)) return true; fprintf(stderr, "DIVOVERFLOW cs=%04x ip=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x bp=%04x sp=%04x ds=%04x es=%04x ss=%04x\n", cs, ip, ax, bx, cx, dx, si, di, bp, sp, ds, es, ss), err = "divide_overflow div8 ax=" + std::to_string(ax) + " b=" + std::to_string(b); return false; }
        uint8_t q = ax / b, r = ax % b; al = q; ah = r; return true;
    }
    bool div16(uint16_t b, std::string& err) {
        uint32_t n = ((uint32_t)dx << 16) | ax;
        if (!b || n / b > 0xFFFF) { if (div_sat("div16", (long)n, b)) return true; fprintf(stderr, "DIVOVERFLOW cs=%04x ip=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x bp=%04x sp=%04x ds=%04x es=%04x ss=%04x\n", cs, ip, ax, bx, cx, dx, si, di, bp, sp, ds, es, ss), err = "divide_overflow div16 n=" + std::to_string(n) + " b=" + std::to_string(b); return false; }
        ax = n / b; dx = n % b; return true;
    }
    bool idiv8(uint8_t b, std::string& err) {
        int16_t n = (int16_t)ax; int8_t d = (int8_t)b;
        if (!d || n / d > 127 || n / d < -128) { if (div_sat("idiv8", n, d)) return true; fprintf(stderr, "DIVOVERFLOW cs=%04x ip=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x bp=%04x sp=%04x ds=%04x es=%04x ss=%04x\n", cs, ip, ax, bx, cx, dx, si, di, bp, sp, ds, es, ss), err = "divide_overflow idiv8 n=" + std::to_string(n) + " d=" + std::to_string(d); return false; }
        al = (uint8_t)(n / d); ah = (uint8_t)(n % d); return true;
    }
    bool idiv16(uint16_t b, std::string& err) {
        int32_t n = (int32_t)(((uint32_t)dx << 16) | ax); int16_t d = (int16_t)b;
        if (!d || n / d > 32767 || n / d < -32768) { if (div_sat("idiv16", n, d)) return true; fprintf(stderr, "DIVOVERFLOW cs=%04x ip=%04x ax=%04x bx=%04x cx=%04x dx=%04x si=%04x di=%04x bp=%04x sp=%04x ds=%04x es=%04x ss=%04x\n", cs, ip, ax, bx, cx, dx, si, di, bp, sp, ds, es, ss), err = "divide_overflow idiv16 n=" + std::to_string(n) + " d=" + std::to_string(d); return false; }
        ax = (uint16_t)(n / d); dx = (uint16_t)(n % d); return true;
    }

    uint16_t flags_word() const {
        return (cf?1:0) | 2 | (pf?4:0) | (af?0x10:0) | (zf?0x40:0) |
               (sf?0x80:0) | (ifl?0x200:0) | (df?0x400:0) | (of?0x800:0) |
               ((uint16_t)iopl << 12) | (nt?0x4000:0);
    }
    void set_flags_word(uint16_t w) {
        cf = w & 1; pf = w & 4; af = w & 0x10; zf = w & 0x40;
        sf = w & 0x80; ifl = w & 0x200; df = w & 0x400; of = w & 0x800;
        iopl = (w >> 12) & 3; nt = w & 0x4000;
    }
    void daa() {
        uint8_t old_al = al; bool old_cf = cf;
        cf = false;
        if ((al & 0x0F) > 9 || af) { al = (uint8_t)(al + 6); cf = old_cf || al < 6; af = true; }
        else af = false;
        if (old_al > 0x99 || old_cf) { al = (uint8_t)(al + 0x60); cf = true; }
        set_szp<uint8_t>(al);
    }
    void das() {
        uint8_t old_al = al; bool old_cf = cf;
        cf = false;
        if ((al & 0x0F) > 9 || af) { al = (uint8_t)(al - 6); cf = old_cf || old_al < 6; af = true; }
        else af = false;
        if (old_al > 0x99 || old_cf) { al = (uint8_t)(al - 0x60); cf = true; }
        set_szp<uint8_t>(al);
    }
    void aaa() {
        if ((al & 0x0F) > 9 || af) { ax = (uint16_t)(ax + 0x106); af = cf = true; }
        else af = cf = false;
        al = (uint8_t)(al & 0x0F);
    }
    void aas() {
        if ((al & 0x0F) > 9 || af) { ax = (uint16_t)(ax - 6); ah = (uint8_t)(ah - 1); af = cf = true; }
        else af = cf = false;
        al = (uint8_t)(al & 0x0F);
    }
    void aam(uint8_t base) { if (base) { ah = al / base; al = al % base; } set_szp<uint8_t>(al); }
    void aad(uint8_t base) { al = (uint8_t)(ah * base + al); ah = 0; set_szp<uint8_t>(al); }
    void sahf() {
        uint8_t v = ah; sf = v & 0x80; zf = v & 0x40; af = v & 0x10;
        pf = v & 4; cf = v & 1;
    }
    void lahf() {
        ah = (sf?0x80:0) | (zf?0x40:0) | (af?0x10:0) | (pf?4:0) | 2 | (cf?1:0);
    }
    void string_op(Mem& m, const char* mn, int rep, uint16_t src_seg) {
        // rep: 1 = REPE/REP, 0 = REPNE, -1 = none
        std::string s = mn;
        bool word = s.back() == 'w';
        int step = (df ? -1 : 1) * (word ? 2 : 1);
        auto once = [&]() {
            if (s.rfind("movs", 0) == 0) {
                if (word) m.w2(es, di, m.r2(src_seg, si));
                else m.w1(es, di, m.r1(src_seg, si));
                si += step; di += step;
            } else if (s.rfind("stos", 0) == 0) {
                if (word) m.w2(es, di, ax); else m.w1(es, di, al);
                di += step;
            } else if (s.rfind("lods", 0) == 0) {
                if (word) ax = m.r2(src_seg, si); else al = m.r1(src_seg, si);
                si += step;
            } else if (s.rfind("cmps", 0) == 0) {
                if (word) sub16(m.r2(src_seg, si), m.r2(es, di), 0);
                else sub8(m.r1(src_seg, si), m.r1(es, di), 0);
                si += step; di += step;
            } else if (s.rfind("scas", 0) == 0) {
                if (word) sub16(ax, m.r2(es, di), 0);
                else sub8(al, m.r1(es, di), 0);
                di += step;
            }
        };
        if (rep == -1) { once(); return; }
        if (getenv("FALCON_STR_WATCH") && cx > 400)
            fprintf(stderr,
              "STRW tick=%u %s cx=%u si=%04x di=%04x src=%04x es=%04x bp=%04x ax=%04x bx=%04x dx=%04x\n",
              g_watch_tick ? *g_watch_tick : 0, mn, cx, si, di,
              src_seg, es, bp, ax, bx, dx);
        bool is_cmp = s.rfind("cmps", 0) == 0 || s.rfind("scas", 0) == 0;
        while (cx != 0) {
            once(); cx--;
            if (is_cmp && ((rep == 1 && !zf) || (rep == 0 && zf))) break;
        }
    }
};

// Virtual file system for the DOS dispatch HLE (host supplied).
struct Vfs {
    std::map<std::string, std::vector<uint8_t>> files;  // UPPER name -> bytes
    struct Handle { std::string name; size_t pos = 0; bool writable = false; };
    std::map<int, Handle> handles;
    int next_handle = 5;
    std::string printed;
    // test-only failure injection (empty/-1 = real success paths)
    std::map<std::string, bool> fail_names;       // create/open fail
    std::map<std::string, bool> fail_write_names; // write fail
    int write_limit = -1;                          // short writes
    static std::string upper(std::string s) {
        for (auto& ch : s) if (ch >= 'a' && ch <= 'z') ch -= 32;
        size_t slash = s.find_last_of("\\/:");
        if (slash != std::string::npos) s = s.substr(slash + 1);
        return s;
    }
};

struct Hle {
    uint16_t base = 0;               // load base delta (paragraphs)
    Vfs vfs;
    std::map<uint32_t, int> call_log;  // (link_seg<<16|off) -> count
    std::vector<std::string> trace;
    uint16_t alloc_next = 0x8000;
    uint16_t alloc_strategy = 0; uint8_t umb_link = 0;
    std::map<uint16_t, uint16_t> alloc_blocks;  // segment -> paras
    std::map<uint16_t, uint16_t> alloc_free;    // freed segment -> paras (Instant36 reuse)
    uint16_t dta_seg = 0, dta_off = 0;
    bool dta_set = false;
    // DOS default DTA is PSP:0080h (the command-tail area), not
    // 0000:0000.  The guest never issues AH=1Ah before its first
    // findfirst (*.MSC at startup), so a zero default made the
    // host write the found filename at 0000:001Eh, overwriting
    // IVT 8/9 with filename bytes.  PSP sits just below the image
    // (base-0x10, same as AH=51h/62h below).
    void ensure_dta() {
        if (!dta_set && base >= 0x10) {
            dta_seg = (uint16_t)(base - 0x10);
            dta_off = 0x0080;
            dta_set = true;
        }
    }
    bool exited = false; int exit_code = 0;
    // boundary doubles for differential tests ONLY (default off):
    // unserved far calls return stub_ax[target] (default 0), preserve
    // every other register/flag, and are logged in the trace.
    bool stub_far_calls = false;
    bool coverage_enabled = false;
    std::vector<uint8_t> covered_bitmap;
    // Menu/native routing hooks (own code): return 1 = handled OK,
    // 0 = not handled (fall through to the honest gate / stub double),
    // -1 = handled and failed (err set).  link_seg is link-time.
    std::function<int(uint16_t, uint16_t, Cpu&, Mem&, std::string&)> far_hook;
    std::function<int(int, Cpu&, Mem&, std::string&)> interrupt_hook;
    // Periodic host tick (every 50k lifted steps): menu runtime
    // delivers IRQ8 to the installed guest handler so timer-wait
    // loops progress.  Default: no delivery.
    std::function<bool(Cpu&, Mem&, std::string&)> irq_hook;
    bool irq_tick(Cpu& c, Mem& m, std::string& err) {
        return irq_hook ? irq_hook(c, m, err) : true;
    }
    // Optional port override (menu runtime): 1 handled, 0 fall
    // through to built-in model, -1 fail.  Lets new device models
    // live in menu_runtime without recompiling lifted TUs.
    std::function<int(bool, uint16_t, int, Cpu&, std::string&)> port_hook;
    uint16_t pit_counter = 0x1234;  // port 0x40 timer read model
    uint32_t pit_reads = 0;
    std::map<uint32_t, uint16_t> stub_ax;
    // port register file / x87 state
    std::map<uint16_t, uint8_t> vga_index;              // base -> index
    std::map<uint32_t, uint8_t> vga_regs;               // base<<8|idx
    // VGA DAC (3C7 read index / 3C8 write index / 3C9 RGB data):
    // sec5 flight body uploads palette via OUTSB (Instant6).
    // State kept so presentation can read the true palette;
    // rendering itself is host work, not claimed here.
    uint8_t dac[256][3] = {};
    uint8_t dac_widx = 0, dac_ridx = 0, dac_phase = 0, dac_rphase = 0;
    uint32_t dac_writes = 0;
    uint8_t pic_mask = 0xFF;
    // Sound HLE model: AdLib FM 388/389 detection status, MPU-401
    // 330/331, SB DSP 220-22F.  Writes recorded in trace only;
    // audio rendering is host presentation work, not claimed here.
    uint8_t fm_index = 0, fm_status = 0;
    uint16_t x87_cw = 0x037F, x87_sw = 0;
    // Loaded VGRAPH driver (physical seg + header entry offsets):
    // far calls into it route to the driver host by slot.
    uint16_t driver_load_seg = 0;
    std::vector<uint16_t> driver_entries;
    static std::string hexn(uint32_t v, int w) {
        char b[16]; snprintf(b, sizeof b, "%0*x", w, v); return b;
    }
    void log_far(uint16_t seg, uint16_t off, Cpu& c) {
        trace.push_back("far " + hexn(seg, 4) + ":" + hexn(off, 4) +
            " ax=" + hexn(c.ax, 4) + " bx=" + hexn(c.bx, 4) +
            " cx=" + hexn(c.cx, 4) + " dx=" + hexn(c.dx, 4) +
            " si=" + hexn(c.si, 4) + " di=" + hexn(c.di, 4) +
            " ds=" + hexn(c.ds, 4) + " es=" + hexn(c.es, 4));
    }
    std::vector<std::string> find_list; size_t find_idx = 0;
    // Per-invocation lifted-step guard (host harness limit, not a
    // game property).  Long legitimate drawing loops in lean
    // sections can exceed the default; the harness may raise it
    // via FALCON_STEP_LIMIT.  Appended last so previously built
    // TUs keep their field offsets.
    uint32_t step_limit = 200000000u;
    // EMS host (INT 67h + EMMXXXX0 device).  The sec5 flight
    // entry's first check is the resident EMS library flag
    // (res_21 CS:8, set by its init entry 0x32A only when the
    // EMMXXXX0 device opens and INT 67h answers); without an EMS
    // host the flight entry honestly returns to the War Room.
    // Page frame 0xE000, 256 pages (4 MiB) of 16 KiB.  Mapping
    // copies the physical page in/out of per-handle backing, so
    // guest reads/writes through the frame persist per logical
    // page.  FALCON_EMS=0 disables the device (no-EMS machine).
    static bool ems_enabled() {
        const char* v = getenv("FALCON_EMS");
        return !v || atoi(v) != 0;
    }
    static constexpr uint16_t kEmsFrame = 0xE000;
    static constexpr int kEmsTotalPages = 256;
    std::map<uint16_t, std::vector<std::vector<uint8_t>>> ems_handles;
    uint16_t ems_next_handle = 1;
    int ems_used_pages = 0;
    struct EmsMap { uint16_t handle = 0; int logical = -1; };
    EmsMap ems_map[4];
    int ems_alloc_calls = 0, ems_map_calls = 0;
    void ems_save_phys(int phys, Mem& m) {
        EmsMap cur = ems_map[phys];
        if (cur.logical < 0) return;
        auto it = ems_handles.find(cur.handle);
        if (it == ems_handles.end() ||
            cur.logical >= (int)it->second.size()) return;
        uint32_t base = ((uint32_t)kEmsFrame << 4) + phys * 0x4000;
        for (int i = 0; i < 0x4000; i++)
            it->second[cur.logical][i] = m.m[(base + i) & 0xFFFFF];
    }
    void ems_load_phys(int phys, Mem& m) {
        EmsMap cur = ems_map[phys];
        uint32_t base = ((uint32_t)kEmsFrame << 4) + phys * 0x4000;
        auto it = ems_handles.find(cur.handle);
        for (int i = 0; i < 0x4000; i++) {
            uint8_t v = 0;
            if (cur.logical >= 0 && it != ems_handles.end() &&
                cur.logical < (int)it->second.size())
                v = it->second[cur.logical][i];
            m.m[(base + i) & 0xFFFFF] = v;
        }
    }

    uint16_t base_delta() const { return base; }
    uint16_t resident_seg() const { return (uint16_t)(0x0F54 + base); }

    // Contract: caller pushed far return address (lcall) or
    // inherited it (ljmp tail).  Every success path consumes it:
    // lifted runners via their retf, host/HLE/stub paths here.
    bool far_call(uint16_t link_seg, uint16_t off, Cpu& c, Mem& m,
                  std::string& err) {
        auto consume_ret = [&]() { c.sp = (uint16_t)(c.sp + 4); };
        if (far_hook) {
            int r = far_hook(link_seg, off, c, m, err);
            if (r > 0) return true;  // hook consumed return address
            if (r < 0) return false;
        }
        call_log[((uint32_t)link_seg << 16) | off]++;
        log_far(link_seg, off, c);
        if (link_seg != 0x0F54) {
            if (stub_far_calls) {
                auto it = stub_ax.find(((uint32_t)link_seg << 16) | off);
                c.ax = it == stub_ax.end() ? 0 : it->second;
                consume_ret(); return true;
            }
            err = "far call to unserved segment";
            return false;
        }
        uint16_t rs = resident_seg();
        switch (off) {
        case 0x2EA4:  // AX = in-DOS flag
            c.ax = m.r1(rs, 0x2B8B); consume_ret(); return true;
        case 0x2EAD: m.w1(rs, 0x2B8A, 1); consume_ret(); return true;
        case 0x2EB4: m.w1(rs, 0x2B8A, 0); consume_ret(); return true;
        case 0x30F6: m.w1(rs, 0x2B86, 0xFF); consume_ret(); return true;
        case 0x30FD: m.w1(rs, 0x2B86, 0); consume_ret(); return true;
        case 0x3104: case 0x3109: case 0x310E: case 0x3113: {
            int idx = (off - 0x3104) / 5;
            c.ax = m.r2(rs, (uint16_t)(0x2B7E + idx * 2)); consume_ret(); return true;
        }
        case 0x3118: case 0x311D: case 0x3122: case 0x3127: {
            int idx = (off - 0x3118) / 5;
            m.w2(rs, (uint16_t)(0x2B7E + idx * 2), c.ax); consume_ret(); return true;
        }
        case 0x13DD: c.ax = m.r2(rs, 0x0022); consume_ret(); return true;
        case 0x676E: m.w1(rs, 0x5D57, c.al); consume_ret(); return true;
        case 0x6773: c.al = m.r1(rs, 0x5D57); consume_ret(); return true;
        case 0x7577: c.ax = 0; c.dx = m.r2(rs, 0x6CD0); consume_ret(); return true;
        case 0x315B: { bool ok = itoa16(c, m); if (ok) consume_ret(); return ok; }
        case 0x2EBB: { bool ok = dos_dispatch(c, m, err); if (ok) consume_ret(); return ok; }
        default:
            if (stub_far_calls) {
                auto it = stub_ax.find(((uint32_t)link_seg << 16) | off);
                c.ax = it == stub_ax.end() ? 0 : it->second;
                consume_ret(); return true;
            }
            fprintf(stderr, "UNCLASSIFIED resident off=%04x from=%04x:%04x ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x es=%04x si=%04x di=%04x\n", off, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.ds, c.es, c.si, c.di);
            err = "resident entry not yet classified/served";
            return false;
        }
    }

    bool interrupt(int n, Cpu& c, Mem& m, std::string& err) {
        if (interrupt_hook) {
            int r = interrupt_hook(n, c, m, err);
            if (r > 0) return true;
            if (r < 0) return false;
        }
        if (n == 0x10) {
            if ((c.ax >> 8) == 0x00 || c.ax == 0x1017) {
                trace.push_back("int 10 ax=" + hexn(c.ax, 4) +
                    " bx=" + hexn(c.bx, 4) + " cx=" + hexn(c.cx, 4) +
                    " dx=" + hexn(c.dx, 4) + " es=" + hexn(c.es, 4));
                return true;  // recorded only; no rendering claimed
            }
            err = "INT 10h function not served by HLE gate";
            return false;
        }
        if (n == 0x67) {  // EMS (see ems_* state above)
            uint8_t ah = c.ax >> 8;
            trace.push_back("int 67 ah=" + hexn(ah, 2) +
                            " ax=" + hexn(c.ax, 4) +
                            " bx=" + hexn(c.bx, 4) +
                            " dx=" + hexn(c.dx, 4));
            if (!ems_enabled()) { c.ah = 0x84; return true; }
            switch (ah) {
            case 0x40: c.ah = 0; return true;  // status ok
            case 0x41: c.bx = kEmsFrame; c.ah = 0; return true;
            case 0x42:  // BX unallocated, DX total pages
                c.bx = (uint16_t)(kEmsTotalPages - ems_used_pages);
                c.dx = kEmsTotalPages; c.ah = 0; return true;
            case 0x43: {  // allocate BX pages -> DX handle
                if (c.bx == 0 ||
                    ems_used_pages + c.bx > kEmsTotalPages) {
                    c.ah = 0x87; return true;
                }
                uint16_t hnd = ems_next_handle++;
                ems_handles[hnd].assign(
                    c.bx, std::vector<uint8_t>(0x4000, 0));
                ems_used_pages += c.bx;
                ems_alloc_calls++;
                c.dx = hnd; c.ah = 0; return true;
            }
            case 0x44: {  // map AL phys, BX logical (FFFF unmap)
                int phys = c.al & 3;
                if (c.al > 3) { c.ah = 0x8B; return true; }
                ems_save_phys(phys, m);
                if (c.bx == 0xFFFF) {
                    ems_map[phys] = EmsMap();
                } else {
                    auto it = ems_handles.find(c.dx);
                    if (it == ems_handles.end()) {
                        c.ah = 0x83; return true;
                    }
                    if (c.bx >= it->second.size()) {
                        c.ah = 0x8A; return true;
                    }
                    ems_map[phys] = EmsMap{c.dx, (int)c.bx};
                }
                ems_load_phys(phys, m);
                ems_map_calls++;
                c.ah = 0; return true;
            }
            case 0x45: {  // deallocate DX handle
                auto it = ems_handles.find(c.dx);
                if (it == ems_handles.end()) { c.ah = 0x83; return true; }
                for (int phys = 0; phys < 4; phys++)
                    if (ems_map[phys].handle == c.dx &&
                        ems_map[phys].logical >= 0) {
                        ems_save_phys(phys, m);
                        ems_map[phys] = EmsMap();
                        ems_load_phys(phys, m);
                    }
                ems_used_pages -= (int)it->second.size();
                ems_handles.erase(it);
                c.ah = 0; return true;
            }
            case 0x46: c.al = 0x40; c.ah = 0; return true;  // LIM 4.0
            case 0x47: case 0x48: c.ah = 0; return true;  // save/restore map: single context
            default: c.ah = 0x84; return true;  // honest EMS error
            }
        }
        if (n == 0x15) {  // BIOS cassette/joystick/wait services
            uint8_t ah = c.ax >> 8;
            trace.push_back("int 15 ah=" + hexn(ah, 2) +
                            " ax=" + hexn(c.ax, 4) +
                            " dx=" + hexn(c.dx, 4));
            if (ah == 0x84) { c.ax = 0; c.cf = false; return true; }
            if (ah == 0x86 || ah == 0x83) { c.cf = false; return true; }
            if (ah == 0x88) { c.ax = 0; c.cf = false; return true; }
            err = "INT 15 not served by HLE gate";
            return false;
        }
        if (n != 0x21) {
            err = "INT " + std::to_string(n) + " not served by HLE gate";
            return false;
        }
        uint8_t ah = c.ax >> 8;
        std::string pre = "int 21 ah=" + hexn(ah, 2) +
            " ax=" + hexn(c.ax, 4) + " bx=" + hexn(c.bx, 4) +
            " cx=" + hexn(c.cx, 4) + " dx=" + hexn(c.dx, 4) +
            " ds=" + hexn(c.ds, 4) + " es=" + hexn(c.es, 4);
        auto done = [&](bool ok) {
            trace.push_back(pre + " -> ax=" + hexn(c.ax, 4) +
                            " cf=" + (c.cf ? "1" : "0"));
            return ok;
        };
        auto fail = [&](uint16_t code) { c.cf = true; c.ax = code; return done(true); };
        switch (ah) {
        case 0x3C: case 0x3D: {  // create / open DS:DX
            std::string name = Vfs::upper(m.cstr(c.ds, c.dx));
            pre += " file=" + name;
            if (vfs.fail_names.count(name)) return fail(5);
            if (ah == 0x3D && name == "EMMXXXX0" && ems_enabled()) {
                // EMS character device: opens like a file, IOCTL
                // below reports character-device info (DX bit 7).
                if (!vfs.files.count(name)) vfs.files[name] = {};
                int h = vfs.next_handle++;
                vfs.handles[h] = {name, 0, false};
                c.cf = false; c.ax = (uint16_t)h; return done(true);
            }
            if (ah == 0x3C) vfs.files[name] = {};
            if (!vfs.files.count(name)) return fail(2);
            int h = vfs.next_handle++;
            vfs.handles[h] = {name, 0, ah == 0x3C};
            if (getenv("FALCON_READ_WATCH"))
                fprintf(stderr, "FOPENW ah=%02x h=%d name=%s size=%zu\n",
                        ah, h, name.c_str(), vfs.files[name].size());
            c.cf = false; c.ax = (uint16_t)h; return done(true);
        }
        case 0x3E: {  // close BX
            auto cit = vfs.handles.find(c.bx);
            if (getenv("FALCON_READ_WATCH") && cit != vfs.handles.end())
                fprintf(stderr, "FCLOSEW h=%d name=%s pos=%zu size=%zu\n",
                        c.bx, cit->second.name.c_str(), cit->second.pos,
                        vfs.files[cit->second.name].size());
            if (!vfs.handles.erase(c.bx)) return fail(6);
            c.cf = false; return done(true);
        }
        case 0x3F: case 0x40: {  // read / write BX CX DS:DX
            auto it = vfs.handles.find(c.bx);
            if (it == vfs.handles.end()) return fail(6);
            auto& data = vfs.files[it->second.name];
            if (ah == 0x3F) {
                size_t avail = data.size() > it->second.pos
                                   ? data.size() - it->second.pos : 0;
                size_t cnt = std::min<size_t>(c.cx, avail);
                for (size_t i = 0; i < cnt; i++)
                    m.w1(c.ds, (uint16_t)(c.dx + i), data[it->second.pos + i]);
                it->second.pos += cnt;
                if (getenv("FALCON_READ_WATCH") &&
                    (cnt == 0 || it->second.pos % 4096 < cnt))
                    fprintf(stderr,
                            "FREADW h=%d name=%s req=%u got=%zu pos=%zu "
                            "size=%zu byte=%02x\n",
                            c.bx, it->second.name.c_str(), c.cx, cnt,
                            it->second.pos, data.size(),
                            cnt ? data[it->second.pos - cnt] : 0);
                c.cf = false; c.ax = (uint16_t)cnt; return done(true);
            }
            if (vfs.fail_write_names.count(it->second.name)) return fail(5);
            if (c.cx == 0) { data.resize(it->second.pos); c.cf = false; c.ax = 0; return done(true); }
            size_t cnt = c.cx;
            if (vfs.write_limit >= 0) cnt = std::min(cnt, (size_t)vfs.write_limit);
            if (data.size() < it->second.pos + cnt)
                data.resize(it->second.pos + cnt, 0);
            for (size_t i = 0; i < cnt; i++)
                data[it->second.pos + i] = m.r1(c.ds, (uint16_t)(c.dx + i));
            it->second.pos += cnt;
            if (getenv("FALCON_READ_WATCH"))
                fprintf(stderr, "FWRITEW h=%d name=%s cnt=%zu pos=%zu size=%zu\n",
                        c.bx, it->second.name.c_str(), cnt,
                        it->second.pos, data.size());
            c.cf = false; c.ax = (uint16_t)cnt; return done(true);
        }
        case 0x42: {  // seek AL mode, BX, CX:DX
            auto it = vfs.handles.find(c.bx);
            if (it == vfs.handles.end()) return fail(6);
            int32_t off = (int32_t)(((uint32_t)c.cx << 16) | c.dx);
            int64_t np = (c.al == 0) ? off
                       : (c.al == 1) ? (int64_t)it->second.pos + off
                                     : (int64_t)vfs.files[it->second.name].size() + off;
            if (np < 0) np = 0;
            if (getenv("FALCON_READ_WATCH"))
                fprintf(stderr,
                        "FSEEKW h=%d name=%s mode=%u off=%d pos=%zu->%lld size=%zu\n",
                        c.bx, it->second.name.c_str(), c.al, off,
                        it->second.pos, (long long)np,
                        vfs.files[it->second.name].size());
            it->second.pos = (size_t)np;
            c.cf = false; c.ax = (uint16_t)np; c.dx = (uint16_t)(np >> 16);
            return done(true);
        }
        case 0x35: {  // get vector AL -> ES:BX (IVT in memory)
            uint16_t off = m.r2(0, (uint16_t)(c.al * 4));
            uint16_t seg = m.r2(0, (uint16_t)(c.al * 4 + 2));
            c.bx = off; c.es = seg; c.cf = false; return done(true);
        }
        case 0x25:  // set vector AL = DS:DX
            m.w2(0, (uint16_t)(c.al * 4), c.dx);
            m.w2(0, (uint16_t)(c.al * 4 + 2), c.ds);
            c.cf = false; return done(true);
        case 0x48: {  // alloc BX paragraphs -> AX segment
            // Instant36: reuse freed blocks (first fit, split).
            // Bump-only allocation leaked every AH=49h free, so
            // OBJECTS load failed AH=48h BX=0xEA with CF=1 after
            // ~128 KiB of cumulative allocations, and the game
            // sat in its fatal-error click wait.
            if (c.bx == 0) { c.bx = 0; return fail(8); }
            for (auto it = alloc_free.begin(); it != alloc_free.end(); ++it) {
                if (it->second >= c.bx) {
                    uint16_t seg = it->first, paras = it->second;
                    alloc_free.erase(it);
                    if (paras > c.bx) alloc_free[seg + c.bx] = paras - c.bx;
                    c.ax = seg; alloc_blocks[seg] = c.bx;
                    c.cf = false; return done(true);
                }
            }
            if ((uint32_t)alloc_next + c.bx > 0xA000) {
                uint16_t largest = (uint16_t)(0xA000 - alloc_next);
                for (auto& kv : alloc_free)
                    if (kv.second > largest) largest = kv.second;
                c.bx = largest;
                return fail(8);
            }
            c.ax = alloc_next;
            alloc_blocks[alloc_next] = c.bx;
            alloc_next = (uint16_t)(alloc_next + c.bx);
            c.cf = false; return done(true);
        }
        case 0x49: {  // free ES segment
            auto it = alloc_blocks.find(c.es);
            if (it == alloc_blocks.end()) return fail(9);
            uint16_t seg = it->first, paras = it->second;
            alloc_blocks.erase(it);
            // merge with adjacent free blocks
            auto nx = alloc_free.find(seg + paras);
            if (nx != alloc_free.end()) { paras += nx->second; alloc_free.erase(nx); }
            for (auto pv = alloc_free.begin(); pv != alloc_free.end(); ++pv)
                if (pv->first + pv->second == seg) {
                    seg = pv->first; paras += pv->second;
                    alloc_free.erase(pv); break;
                }
            alloc_free[seg] = paras;
            c.cf = false; return done(true);
        }
        case 0x4A:  // setblock ES BX paras
            if (alloc_blocks.count(c.es)) {
                uint16_t old = alloc_blocks[c.es];
                alloc_blocks[c.es] = c.bx;
                if (c.bx < old)  // shrunk tail becomes free
                    alloc_free[c.es + c.bx] = old - c.bx;
            }
            // Shrinking the PSP block frees the tail for AH=48h.
            if (c.es == (uint16_t)(base - 0x10))
                alloc_next = (uint16_t)(c.es + c.bx);
            c.cf = false; return done(true);
        case 0x58:  // alloc strategy / UMB link get/set
            if (c.al == 0) c.ax = alloc_strategy;
            else if (c.al == 1) alloc_strategy = c.bx;
            else if (c.al == 2) c.al = umb_link;
            else if (c.al == 3) umb_link = c.bl;
            else return fail(1);
            c.cf = false; return done(true);
        case 0x09: {  // print $-terminated string DS:DX
            for (int i = 0; i < 1024; i++) {
                uint8_t ch = m.r1(c.ds, (uint16_t)(c.dx + i));
                if (ch == '$') break;
                vfs.printed += (char)ch;
            }
            c.al = 0x24; c.cf = false; return done(true);
        }
        case 0x19:  // get current drive: C:
            c.al = 2; c.cf = false; return done(true);
        case 0x1A:  // set DTA DS:DX
            dta_seg = c.ds; dta_off = c.dx; dta_set = true;
            c.cf = false; return done(true);
        case 0x2F:  // get DTA -> ES:BX
            ensure_dta();
            c.es = dta_seg; c.bx = dta_off;
            c.cf = false; return done(true);
        case 0x2A:  // get date: 2026-12-18 (host supplied constant)
            c.cx = 2026; c.dh = 12; c.dl = 18; c.al = 5;
            c.cf = false; return done(true);
        case 0x2C:  // get time: noon, hundredths 0
            c.ch = 12; c.cl = 0; c.dh = 0; c.dl = 0;
            c.cf = false; return done(true);
        case 0x47: {  // get current directory DL drive -> DS:SI
            const char* cwd = "FALCON3";
            for (int i = 0; cwd[i]; i++)
                m.w1(c.ds, (uint16_t)(c.si + i), (uint8_t)cwd[i]);
            m.w1(c.ds, (uint16_t)(c.si + 7), 0);
            c.cf = false; return done(true);
        }
        case 0x36:  // get free disk space DL: AX sec/clus BX avail
                    // CX bytes/sec DX total clusters (plenty)
            c.ax = 8; c.bx = 0xFFFF; c.cx = 512; c.dx = 0xFFFF;
            c.cf = false; return done(true);
        case 0x30:  // get DOS version: 5.0
            c.al = 5; c.ah = 0; c.bx = 0; c.cx = 0;
            c.cf = false; return done(true);
        case 0x33:  // ctrl-break check: AL=0 get -> DL=0 off
            if (c.al == 0) c.dl = 0;
            c.cf = false; return done(true);
        case 0x54:  // get verify flag
            c.al = 0; c.cf = false; return done(true);
        case 0x59:  // extended error: none
            c.ax = 0; c.bh = 0; c.bl = 0; c.ch = 0;
            c.cf = false; return done(true);
        case 0x51: case 0x62:  // get PSP -> BX (just below image)
            c.bx = (uint16_t)(base - 0x10);
            c.cf = false; return done(true);
        case 0x50:  // set PSP BX: recorded only
            c.cf = false; return done(true);
        case 0x43:  // get/set file attributes DS:DX
            c.cx = 0x20; c.cf = false; return done(true);
        case 0x44:  // ioctl: character device info
            c.dx = 0x80D3; c.cf = false; return done(true);
        case 0x45:  // dup handle BX -> AX (same virtual handle)
            c.ax = c.bx; c.cf = false; return done(true);
        case 0x46:  // force dup BX -> CX
            c.cf = false; return done(true);
        case 0x3B:  // chdir DS:DX: virtual FS is flat, accept
            c.cf = false; return done(true);
        case 0x57:  // get/set file date/time: noon 2026-12-18
            c.cx = 0x6000; c.dx = 0x5D92;
            c.cf = false; return done(true);
        case 0x4B: {  // load overlay (AL=3) DS:DX, param ES:BX
            if (c.al != 3) return fail(1);
            std::string name = Vfs::upper(m.cstr(c.ds, c.dx));
            auto it = vfs.files.find(name);
            if (it == vfs.files.end()) return fail(2);
            uint16_t load_seg = m.r2(c.es, c.bx);
            for (size_t i = 0; i < it->second.size(); i++)
                m.m[(((uint32_t)load_seg << 4) + i) & 0xFFFFF] =
                    it->second[i];
            if (name.rfind("VGRAPH", 0) == 0 && it->second.size() > 4) {
                driver_load_seg = load_seg;
                driver_entries.clear();
                for (size_t i = 2; i + 1 < it->second.size(); i += 2) {
                    uint16_t e = it->second[i] | (it->second[i + 1] << 8);
                    if (e == 0xFFFF) break;
                    driver_entries.push_back(e);
                }
            }
            c.cf = false; return done(true);
        }
        case 0x4C:  // exit AL
            exited = true; exit_code = c.al;
            trace.push_back(pre + " -> exit=" + hexn(c.al, 2));
            return true;
        default:
            err = "INT 21h AH=" + hexn(ah, 2) + " not served by HLE gate";
            return false;
        }
    }
    bool is_vga_base(uint16_t p) {
        return p == 0x3C4 || p == 0x3CE || p == 0x3D4;
    }
    bool port_in(uint16_t port, int width, Cpu& c, std::string& err) {
        if (port_hook) {
            int r = port_hook(false, port, width, c, err);
            if (r > 0) return true;
            if (r < 0) return false;
        }
        if (width != 8) { err = "word port IN not served"; return false; }
        uint8_t v;
        if (is_vga_base(port)) v = vga_index[port];
        else if (port == 0x3C9) {
            v = dac[dac_ridx][dac_rphase];
            if (++dac_rphase == 3) { dac_rphase = 0; dac_ridx++; }
        }
        else if (port == 0x3C5 || port == 0x3CF || port == 0x3D5)
            v = vga_regs[((uint32_t)(port - 1) << 8) | vga_index[port - 1]];
        else if (port == 0x21) v = pic_mask;
        else if (port == 0x388) v = fm_status;
        else if (port == 0x331) v = 0x80;  // MPU: no data, ready
        else if (port >= 0x210 && port <= 0x27F && (port & 0xF) == 0xA)
            v = 0xAA;  // SB DSP reset ack (base probe 210..270)
        else if (port >= 0x210 && port <= 0x27F && (port & 0xF) == 0xE)
            v = 0x80;  // SB DSP data available
        else if (port >= 0x210 && port <= 0x27F && (port & 0xF) == 0xC)
            v = 0x00;  // SB DSP write ready
        else if (port >= 0x210 && port <= 0x27F) v = 0xFF;
        else if (port == 0x40) {  // PIT channel 0 latch read model
            pit_counter = (uint16_t)(pit_counter - 0x101);
            v = (pit_reads++ & 1) ? (uint8_t)(pit_counter >> 8)
                                  : (uint8_t)pit_counter;
        }
        else { err = "port IN not served by HLE gate " + hexn(port,4); return false; }
        c.al = v;
        trace.push_back("port in " + hexn(port, 4) + " 8 -> " + hexn(v, 2));
        return true;
    }
    bool port_out(uint16_t port, int width, Cpu& c, std::string& err) {
        if (port_hook) {
            int r = port_hook(true, port, width, c, err);
            if (r > 0) return true;
            if (r < 0) return false;
        }
        if (width == 16) {
            if (!is_vga_base(port)) { err = "word port OUT not served"; return false; }
            vga_index[port] = c.al;
            vga_regs[((uint32_t)port << 8) | c.al] = c.ah;
            trace.push_back("port out " + hexn(port, 4) + " 16 ax=" + hexn(c.ax, 4));
            return true;
        }
        uint8_t v = c.al;
        if (port == 0x3C8) { dac_widx = v; dac_phase = 0; }
        else if (port == 0x3C7) { dac_ridx = v; dac_rphase = 0; }
        else if (port == 0x3C9) {
            dac[dac_widx][dac_phase] = v; dac_writes++;
            if (++dac_phase == 3) { dac_phase = 0; dac_widx++; }
        }
        else if (is_vga_base(port)) vga_index[port] = v;
        else if (port == 0x3C5 || port == 0x3CF || port == 0x3D5)
            vga_regs[((uint32_t)(port - 1) << 8) | vga_index[port - 1]] = v;
        else if (port == 0x21) pic_mask = v;
        else if (port == 0x20 || port == 0x40 || port == 0x43) {}
        else if (port == 0x388) fm_index = v;
        else if (port == 0x389) {
            if (fm_index == 0x04 && v == 0x21) fm_status = 0xC0;
            else if (fm_index == 0x04) fm_status = 0x00;
        }
        else if (port == 0x330 || port == 0x331) {}
        else if (port >= 0x210 && port <= 0x27F) {}
        else { err = "port OUT not served by HLE gate " + hexn(port,4); return false; }
        trace.push_back("port out " + hexn(port, 4) + " 8 al=" + hexn(v, 2));
        return true;
    }
    bool x87_wait(std::string&) { trace.push_back("x87 wait"); return true; }
    bool x87(int op, int reg, int mod, int rm, uint16_t seg, uint16_t ea,
             Cpu& c, Mem& m, std::string& err) {
        if (op == 0xDB && mod == 3 && rm == 3) {  // FNINIT
            x87_cw = 0x037F; x87_sw = 0;
            trace.push_back("x87 fninit"); return true;
        }
        if (mod != 3 && op == 0xD9 && reg == 7) {  // FNSTCW mem
            m.w2(seg, ea, x87_cw); trace.push_back("x87 fnstcw"); return true;
        }
        if (mod != 3 && op == 0xD9 && reg == 5) {  // FLDCW mem
            x87_cw = m.r2(seg, ea); trace.push_back("x87 fldcw"); return true;
        }
        if (mod != 3 && op == 0xDD && reg == 7) {  // FNSTSW mem
            m.w2(seg, ea, x87_sw); trace.push_back("x87 fnstsw"); return true;
        }
        if (op == 0xDF && mod == 3 && rm == 0) {  // FNSTSW AX
            c.ax = x87_sw; trace.push_back("x87 fnstsw ax"); return true;
        }
        err = "x87 opcode not served by HLE gate";
        return false;
    }

    // Resident 0x315B: AX -> field at DS:SI, CL signed width.
    bool itoa16(Cpu& c, Mem& m) {
        uint16_t entry_ax = c.ax;
        int8_t cl = (int8_t)c.cl;
        uint8_t bl = ' ';
        int width;
        if (cl < 0) width = -cl;
        else {
            width = cl;
            if ((int16_t)c.ax < 0) { bl = '-'; c.ax = (uint16_t)(-(int16_t)c.ax); }
        }
        uint16_t si = c.si;
        int len = width + 1;
        m.w1(c.ds, si, (uint8_t)len);
        m.w1(c.ds, (uint16_t)(si + 1), bl);
        uint16_t p = (uint16_t)(si + len);
        m.w1(c.ds, (uint16_t)(p + 1), 0);
        uint16_t ax = c.ax;
        for (int i = 0; i < width; i++) {
            m.w1(c.ds, p, (uint8_t)('0' + (ax % 10)));
            ax /= 10; p--;
        }
        // Registers are preserved by the resident routine (PUSH/POP);
        // restore AX.  Flags as its loop leaves them: final DEC SI
        // result, CF clear (last ADD DL,'0' cannot carry).
        c.ax = entry_ax;
        c.dec16((uint16_t)(si + 1));
        c.cf = false;
        return true;
    }

    // Filename scratch copy the resident open/create/delete/findfirst
    // helpers perform (0x2F6F): 0x18 bytes uppercased from DS:DX to a
    // fixed resident buffer.  Replicated so memory state matches.
    void filename_scratch(Cpu& c, Mem& m) {
        uint16_t seg = (uint16_t)(0x6AE3 + base);
        for (int i = 0; i < 0x18; i++) {
            uint8_t ch = m.r1(c.ds, (uint16_t)(c.dx + i));
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            m.w1(seg, (uint16_t)(0x3676 + i), ch);
        }
    }
    void dos_error(Cpu& c, Mem& m, uint8_t code) {
        uint16_t rs = resident_seg();
        m.w1(rs, 0x2B88, m.r1(rs, 0x2B88) | 1);
        m.w1(rs, 0x2B89, code);
        c.ax = 0xFFFF;
    }

    bool dos_dispatch(Cpu& c, Mem& m, std::string& err) {
        uint16_t rs = resident_seg();
        m.w1(rs, 0x2B88, m.r1(rs, 0x2B88) & 0x80);
        int slot = c.bx;
        if (getenv("FALCON_READ_WATCH") || getenv("FALCON_DOS_WATCH"))
            fprintf(stderr,
                    "DCALLW slot=%d from=%04x:%04x ax=%04x bx=%04x cx=%04x dx=%04x ds=%04x sp=%04x stack=%04x %04x %04x %04x %04x %04x\n",
                    slot, c.cs, c.ip, c.ax, c.bx, c.cx, c.dx, c.ds, c.sp,
                    m.r2(c.ss, c.sp), m.r2(c.ss, (uint16_t)(c.sp+2)),
                    m.r2(c.ss, (uint16_t)(c.sp+4)), m.r2(c.ss, (uint16_t)(c.sp+6)),
                    m.r2(c.ss, (uint16_t)(c.sp+8)), m.r2(c.ss, (uint16_t)(c.sp+10)));
        trace.push_back("dos slot " + hexn(slot, 4) + " ax=" + hexn(c.ax, 4) +
                        " bx=" + hexn(c.bx, 4) + " cx=" + hexn(c.cx, 4) +
                        " dx=" + hexn(c.dx, 4) + " ds=" + hexn(c.ds, 4));
        switch (slot) {
        case 0x00: {  // alloc paragraphs (AX bytes -> segment)
            uint16_t paras = (uint16_t)(((c.ax & 0xF) + 0xF) / 16 + (c.ax >> 4));
            c.ax = alloc_next; alloc_next += paras; return finish_dispatch(c, m, err);
        }
        case 0x02: return finish_dispatch(c, m, err);  // free: no-op success
        case 0x04: case 0x06: {  // create / open, DS:DX name
            filename_scratch(c, m);
            std::string name = Vfs::upper(m.cstr(c.ds, c.dx));
            if (vfs.fail_names.count(name)) { dos_error(c, m, 5); break; }
            if (slot == 0x04) vfs.files[name] = {};
            auto it = vfs.files.find(name);
            if (it == vfs.files.end()) { dos_error(c, m, slot == 0x04 ? 2 : 4); break; }
            int h = vfs.next_handle++;
            vfs.handles[h] = {name, 0, slot == 0x04};
            if (getenv("FALCON_READ_WATCH"))
                fprintf(stderr, "DOPENW slot=%02x h=%d name=%s size=%zu\n",
                        slot, h, name.c_str(), it->second.size());
            c.ax = (uint16_t)h;
            break;
        }
        case 0x08: {  // close, AX handle
            vfs.handles.erase(c.ax);
            break;
        }
        case 0x0A: case 0x0C: {  // read / write, AX handle CX count DS:DX
            m.w1(rs, 0x2B8B, 1);
            auto it = vfs.handles.find(c.ax);
            if (it == vfs.handles.end()) {
                dos_error(c, m, slot == 0x0A ? 6 : 8);
            } else if (slot == 0x0A) {
                auto& data = vfs.files[it->second.name];
                size_t avail = data.size() > it->second.pos
                                   ? data.size() - it->second.pos : 0;
                size_t n = std::min<size_t>(c.cx, avail);
                for (size_t i = 0; i < n; i++)
                    m.w1(c.ds, (uint16_t)(c.dx + i), data[it->second.pos + i]);
                it->second.pos += n;
                if (getenv("FALCON_READ_WATCH") && (n == 0 || c.cx <= 2))
                    fprintf(stderr,
                            "DREADW h=%d name=%s req=%u got=%zu pos=%zu size=%zu\n",
                            c.ax, it->second.name.c_str(), c.cx, n,
                            it->second.pos, data.size());
                c.ax = (uint16_t)n;
            } else if (vfs.fail_write_names.count(it->second.name)) {
                dos_error(c, m, 8);
            } else {
                auto& data = vfs.files[it->second.name];
                size_t cnt = c.cx;
                if (vfs.write_limit >= 0)
                    cnt = std::min(cnt, (size_t)vfs.write_limit);
                if (data.size() < it->second.pos + cnt)
                    data.resize(it->second.pos + cnt, 0);
                for (size_t i = 0; i < cnt; i++)
                    data[it->second.pos + i] = m.r1(c.ds, (uint16_t)(c.dx + i));
                it->second.pos += cnt;
                c.ax = (uint16_t)cnt;
            }
            m.w1(rs, 0x2B8B, 0);
            break;
        }
        case 0x0E: {  // seek, AX handle, CH mode, CX:DX offset (resident
                      // moves CH->AL, zeroes CH: offset is CX:DX with
                      // CX high word after the shuffle)
            m.w1(rs, 0x2B8B, 1);
            auto it = vfs.handles.find(c.ax);
            if (it == vfs.handles.end()) { c.ax = 0xFFFF; c.dx = 0xFFFF; }
            else {
                int32_t off = (int32_t)(((uint32_t)c.cx << 16) | c.dx);
                size_t size = vfs.files[it->second.name].size();
                int64_t np = c.ch == 0 ? off
                           : c.ch == 1 ? (int64_t)it->second.pos + off
                                       : (int64_t)size + off;
                if (np < 0) np = 0;
                if (getenv("FALCON_READ_WATCH"))
                    fprintf(stderr,
                            "DSEEKW h=%d name=%s ch=%u cx=%04x dx=%04x off=%d pos=%zu->%lld size=%zu\n",
                            c.ax, it->second.name.c_str(), c.ch, c.cx, c.dx,
                            off, it->second.pos, (long long)np, size);
                it->second.pos = (size_t)np;
                c.ax = (uint16_t)(np & 0xFFFF); c.dx = (uint16_t)(np >> 16);
            }
            m.w1(rs, 0x2B8B, 0);
            break;
        }
        case 0x10: case 0x12: {  // findfirst / findnext
            ensure_dta();
            m.w1(rs, 0x2B8B, 1);
            if (slot == 0x10) {
                filename_scratch(c, m);
                find_list.clear(); find_idx = 0;
                for (auto& kv : vfs.files) find_list.push_back(kv.first);
            }
            if (find_idx < find_list.size()) {
                std::string name = find_list[find_idx++];
                for (size_t i = 0; i < name.size() && i < 12; i++)
                    m.w1(dta_seg, (uint16_t)(dta_off + 30 + i), name[i]);
                m.w1(dta_seg, (uint16_t)(dta_off + 30 + name.size()), 0);
                c.ax = 1;
            } else c.ax = 0;
            m.w1(rs, 0x2B8B, 0);
            break;
        }
        case 0x14:  // get DTA -> DX:AX
            ensure_dta();
            c.dx = dta_seg; c.ax = dta_off; break;
        case 0x16: {  // memcpy DS:SI -> ES:DI, CX bytes
            for (int i = 0; i < c.cx; i++)
                m.w1(c.es, (uint16_t)(c.di + i), m.r1(c.ds, (uint16_t)(c.si + i)));
            c.si += c.cx; c.di += c.cx; c.cx = 0;
            break;
        }
        case 0x18: {  // memset ES:DI, AL, CX bytes
            for (int i = 0; i < c.cx; i++)
                m.w1(c.es, (uint16_t)(c.di + i), c.al);
            c.di += c.cx; c.cx = 0;
            break;
        }
        case 0x1A: {  // print $-terminated at DS:SI
            for (int i = 0; i < 512; i++) {
                uint8_t ch = m.r1(c.ds, (uint16_t)(c.si + i));
                if (ch == '$') break;
                vfs.printed += (char)ch;
            }
            c.dx = c.si;
            break;
        }
        case 0x1C: {  // delete DS:DX
            filename_scratch(c, m);
            std::string name = Vfs::upper(m.cstr(c.ds, c.dx));
            if (!vfs.files.erase(name)) dos_error(c, m, 0x0A);
            break;
        }
        case 0x1E: {  // file size via seek end, AX handle -> DX:AX
            auto it = vfs.handles.find(c.ax);
            if (it == vfs.handles.end()) { c.ax = 0xFFFF; c.dx = 0xFFFF; }
            else {
                size_t size = vfs.files[it->second.name].size();
                c.ax = (uint16_t)(size & 0xFFFF);
                c.dx = (uint16_t)(size >> 16);
            }
            break;
        }
        default:
            err = "DOS dispatch slot not served";
            return false;
        }
        return finish_dispatch(c, m, err);
    }
    bool finish_dispatch(Cpu& c, Mem& m, std::string& err) {
        // Resident post-check (0x2E13, semantics read): if CS:0x2B8A
        // armed and the error byte CS:0x2B88 has any low-7-bit error,
        // the handler displays the DOS error (print-$ or driver
        // calls) and may exit; that display path is not implemented,
        // so fail honestly.  Armed with no error is a no-op return;
        // disarmed skips the handler entirely (sec1 entry 0x270
        // disarms explicitly, other entries rely on caller state;
        // the resident image ships with the byte armed = 1).
        uint16_t rs = resident_seg();
        if (m.r1(rs, 0x2B8A) != 0 && (m.r1(rs, 0x2B88) & 0x7F) != 0) {
            err = "DOS dispatch error handler (0x2E13) not implemented";
            return false;
        }
        // TEST byte CS:0x2B88, 0x7F flag result
        c.logic8(m.r1(rs, 0x2B88) & 0x7F);
        trace.push_back("dos -> ax=" + hexn(c.ax, 4) + " dx=" + hexn(c.dx, 4) +
                        " err=" + hexn(m.r1(rs, 0x2B88), 2) +
                        " code=" + hexn(m.r1(rs, 0x2B89), 2));
        return true;
    }
};

// ---- Overlay dispatcher: sections, siblings, pristine reload ----
struct Section {
    int index = 0;
    uint16_t link_seg = 0;
    uint16_t mem_para = 0;
    int father = 0;
    std::vector<uint8_t> pristine;
    std::vector<std::pair<uint16_t, uint16_t>> relocs;  // (off, seg) link
    // entry offset -> native function (lifted section runner)
    std::function<int(Cpu&, Mem&, Hle&, uint32_t, std::string&)> runner;
    std::map<uint16_t, uint16_t> entry_seg;  // entry linear off -> link subseg
    bool loaded = false;
    int load_count = 0;
};

struct Dispatcher {
    std::vector<Section> secs;
    std::map<uint16_t, int> active_at_seg;
    uint16_t base = 0x1000;
    int evictions = 0, relocs_applied = 0;
    std::string last_error;

    bool load_chain(int idx, Mem& m) {
        std::vector<int> chain;
        for (int i = idx; i > 0; i = secs[i].father) chain.push_back(i);
        for (int i = (int)chain.size() - 1; i >= 0; --i) {
            Section& s = secs[chain[i]];
            if (s.loaded) continue;
            auto it = active_at_seg.find(s.link_seg);
            if (it != active_at_seg.end() && it->second != s.index) {
                secs[it->second].loaded = false;
                evictions++;
            }
            // pristine reload: copy file image, apply reloc once
            uint16_t load_seg = (uint16_t)(s.link_seg + base);
            for (size_t j = 0; j < s.pristine.size(); j++)
                m.w1(load_seg, (uint16_t)j, s.pristine[j]);
            for (auto [off, seg] : s.relocs) {
                uint16_t at_seg = (uint16_t)(seg + base);
                uint16_t w = m.r2(at_seg, off);
                m.w2(at_seg, off, (uint16_t)(w + base));
                relocs_applied++;
            }
            s.loaded = true;
            s.load_count++;
            active_at_seg[s.link_seg] = s.index;
        }
        return true;
    }

    int vector_call(int section, uint32_t entry_off, Cpu& c, Mem& m,
                    Hle& h, std::string& err) {
        if (section <= 0 || section >= (int)secs.size()) {
            err = "vector section out of range"; return -1000;
        }
        if (!load_chain(section, m)) { err = last_error; return -1000; }
        Section& s = secs[section];
        if (!s.runner) { err = "section not lifted yet"; return -1000; }
        auto es = s.entry_seg.find(entry_off);
        c.cs = (uint16_t)((es == s.entry_seg.end() ? s.link_seg
                                                   : es->second) + base);
        return s.runner(c, m, h, entry_off, err);
    }
};
