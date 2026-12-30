#include "lib.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef uintptr_t ptr;

#define wlog(...) do { char ln[192]; snprintf(ln, sizeof ln, "[thunder] " __VA_ARGS__); svcOutputDebugString(ln, strlen(ln)); } while (0)

namespace {
    // currently 12.0.1
    constexpr ptr a_lzset = 0x1ba50b0, a_lzend = 0x1ba5050, a_lztick = 0x1ba5888;
    constexpr ptr a_lzrad = 0x1ba61e0, a_lzcb = 0x1ba7120;
    constexpr ptr a_lzarg = 0x1ba65e0;
    constexpr ptr a_hitq = 0x1ba5df4;
    constexpr ptr a_prep = 0x198a350, a_spawn = 0x11d95b0, a_actmgr = 0x5f2d100;
    constexpr ptr a_find = 0x11b6390, a_phnd = 0x48ccb00;
    constexpr ptr a_setmtx = 0x11cbd8c, a_setscl = 0x11cb6f0;
    constexpr ptr a_angdef = 0x29771f0, a_aimdir = 0x2977f80;
    constexpr ptr a_fxkill = 0x48a7c20;
    constexpr ptr a_shake = 0x1243780, a_camptr = 0x5f2d9d8;
    constexpr ptr a_gauge = 0x3f57940;
    constexpr ptr a_plys = 0x6057568;
    constexpr ptr a_rayvt = 0x5f45bd8, a_filvt = 0x5f6f5c0, a_phys = 0x5f2dcf0;
    constexpr ptr a_tls = 0x4e98230, a_tlskey = 0x6059520, a_rayflg = 0x5f2cb90;

    constexpr ptr a_fwinit = 0x3149d74, a_fwshot = 0x31497c0, a_fwgnd = 0x31490b0;
    constexpr ptr a_fwtgt = 0x3147f70, a_fwaim = 0x3147540, a_fwput = 0x314a0f0, a_fwtrig = 0x29de900;

    // inkstrike stuff, the falling thing + tornado are the triple strike ones
    constexpr ptr a_mscalc = 0x2615020, a_msproj = 0x261ccd0;
    constexpr ptr a_rkarg = 0x1bb74d0, a_blarg = 0x1911f30;
    constexpr ptr a_padget = 0x4d5a850, a_padmgr = 0x5f2dac0, a_padkey = 0x5f2cc80;
    constexpr ptr a_clock = 0x5f2e400;
    constexpr ptr a_lifcap = 0xa5223c;   // fmov s1, 1.0
    constexpr ptr a_blend = 0x1910750;   // where the tornado checks if its done
    constexpr ptr a_uishow = 0x15d9ba0, a_uihide = 0x15d9c14, a_mline = 0x261de58, a_xshow = 0x261c71c, a_xhide = 0x261c860, a_cardvt = 0x5ec1828;   // player cards / dotted lines on the map

    constexpr ptr a_tank = 0x28cb830, a_tkid = 0x2b39b10, a_tkvar = 0x2b3aa90, a_tkadd = 0x16eb000, a_tkrm = 0x16ee1f0, a_tkdrop = 0x16ea5f0, a_tkfn = 0x5c5ad18;   // whats on your back

    constexpr ptr a_play = 0x4e1e390, a_fxfin = 0x488e6c0, a_emmtx = 0xa52250, a_emcol = 0xa58a0c, a_misl = 0x1bb60fc, a_inkst = 0x190f96c;   // fxfin = last stop before the effect gets its size
    constexpr ptr a_plgd = 0x40f01fc, a_pltxt = 0x40f0400, a_plshow = 0x28e3334, a_plid = 0x5f3ef98, a_scrs = 0x5f2db40, a_uimg = 0x5f2daa0, a_hudhid = 0x4050510, a_plvt = 0x5e770f8;   // the little "Deploy!" card

    constexpr ptr r_net = 0x29df948;   // launch came from someone elses friggin packet yo
    constexpr ptr r_hitrad = 0x1ba5b0c;

    constexpr int strkid = 50016;   // same id as the row in WeaponInfoSpecial
    constexpr u32 tag = 0x7a11;   // game only sends 16 bits of this!! bigger = nobody else sees the beam
    constexpr u32 tagk = 0x7a12;  // same thing for the inkstrike
    static_assert(tag < 0x10000 && tagk < 0x10000);
    constexpr u32 hitmask = 0x0f099028;   // same one the 5.1 lasers use

    constexpr float muzy = 0.304f, muzz = 2.1306f;
    constexpr float legs = 0.7951f;
    constexpr float ahead = 0.6f;
    constexpr float wide = 0.9f;
    constexpr float step = 0.35f;   // floor further down than this = you popped it mid air
    constexpr float shknear = 6, shkfar = 30;

    constexpr float sky = 150, blow = 9, ceil_ = 15;
    constexpr int upfor = 60, fallat = 41, landat = 150;   // frames since launch. falling noise is 109 long so it ends right when it hits
    constexpr int grow = 90, stay = 180;   // tornado, grow has to match RadiusSpreadFrame in params
    constexpr u32 b_ok = 1, b_map = 8, b_fire = 0x20;

    // what the game has here before sr/other menus get to it
    constexpr u32 ogl[][2] = {
        { 0x1ba4bb0, 0xaa1f03f8 }, { 0x1ba4c84, 0xbd404f60 }, { 0x1ba4d9c, 0xaa1f03f8 }, { 0x1ba4e78, 0xb9404b3b },
        { 0x1ba4ed4, 0xaa1f03f8 }, { 0x1ba4ee0, 0xaa1f03f8 }, { 0x1ba4fa0, 0xb9404388 }, { 0x1ba50e8, 0xf9408668 },
        { 0x1ba50ec, 0x90021c95 }, { 0x1ba50f0, 0xb9403909 }, { 0x1ba50f4, 0xf940190a }, { 0x1ba50f8, 0xf900f26a },
        { 0x1ba50fc, 0xb901ea69 }, { 0x1ba5100, 0x9107b269 }, { 0x1ba5104, 0xf843c10b }, { 0x1ba5108, 0xb940450a },
        { 0x1ba510c, 0xf900012b }, { 0x1ba5110, 0xf946c694 }, { 0x1ba5114, 0xb901f66a }, { 0x1ba516c, 0xaa1f03f8 },
        { 0x1ba5240, 0xbd403f60 }, { 0x1ba5394, 0x36002500 }, { 0x1ba5624, 0xf84443e8 }, { 0x1ba5638, 0xbd004a60 },
        { 0x1ba565c, 0xf846c3e8 }, { 0x1ba5a1c, 0xaa1f03f9 }, { 0x1ba5b00, 0xbd404ac8 }, { 0x1ba5b5c, 0x1280000a },
        { 0x1ba5c9c, 0xa904abe8 }, { 0x1ba5df0, 0x52800408 }, { 0x1ba5df4, 0xb9020fe8 }, { 0x1ba5df8, 0x94bb312a },
        { 0x1ba5e64, 0xaa1f03f9 }, { 0x1ba5f30, 0xb94032c8 }, { 0x1ba6260, 0xaa1f03f7 }, { 0x1ba6334, 0xbd404740 },
        { 0x1ba6ec4, 0xaa1f03f8 }, { 0x1ba6fa0, 0xbd403760 }, { 0x1ba71a0, 0xbd41e342 }, { 0x1ba71a4, 0x529999a8 },
        { 0x1ba71a8, 0x72a53988 }, { 0x1ba71ac, 0x1e270104 }, { 0x1ba7298, 0xaa1f03f9 }, { 0x1ba7374, 0xbd403b62 },
        { 0x1ba73dc, 0xb9407109 }, { 0x1ba7400, 0x52800024 }, { 0x1ba7420, 0x1409a52c },
    };

    struct v3 { float x, y, z; };
    struct fxh { u64 a, b, c, d; };

    struct wail { ptr wep; u64 hnd; int id; fxh fx; int idle; };
    struct beam { ptr p; bool net, shot; u32 age; };
    struct want { bool on, net; u32 who; };
    struct hnd { u64 h; int id; };
    struct strk { ptr wep; hnd rk, bl; bool pick; int homed, seen; float home; v3 to; };
    struct drop { bool on, net, fell, hit; hnd rk, bl; u8 who[0x18]; int kd, team; u32 wid; int t0; v3 to; fxh tw, mk[4]; int tries; };

    wail wails[16];
    beam beams[16];
    want wants[16];
    strk strks[16];
    drop drops[16];
    bool plhit = false;
    bool mapup = false, mapmine = false;
    bool xup = false;
    ptr card = 0;   // the names + gear screen, only set while its showing
    ptr me = 0;
    alignas(16) u8 argbuf[0x100];
    void* larg = nullptr;

    template<class T> T fn(ptr o) { return reinterpret_cast<T>(exl::util::modules::GetTargetOffset(o)); }
    template<class T> T& at(ptr b, ptr o) { return *reinterpret_cast<T*>(b + o); }
    template<class T> T vf(ptr o, ptr s) { return reinterpret_cast<T>(at<ptr>(at<ptr>(o, 0), s)); }
#define cameby(o) (reinterpret_cast<ptr>(__builtin_return_address(0)) == fn<ptr>(o))

    // arg ctor wants a heap so give it one that only knows about argbuf
    u8* argto = argbuf;
    void* fakealc(void*, u64 n, u64) { return n <= sizeof argbuf ? argto : nullptr; }
    void* const fakevt[16] = { 0, 0, 0, 0, 0, 0, reinterpret_cast<void*>(&fakealc) };
    struct { void* const* vt; } fakeheap = { fakevt };

    wail* wget(ptr w) {
        if (w) for (auto& s : wails) if (s.wep == w) return &s;
        return nullptr;
    }

    wail* wnew(ptr w) {
        wail* s = wget(w);
        if (!s) for (auto& q : wails) if (!q.wep) { s = &q; break; }
        if (!s) s = &wails[0];
        *s = wail{};
        s->wep = w;
        return s;
    }

    beam* bget(ptr b) {
        if (b) for (auto& s : beams) if (s.p == b) return &s;
        return nullptr;
    }

    void wantadd(u32 who, bool net) {
        want* s = &wants[0];
        for (auto& q : wants) if (!q.on) { s = &q; break; }
        *s = { true, net, who };
    }

    bool wanttake(ptr b, u32 who) {
        for (auto& q : wants) {
            if (!q.on || q.who != who) continue;
            q.on = false;
            beam* s = &beams[0];
            for (auto& e : beams) if (!e.p) { s = &e; break; }
            *s = { b, q.net, false, 0 };
            return true;
        }
        return false;
    }

    strk* sget(ptr w) {
        if (w) for (auto& s : strks) if (s.wep == w) return &s;
        return nullptr;
    }

    // lasers nobody gave settings to (meows own wail). real code reads them without checking and dies
    u64 yes(void*, void*) { return 1; }
    void* const okvt[4] = { reinterpret_cast<void*>(&yes) };
    struct {
        void* const* vt = okvt;
        u64 pad[5] = {};
        int dmg = 100, gap = 8;
        float push = 600, len = 270;
        int stay = 225;
        float rad = 4.5f;
        int grow = 30, hold = 90;
        u64 more[8] = {};
    } spare;
    static_assert(offsetof(decltype(spare), dmg) == 0x30);
    struct { void* p; u32 x, id; } sparhnd = { &spare, 0, 1 };

    void lzfill(ptr g) {
        ptr h = at<ptr>(g, 0x70);
        if (h && at<ptr>(h, 0) && at<int>(h, 0xc) == at<int>(g, 0x78)) return;
        at<void*>(g, 0x70) = &sparhnd;
        at<u32>(g, 0x78) = sparhnd.id;
        wlog("laser with no settings, gave it ours");
    }

    bool norm(float* v) {
        float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (!(l > 1e-6f)) return false;
        for (int i = 0; i < 3; i++) v[i] /= l;
        return true;
    }

    // r = side, u = up, f = where its pointing
    bool axes(const float* d, float* r, float* u, float* f) {
        for (int i = 0; i < 3; i++) f[i] = d[i];
        if (!norm(f)) return false;
        r[0] = f[2]; r[1] = 0; r[2] = -f[0];
        if (!norm(r)) return false;
        u[0] = f[1] * r[2] - f[2] * r[1];
        u[1] = f[2] * r[0] - f[0] * r[2];
        u[2] = f[0] * r[1] - f[1] * r[0];
        return norm(u);
    }

    v3 thunaim(ptr p) {
        v3 b = { at<float>(p, 0x578), at<float>(p, 0x57c), at<float>(p, 0x580) };
        float a = at<float>(p, 0x584);
        ptr m = at<ptr>(p, 0x6b8), s = at<ptr>(p, 0x5c8);
        if (m && (vf<u64 (*)(ptr)>(m, 0xb0)(m) & 1)) a = vf<float (*)(ptr, float)>(m, 0xb8)(m, a);
        else if (!s) a = fn<float (*)(float)>(a_angdef)(a);
        return fn<v3 (*)(v3*, float)>(a_aimdir)(&b, a);
    }

    bool handmtx(ptr w, float* m) {
        ptr mdl = at<ptr>(w, 0x110);
        int16_t sk = at<int16_t>(w, 0x3f8);
        if (!mdl || sk < 0) return false;
        ptr o = at<ptr>(at<ptr>(at<ptr>(mdl, 0x40), sk * 8), 0);
        vf<void (*)(ptr, float*, long)>(o, 0x78)(o, m, at<int16_t>(w, 0x3fa));
        return true;
    }

    // copy of the ray the chump uses to find its floor. n = way the surface faces
    bool thunray(const float* a, const float* b, float* h, float* n) {
        alignas(16) u8 buf[0x200] = {};
        ptr q = (ptr)buf, fl = q + 0x128;
        at<ptr>(q, 0) = *fn<ptr*>(a_rayvt) + 0x10;
        memcpy((void*)(q + 8), a, 12);
        memcpy((void*)(q + 0x14), b, 12);
        at<u32>(q, 0x3c) = 0xbf800000;
        at<ptr>(q, 0x60) = fl;
        at<u32>(q, 0x90) = 1;
        at<u32>(q, 0x114) = 1;
        at<ptr>(fl, 0) = *fn<ptr*>(a_filvt) + 0x10;
        at<u32>(fl, 8) = 1;
        at<u32>(fl, 0xc) = 8;   // 8 = stage only
        at<u32>(fl, 0x10) = ~0u;
        at<u64>(fl, 0x18) = ~0ull;
        at<u32>(fl, 0x28) = 1;
        ptr t = fn<ptr (*)(u32)>(a_tls)(*fn<u32*>(a_tlskey));
        if (t && at<ptr>(t, 8)) {
            ptr c = at<ptr>(at<ptr>(t, 8), 0x348);
            int k = 0;
            if (at<u8>(**fn<ptr**>(a_rayflg), 0x190)) k = at<u8>(c, 0x38) ? -1 : at<int16_t>(c, 0x36);
            if (k < 1) k = at<u8>(c, 0x39) == 0xff ? -1 : at<u8>(c, 0x39);
            at<int16_t>(fl, 0x32) = k + 1;
        }
        ptr w = at<ptr>(**fn<ptr**>(a_phys), 0xe8);
        vf<void (*)(ptr)>(q, 0x48)(q);
        u32 id = vf<u32 (*)(ptr)>(q, 0x18)(q);
        ptr lk = vf<ptr (*)(ptr, u32)>(w, 0x30)(w, id);
        vf<void (*)(ptr)>(lk, 0x18)(lk);
        vf<void (*)(ptr, ptr)>(q, 0x50)(q, 0);
        vf<void (*)(ptr)>(q, 0x58)(q);
        vf<void (*)(ptr)>(lk, 0x20)(lk);
        if (!at<u8>(q, 0x20)) return false;
        memcpy(h, (void*)(q + 0x24), 12);
        memcpy(n, (void*)(q + 0x30), 12);
        return true;
    }

    // how much of the way to b is free, slopes you can stand on dont count
    float wallfree(const float* a, const float* v, float len) {
        float b[3], h[3], n[3];
        for (int i = 0; i < 3; i++) b[i] = a[i] + v[i] * len;
        if (!thunray(a, b, h, n) || n[1] > 0.64f) return len;
        float t = 0;
        for (int i = 0; i < 3; i++) t += (h[i] - a[i]) * v[i];
        return t < 0 ? 0 : t;
    }

    bool flory(float x, float z, float top, float bot, float* y) {
        float a[3] = { x, top, z }, b[3] = { x, bot, z }, h[3], n[3];
        if (!thunray(a, b, h, n)) return false;
        *y = h[1];
        return true;
    }

    // parts of the model that can touch stuff, measured from the horn mouth
    constexpr float feet[6][3] = {
        { 0.56f, -1.099f, -1.308f }, { -0.56f, -1.099f, -1.308f },
        { 0.39f, -0.555f, -2.165f }, { -0.39f, -0.555f, -2.165f },
        { 0, -0.745f, -0.377f }, { 0, 0, 0 },
    };

    // on the ground it sits at your feet, mid air it stays where you popped it. keeps out of walls either way
    void thunput(const float* ft, const float* r, const float* u, const float* f, const float* fl, float* o) {
        float g = ft[1], c[3], go = ahead, sd = 0;
        bool gnd = flory(ft[0], ft[2], ft[1] + 1.0f, ft[1] - step, &g);
        c[0] = ft[0]; c[1] = g + legs + muzy; c[2] = ft[2];
        float rv[3] = { -r[0], -r[1], -r[2] };
        float a = wallfree(c, r, wide), b = wallfree(c, rv, wide);
        if (a < wide) sd -= wide - a;
        if (b < wide) sd += wide - b;
        for (int k = -1; k <= 1; k++) {
            float e[3], len = ahead + muzz + 0.15f;
            for (int i = 0; i < 3; i++) e[i] = c[i] + r[i] * (sd + k * 0.7f);
            float w = wallfree(e, f, len);
            if (ahead - (len - w) < go) go = ahead - (len - w);
        }
        for (int i = 0; i < 3; i++) o[i] = ft[i] + r[i] * sd + fl[i] * go + u[i] * muzy + f[i] * muzz;
        o[1] += g - ft[1] + legs;
        float up = gnd ? -100 : 0;   // in the air only ever push it up
        for (auto& p : feet) {
            float w[3], y;
            for (int i = 0; i < 3; i++) w[i] = o[i] + r[i] * p[0] + u[i] * p[1] + f[i] * p[2];
            if (flory(w[0], w[2], g + 1.2f, g - 0.6f, &y) && y - w[1] > up) up = y - w[1];
        }
        if (up > -100) o[1] += up;
    }

    // where the horn ends up if you dropped it right now. launch + guide both use this so they cant drift apart
    bool wailspot(ptr w, ptr p, const float* face, float* o, float* d) {
        float m[12];
        if (!handmtx(w, m)) return false;
        bool ok = false;
        if (p) {
            v3 a = thunaim(p);
            d[0] = a.x; d[1] = a.y; d[2] = a.z;
            ok = norm(d);
        }
        if (!ok && face) {
            d[0] = face[0]; d[1] = 0; d[2] = face[2];
            ok = norm(d);
        }
        float r[3], u[3], f[3];
        if (!ok || !axes(d, r, u, f)) return false;
        float ft[3] = { m[3], m[7] - legs, m[11] };
        if (p) for (int i = 0; i < 3; i++) ft[i] = at<float>(p, 0x58 + i * 4);
        float fl[3] = { d[0], 0, d[2] };
        norm(fl);
        thunput(ft, r, u, f, fl, o);
        return true;
    }

    void camshk(const char* n, float k) {
        ptr c = at<ptr>(*fn<ptr*>(a_camptr), 0);
        if (c) c = at<ptr>(c, 0xf0);
        if (!c) return;
        struct hh { ptr h; u32 id; };
        hh s = fn<hh (*)(ptr, const char**)>(a_shake)(c, &n);
        if (s.h && at<u32>(s.h, 0x10) == s.id) at<float>(s.h, 0x28) = k;
    }

    // whoever is playing on this console
    ptr plnum(int i) {
        ptr g = *fn<ptr*>(a_plys);
        if (!g) return 0;
        if (i < 0 || i >= at<int>(g, 0xc8)) return 0;
        ptr e = at<ptr>(at<ptr>(g, 0xd0), i * 8);
        if (!e) return 0;
        ptr l = at<ptr>(e, 0x10);
        int id = at<int>(e, 0x18);
        if (id == -1 || !l || at<int>(l, 0x88) != id) return 0;
        ptr a = at<ptr>(l, 0x80);
        return a && (u32)(at<int>(a, 0x24) - 7) >= 5 ? a : 0;
    }

    ptr mypl() {
        ptr g = *fn<ptr*>(a_plys);
        return g ? plnum(at<int>(g, 0xdcd4)) : 0;
    }

    // 1 right next to the beam, 0 when its too far to care
    float shknum(ptr b) {
        ptr a = mypl();
        if (!a) return 0;
        const float *s = &at<float>(b, 0x1e0), *d = &at<float>(b, 0x1ec), *p = &at<float>(a, 0x28c);
        float v[3], t = 0, l = 0;
        for (int i = 0; i < 3; i++) { v[i] = p[i] - s[i]; t += v[i] * d[i]; }
        if (t < 0) t = 0;
        for (int i = 0; i < 3; i++) { v[i] -= d[i] * t; l += v[i] * v[i]; }
        l = sqrtf(l);
        if (!(l < shkfar)) return 0;
        return l <= shknear ? 1 : (shkfar - l) / (shkfar - shknear);
    }

    bool fxok(u64 h, u64 id) { return h && at<u32>(h, 0x20) == (u32)id; }

    void guidoff(wail* s) {
        if (fxok(s->fx.a, s->fx.b) || fxok(s->fx.c, s->fx.d)) fn<void (*)(fxh*)>(a_fxkill)(&s->fx);
        s->fx = fxh{};
    }

    void fxput(fxh& h, const float* x, const float* y, const float* z, const float* o) {
        if (!fxok(h.a, h.b)) return;
        float* m = &at<float>(h.a, 0xe0);
        for (int i = 0; i < 3; i++) { m[i * 4] = x[i]; m[i * 4 + 1] = y[i]; m[i * 4 + 2] = z[i]; m[i * 4 + 3] = o[i]; }
        at<u32>(h.a, 0x1a4) |= 8;
    }

    // aim guide, thin rings stuck to your aim. skinnier than the wave on purpose, size is in elink not here but #good luck editing it
    void guid(wail* s, ptr p) {
        float o[3], d[3], r[3], u[3], f[3];
        s->idle = 0;
        if (!wailspot(s->wep, p, nullptr, o, d) || !axes(d, r, u, f)) { guidoff(s); return; }
        ptr xl = at<ptr>(s->wep, 0x5e0);
        if (!xl) return;
        if (!fxok(s->fx.a, s->fx.b)) {
            const char* k = "CenterGuide";
            s->fx = vf<fxh (*)(ptr, const char**, int)>(xl, 0)(xl, &k, 2);
            wlog("wail: guide %d", fxok(s->fx.a, s->fx.b));
        }
        fxput(s->fx, r, u, f, o);   // rings go along z, same as the real shot
    }

    void standup(ptr b) {
        ptr a = at<ptr>(b, 0x10);
        float r[3], u[3], f[3], m[12];
        if (!a || !axes(&at<float>(b, 0x1ec), r, u, f)) return;
        for (int i = 0; i < 3; i++) {
            m[i * 4] = r[i]; m[i * 4 + 1] = u[i]; m[i * 4 + 2] = f[i];
            m[i * 4 + 3] = at<float>(b, 0x1e0 + i * 4);
        }
        fn<void (*)(ptr, const float*)>(a_setmtx)(a, m);
        fn<void (*)(ptr, float)>(a_setscl)(a, 1.0f);
    }

    int now() { ptr c = **fn<ptr**>(a_clock); return c ? at<int>(c, 0x150) : 0; }

    ptr padp() {
        ptr g = **fn<ptr**>(a_padmgr);
        return g ? fn<ptr (*)(ptr, u32, ptr)>(a_padget)(g, at<u32>(g, 0x110), *fn<ptr*>(a_padkey)) : 0;
    }

    hnd phnd(ptr prm) { return { fn<u64 (*)(ptr)>(a_phnd)(prm), at<int>(at<ptr>(prm, 0x28), 0xc) }; }

    int teamof(ptr a) {
        if (!a || at<u32>(a, 0x200) <= 0x18) return -1;
        ptr c = at<ptr>(at<ptr>(a, 0x208), 0xc0);
        if (c) c = at<ptr>(c, 0x20);
        if (c) c = at<ptr>(c, 0x108);
        if (c) c = at<ptr>(c, 8);
        return c ? at<int>(c, 0x6b8) : -1;
    }

    // only the map itself + your teams squids while you aim. ring stays and is as big as the tornado
    void mapbare(ptr m) {
        ptr c = at<ptr>(m, 0x2e8), ly = at<ptr>(m, 0x2e0);
        if (!fxok(c, at<u64>(m, 0x2f0))) return;
        ptr a = mypl();
        int tm = teamof(a);
        bool pal[10];
        for (int i = 0; i < 10; i++) pal[i] = tm >= 0 && teamof(plnum(i)) == tm;
        for (ptr o = 0x308; o < 0xb60; o += 8) {
            if (o >= 0x378 && o < 0xb48) {   // 10 players, 0xc8 each. 8 and 0x18 are the squid
                ptr k = (o - 0x378) % 0xc8;
                if ((k == 8 || k == 0x18) && pal[(o - 0x378) / 0xc8]) continue;
            }
            ptr e = at<ptr>(m, o);
            u32 id = at<u32>(m, o + 8);
            if (e == c || (e & 7) || !id || e + 0x4000000 < c || e > c + 0x4000000) continue;
            if (!fxok(e, id)) continue;
            at<v3>(e, 0xd4) = v3{};
            at<u32>(e, 0x1a4) |= 0x20;
        }
        if (!a || !ly) return;
        auto prj = fn<void (*)(float*, const float*, ptr)>(a_msproj);
        float w[3] = { 0, at<float>(a, 0x290), 0 }, x[3] = { blow, w[1], 0 }, p[2] = {}, q[2] = {};
        prj(p, w, ly); prj(q, x, ly);
        float k = sqrtf((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1])) / 14;
        k = k < 1.5f ? 1.5f : k > 5 ? 5 : k;
        k *= 1 + 0.006f * abs(now() % 40 - 20);   // breathe a little
        at<v3>(c, 0xd4) = v3{ k, k, k };
        at<u32>(c, 0x1a4) |= 0x24;
    }

    // whatever is under the map cursor. game only goes world -> map so walk it backwards
    bool mapspot(ptr m, float roof, v3* out) {
        ptr ly = at<ptr>(m, 0x2e0), a = mypl();
        if (!ly || !a || !at<ptr>(ly, 0x78)) return false;
        const float *cu = &at<float>(m, 0xb74), *eye = &at<float>(at<ptr>(ly, 0x78), 0x38);
        auto prj = fn<void (*)(float*, const float*, ptr)>(a_msproj);
        float w[3] = { 0, at<float>(a, 0x290), 0 }, o[2] = {}, x[2] = {}, z[2] = {};
        bool ok = false;
        for (int i = 0; i < 12 && !ok; i++) {
            float wx[3] = { w[0] + 0.5f, w[1], w[2] }, wz[3] = { w[0], w[1], w[2] + 0.5f };
            prj(o, w, ly); prj(x, wx, ly); prj(z, wz, ly);
            float ex = cu[0] - o[0], ey = cu[1] - o[1];
            if (fabsf(ex) + fabsf(ey) < 0.2f) { ok = true; break; }
            float p = (x[0] - o[0]) * 2, q = (z[0] - o[0]) * 2, r = (x[1] - o[1]) * 2, s = (z[1] - o[1]) * 2;
            float dt = p * s - q * r;
            if (!(fabsf(dt) > 1e-6f)) break;
            w[0] += (ex * s - ey * q) / dt;
            w[2] += (ey * p - ex * r) / dt;
        }
        if (!ok || !(fabsf(w[0]) + fabsf(w[2]) < 2000)) { wlog("strike: cursor lost %.0f %.0f", cu[0], cu[1]); return false; }
        // high platforms are fine. way above spawn is a ceiling the map doesnt show, go through those
        float a0[3], far[3], v[3], h[3], n[3];
        for (int i = 0; i < 3; i++) { a0[i] = eye[i]; v[i] = w[i] - eye[i]; far[i] = eye[i] + v[i] * 1.5f; }
        norm(v);
        for (int k = 0; k < 12 && thunray(a0, far, h, n); k++) {
            if (h[1] > roof) { for (int i = 0; i < 3; i++) a0[i] = h[i] + v[i] * 0.4f; continue; }
            float y;
            if (n[1] < 0.5f && flory(h[0] + n[0] * 0.6f, h[2] + n[2] * 0.6f, h[1] + 0.1f, h[1] - 40, &y)) {
                h[0] += n[0] * 0.6f; h[1] = y; h[2] += n[2] * 0.6f;
            }
            memcpy(w, h, 12);
            break;
        }
        *out = { w[0], w[1], w[2] };
        wlog("strike: map %.0f %.0f is %.1f %.1f %.1f", cu[0], cu[1], w[0], w[1], w[2]);
        return true;
    }

    alignas(16) u8 rkbuf[0x100], blbuf[0x100];
    ptr rkarg = 0, blarg = 0;

    ptr argmk(ptr f, u8* b) {
        argto = b;
        fn<void* (*)(void*, void*)>(f)(nullptr, &fakeheap);
        argto = argbuf;
        return (ptr)b;
    }

    void argset(ptr g, const drop& d, v3 p, v3 v) {
        memcpy((void*)(g + 8), d.who, 0x18);
        at<int>(g, 8) = d.kd;
        at<u32>(g, 0xc) = d.wid;
        at<int>(g, 0x2c) = d.team;
        at<v3>(g, 0x30) = p;
        at<v3>(g, 0x3c) = v;
        at<float>(g, 0x48) = 0;
        at<u8>(g, 0x6d) = !d.net;
    }

    bool spwn(const char* n, ptr g) {
        if (!(fn<u32 (*)(void*, const char**, ptr)>(a_prep)(nullptr, &n, g) & 1)) { wlog("%s: prep no", n); return false; }
        return fn<u32 (*)(void*, void*, const char**, ptr, void*, int)>(a_spawn)(**fn<void***>(a_actmgr), nullptr, &n, g, nullptr, 1) & 1;
    }

    // nm = Missile going up, Fall coming down. Mark is the thing on the ground, Launch Spot
    // and Land are only there to make noise, the real ones move too fast to hear
    bool rokt(const char* nm, const drop& d, v3 a, v3 b, int end) {
        if (!rkarg) rkarg = argmk(a_rkarg, rkbuf);
        argset(rkarg, d, a, { 0, b.y > a.y ? 1.0f : -1.0f, 0 });
        at<int>(rkarg, 0x88) = end;
        at<v3>(rkarg, 0x8c) = b;
        at<u8>(rkarg, 0x98) = 1;
        at<u64>(rkarg, 0xa0) = d.rk.h;
        at<int>(rkarg, 0xa8) = d.rk.id;
        return spwn(nm, rkarg);
    }

    bool boom(const drop& d) {
        if (!blarg) blarg = argmk(a_blarg, blbuf);
        argset(blarg, d, d.to, { 0, 1, 0 });
        at<u64>(blarg, 0x70) = d.bl.h;
        at<int>(blarg, 0x78) = d.bl.id;
        at<int>(blarg, 0x80) = d.t0 + landat;
        return spwn("BulletBlastSpInkstrike", blarg);
    }

    void fxteam(fxh& h, int tm) {
        ptr st = h.a + 0x80, n = at<int>(h.a, 0x94);
        int k = 0;
        for (ptr e = at<ptr>(h.a, 0x88); e && e != st && k < 16; e = at<ptr>(e, 8), k++) {
            ptr q = at<ptr>(e - n, 0xb0);
            if (!q || at<int>(e - n, 0xb8) != at<int>(q, 0x54) || !at<ptr>(q, 0x1f0)) continue;
            at<int>(at<ptr>(q, 0x1f0), 0xc) = tm == 3 || tm == -1 ? 0 : tm;
        }
    }

    // same width as the ink on the ground, then it closes up at the end so it doesnt just vanish.
    // has to be in fxfin, the game writes its own size every frame and wins anywhere else
    int drpn = 0;
    constexpr float marksz = 0.75f;

    // is this one of our tornados
    bool twis(ptr q, drop** o) {
        for (auto& d : drops) if (d.on) if (fxok(d.tw.a, d.tw.b)) {
            ptr h = d.tw.a, e = at<ptr>(h, 0x88);
            if (e && e != h + 0x80 && at<ptr>(e - at<int>(h, 0x94), 0xb0) == q) { *o = &d; return true; }
        }
        return false;
    }

    // which part of the marker is this
    int mkis(ptr e) {
        ptr q = at<ptr>(e, 0x80);
        for (auto& d : drops) if (d.on) for (auto& h : d.mk) if (fxok(h.a, h.b)) {
            ptr z = at<ptr>(h.a, 0x88);
            if (!z || z == h.a + 0x80 || at<ptr>(z - at<int>(h.a, 0x94), 0xb0) != q) continue;
            int k = 0;
            for (ptr p = at<ptr>(q, 0x180); p && k < 8; p = at<ptr>(p, 0x88), k++) if (p == e) return k;
        }
        return -1;
    }

    void fxsize(ptr h) {
        for (auto& d : drops) {
            if (!d.on) continue;
            for (auto& q : d.mk) if (h == q.a && fxok(q.a, q.b)) {   // sits at 0 0 0 if you dont put it there yourself
                static const float x[3] = { 1, 0, 0 }, y[3] = { 0, 1, 0 }, z[3] = { 0, 0, 1 };
                fxput(q, x, y, z, &d.to.x);
                at<v3>(h, 0xd4) = v3{ marksz, marksz, marksz };
                at<u32>(h, 0x1a4) |= 0x29;
                return;
            }
        }
    }

    void fxgo(drop& d, int n) {
        if (fxok(d.tw.a, d.tw.b)) {
            if (n >= landat + stay) fn<void (*)(fxh*)>(a_fxkill)(&d.tw);
            else fxteam(d.tw, d.team);
        }
        for (auto& q : d.mk) if (fxok(q.a, q.b)) {
            if (n >= landat) fn<void (*)(fxh*)>(a_fxkill)(&q);
            else fxteam(q, d.team);
        }
    }

    fxh fxnew(ptr b) {
        ptr a = at<ptr>(b, 0x10);
        if (!a || at<u32>(a, 0x200) <= 0xd || !at<ptr>(a, 0x208)) return fxh{};
        ptr xl = at<ptr>(at<ptr>(a, 0x208), 0x68);
        if (!xl) return fxh{};
        const char* k = "Burst";
        fxh h = fn<fxh (*)(ptr, const char**, int)>(a_play)(xl, &k, 2);
        return fxok(h.a, h.b) ? h : fxh{};
    }

    // called from inside the tornado. all the growing and closing is in the effect itself now (SpThunderTornado)
    void twist(ptr b) {
        ptr g = at<ptr>(b, 0x108);
        if (!g) return;
        for (auto& d : drops) {
            if (!d.on || !d.hit) continue;
            if (at<int>(g, 0x80) != d.t0 + landat || at<int>(g, 0x2c) != d.team || fabsf(at<float>(g, 0x30) - d.to.x) + fabsf(at<float>(g, 0x38) - d.to.z) > 1) continue;
            int a = now() - d.t0 - landat;
            if (a > 20 || d.tw.a || d.tries > 20) return;
            d.tw = fxnew(b);
            bool ok = d.tw.a;
            if (ok) fxteam(d.tw, d.team);
            else d.tries++;
            if (ok || d.tries == 1) wlog("strike: tornado fx %d f%d", ok, a);
            return;
        }
    }

    // the glitchy hologram thing on the spot. only lasts a second so keep starting it till the rocket is there
    void marky(ptr b) {
        ptr g = at<ptr>(b, 0x108);
        if (!g) return;
        for (auto& d : drops) {
            if (!d.on || at<int>(g, 0x88) != d.t0 + landat + 1) continue;
            if (fabsf(at<float>(g, 0x8c) - d.to.x) + fabsf(at<float>(g, 0x94) - d.to.z) > 1) continue;
            int a = now() - d.t0;
            if (a >= landat) return;
            for (int i = 0; i < 4; i++) {
                if (a < i * 40 || d.mk[i].a) continue;
                d.mk[i] = fxnew(b);
                if (!d.mk[i].a) return;
                fxteam(d.mk[i], d.team);
                float* m = &at<float>(d.mk[i].a, 0xe0);
                wlog("strike: mark %d f%d at %.1f %.1f %.1f %.2f", i, a, m[3], m[7], m[11], m[0]);
            }
            return;
        }
    }

    // "Deploy!" over the map. the normal way in gives up when some menu flags are set so go around it
    void cardgo() {
        static int said = 0;
        plhit = false;
        fn<void (*)(int)>(a_plshow)(strkid);
        int id = *at<int*>(fn<ptr>(a_plid), 0);
        ptr l = *at<ptr*>(fn<ptr>(a_scrs), 0), m = *at<ptr*>(fn<ptr>(a_uimg), 0);
        if (!id || !l || !m) return;
        ptr q = at<ptr>(l, 0x28);
        u32 i = vf<u32 (*)(ptr, int)>(q, 0x48)(q, id);
        if (i >= at<u32>(l, 8)) return;
        ptr u = at<ptr>(at<ptr>(l, 0x10), i * 8);
        if (!u) return;
        bool nat = plhit;
        if (!nat) fn<void (*)(ptr, int)>(a_plgd)(u, strkid);
        if (said++ % 60 == 0 && said < 600)
            wlog("strike: card nat=%d mg %d %d %d cur=%d bad=%d on=%d off=%d left=%d st %d %d", nat, at<int>(m, 0xd0), at<u8>(m, 0x11c), at<u8>(m, 0x11e),
                at<int>(u, 0x21c), at<int>(u, 0x220), at<u8>(u, 0x225), at<u8>(u, 0x226), at<int>(u, 0x218), at<u8>(u, 0x16d), at<u8>(u, 0x16e));
    }

    // runs every frame for everybodys strikes
    void dropgo() {
        int t = now(), k = 0;
        for (auto& d : drops) k += d.on;
        drpn = k;
        for (auto& d : drops) {
            if (!d.on) continue;
            int n = t - d.t0;
            if (n < -60 || n > landat + stay + 5) { d.on = false; continue; }
            fxgo(d, n);
            if (!d.fell && n >= fallat) {
                d.fell = true;
                rokt("BulletSpInkstrikeFall", d, { d.to.x, d.to.y + sky, d.to.z }, d.to, d.t0 + landat);
                rokt("BulletSpInkstrikeSpot", d, d.to, { d.to.x, d.to.y + 0.2f, d.to.z }, d.t0 + landat + 10);
            }
            if (n < landat || d.hit) continue;
            d.hit = true;
            bool ok = boom(d);
            rokt("BulletSpInkstrikeLand", d, d.to, { d.to.x, d.to.y + 0.2f, d.to.z }, t + 90);
            wlog("strike: boom ok=%d %s f%d", ok, d.net ? "net" : "mine", n);
        }
    }

    u32 thunstrk(strk* s, ptr sh, ptr pkt, u32 tick, bool net) {
        ptr w = s->wep;
        v3 to;
        if (net) {
            if (!pkt || at<u32>(pkt, 0) != tagk) { wlog("strike: net launch no tag"); return 0; }
            to = at<v3>(pkt, 8);
            if (!(fabsf(to.x) + fabsf(to.y) + fabsf(to.z) < 1e5f)) { wlog("strike: net launch junk"); return 0; }
        } else {
            if (!s->pick) return 0;
            to = s->to;
            at<u32>(w, 0x444) = tagk;
            at<v3>(w, 0x44c) = to;
            at<v3>(w, 0x458) = v3{ 0, 0, 1 };
        }
        drop* d = &drops[0];
        for (auto& q : drops) if (!q.on) { d = &q; break; }
        *d = drop{};
        d->net = net; d->rk = s->rk; d->bl = s->bl; d->to = to;
        memcpy(d->who, (void*)(sh + 8), 0x18);
        int kd = at<int>(w, 0x118) - 1, t = now();
        d->kd = kd >= 0 && kd <= 2 ? kd : 2;
        d->wid = at<u32>(w, 0x11c);
        d->team = at<int>(sh, 0x2c);
        d->t0 = (u32)(t - (int)tick + 5) < 90 ? (int)tick : t;
        float m[12];
        v3 a = to;
        if (handmtx(w, m)) a = { m[3], m[7] + 0.5f, m[11] };
        d->on = true;
        bool ok = rokt("BulletSpInkstrikeMissile", *d, a, { a.x, a.y + sky, a.z }, d->t0 + upfor);
        rokt("BulletSpInkstrikeLaunch", *d, a, { a.x, a.y + 0.2f, a.z }, d->t0 + landat);
        rokt("BulletSpInkstrikeMark", *d, to, { to.x, to.y + 0.2f, to.z }, d->t0 + landat + 1);
        s->pick = false;
        s->seen = -999;
        if (!net) camshk("FuwaStrong", 1.0f);
        wlog("strike: %s rocket=%d who=%x team=%d late=%d to %.1f %.1f %.1f", net ? "net" : "mine", ok, at<u32>(sh, 0x1c), d->team, t - d->t0, to.x, to.y, to.z);
        return 1;
    }

    // how wide the wave is drawn, n frames after it fires. first ~half second is the
    // big flash (tube goes .12 -> 1 -> 1.04, times 1.2), after that its just the normal tube
    float wavwide(float n) {
        float t = n / 30.0f;
        if (t >= 1) return 1;
        if (t < 0.72f) return 1.2f * (0.12f + 0.88f * t / 0.72f);
        return 1.2f - 0.2f * (t - 0.72f) / 0.28f;
    }
}

HOOK_DEFINE_TRAMPOLINE(fwinit) {
    static u64 Callback(ptr w, ptr* inf) {
        u64 ret = Orig(w, inf);
        if (wail* old = wget(w)) old->wep = 0;
        if (strk* old = sget(w)) old->wep = 0;
        if (!(ret & 1) || !inf || !inf[0]) return ret;
        ptr cmp = at<ptr>(inf[0], 0x208);
        if (!cmp) return ret;
        ptr tbl = at<ptr>(cmp, at<u32>(inf[0], 0x200) < 0x18 ? 0 : 0xb8);
        if (!tbl) return ret;
        auto find = [&](const char* k) { return fn<ptr (*)(ptr, const char**)>(a_find)(tbl, &k); };
        ptr rk = find("MissileParam"), bl = rk ? find("BlastParam") : 0;
        if (bl) {
            strk* s = &strks[0];
            for (auto& q : strks) if (!q.wep) { s = &q; break; }
            *s = strk{};
            s->wep = w; s->rk = phnd(rk); s->bl = phnd(bl); s->seen = -999;
            wlog("strike: ready");
            return ret;
        }
        ptr prm = find("SuperLaserParam");
        if (!prm) return ret;   // normal super chump
        wail* s = wnew(w);
        s->hnd = fn<u64 (*)(ptr)>(a_phnd)(prm);
        s->id = at<int>(at<ptr>(prm, 0x28), 0xc);
        wlog("wail: ready");
        return ret;
    }
};

HOOK_DEFINE_TRAMPOLINE(fwtrig) {
    static void Callback(ptr act, ptr inp) {
        if (strk* s = sget(at<ptr>(act, 0x38))) {
            ptr p = padp();
            if (!p) return;
            int t = now();
            bool can = at<int>(act, 0x44) < 0 && !at<u8>(act, 0x48);
            if (can) {
                if (t - s->seen > 10 || t < s->seen) s->pick = false;
                s->seen = t;
            }
            u32 old = at<u32>(p, 8);
            at<u32>(p, 8) = s->pick ? old | b_fire : old & ~b_fire;   // no spot no launch
            Orig(act, inp);
            at<u32>(p, 8) = old;
            at<u32>(act, 0x40) = 0;
            return;
        }
        if (!wget(at<ptr>(act, 0x38))) { Orig(act, inp); return; }
        ptr own = at<ptr>(act, 0x58);
        me = own ? at<ptr>(own, 0x108) : 0;
        Orig(act, inp);
        at<u32>(act, 0x40) = 0;   // chump only has launcher 0, if this stays at 1 your next chump is a dud
        me = 0;
    }
};

HOOK_DEFINE_TRAMPOLINE(fwgnd) {
    static u64 Callback(ptr w, ptr own) { return wget(w) || sget(w) ? 1 : Orig(w, own); }
};

HOOK_DEFINE_TRAMPOLINE(fwtgt) {
    static u64 Callback(ptr w, v3* t, v3* p, ptr own, u64 x, u32 md) {
        if (!wget(w) && !sget(w)) return Orig(w, t, p, own, x, md);
        if (t) *t = v3{};
        if (p) *p = v3{};
        return 1;
    }
};

HOOK_DEFINE_TRAMPOLINE(fwaim) {
    static void Callback(ptr w, ptr own, u64 x) {
        if (sget(w)) return;
        wail* s = wget(w);
        if (!s) { Orig(w, own, x); return; }
        if (me) guid(s, me);
    }
};

HOOK_DEFINE_TRAMPOLINE(fwput) {
    static void Callback(ptr w) {
        wail* s = wget(w);
        ptr a = s || sget(w) ? at<ptr>(w, 0x10) : 0;
        float m[12];
        if (s && s->fx.a && ++s->idle > 3) guidoff(s);
        if (!a || !handmtx(w, m)) { Orig(w); return; }
        fn<void (*)(ptr, const float*)>(a_setmtx)(a, m);
        fn<void (*)(ptr, float)>(a_setscl)(a, 1.0f);
    }
};

HOOK_DEFINE_TRAMPOLINE(fwshot) {
    static u32 Callback(ptr w, ptr sh, ptr pkt, float* t, float* face, u32 ix, u32 tick) {
        bool net = cameby(r_net);
        if (strk* k = sget(w); k && sh) return thunstrk(k, sh, pkt, tick, net);
        wail* s = wget(w);
        if (!s || !sh) return Orig(w, sh, pkt, t, face, ix, tick);
        float o[3], d[3];
        if (net) {
            if (!pkt || at<u32>(pkt, 0) != tag) { wlog("wail: net launch no tag"); return 0; }
            memcpy(o, (void*)(pkt + 8), 12);
            memcpy(d, (void*)(pkt + 0x14), 12);
            if (!norm(d) || !(fabsf(o[0]) + fabsf(o[1]) + fabsf(o[2]) < 1e5f)) { wlog("wail: net launch junk"); return 0; }
        } else {
            guidoff(s);
            if (!wailspot(w, me, face, o, d)) { wlog("wail: no spot"); return 0; }
            // game sends these to everyone right after we return
            at<u32>(w, 0x444) = tag;
            memcpy((void*)(w + 0x44c), o, 12);
            memcpy((void*)(w + 0x458), d, 12);
        }
        if (!larg) {
            fn<void* (*)(void*, void*)>(a_lzarg)(nullptr, &fakeheap);
            larg = argbuf;
        }
        ptr g = (ptr)larg;
        memcpy((void*)(g + 8), (void*)(sh + 8), 0x18);
        int kd = at<int>(w, 0x118) - 1;
        at<int>(g, 8) = kd >= 0 && kd <= 2 ? kd : 2;   // 2 = special. NOT the team, that broke kill names
        at<u32>(g, 0xc) = at<u32>(w, 0x11c);
        at<int>(g, 0x2c) = at<int>(sh, 0x2c);
        memcpy((void*)(g + 0x30), o, 12);
        memcpy((void*)(g + 0x3c), d, 12);
        at<float>(g, 0x48) = 0;
        // is it mine. the shooters game decides who got hit, everyone elses copy has to say 0
        at<u8>(g, 0x6d) = !net;
        at<u64>(g, 0x70) = s->hnd;
        at<int>(g, 0x78) = s->id;
        void* nm = (void*)(w + 0x490);   // 0x488 is the vtable, dont
        if (!(fn<u32 (*)(void*, void*, void*)>(a_prep)(nullptr, nm, larg) & 1)) { wlog("wail: prep no"); return 0; }
        u32 ok = fn<u32 (*)(void*, void*, void*, void*, void*, int)>(a_spawn)(**fn<void***>(a_actmgr), nullptr, nm, larg, nullptr, 1) & 1;
        if (ok) {
            wantadd(at<u32>(g, 0x1c), net);
            if (!net) camshk("FuwaStrong", 1.0f);
        }
        wlog("wail: %s ok=%d who=%x team=%d at %.1f %.1f %.1f", net ? "net" : "mine", ok, at<u32>(g, 0x1c), at<int>(g, 0x2c), o[0], o[1], o[2]);
        return ok;
    }
};

HOOK_DEFINE_TRAMPOLINE(lzset) {
    static void Callback(ptr b) {
        ptr g = at<ptr>(b, 0x108);
        if (g) lzfill(g);
        Orig(b);
        if (beam* old = bget(b)) *old = beam{};   // actors get reused
        if (g && wanttake(b, at<u32>(g, 0x1c))) wlog("wail: beam who=%x mine=%d", at<u32>(g, 0x1c), at<u8>(g, 0x6d));
    }
};

HOOK_DEFINE_TRAMPOLINE(lzend) {
    static void Callback(ptr b) {
        if (beam* s = bget(b)) {
            wlog("wail: done after %u", s->age);
            *s = beam{};
        }
        Orig(b);
    }
};

HOOK_DEFINE_TRAMPOLINE(lztick) {
    static void Callback(ptr b) {
        Orig(b);
        beam* s = bget(b);
        if (!s) return;
        s->age++;
        standup(b);
        if (!s->shot && at<int>(b, 0x1a0) == 2) {
            s->shot = true;
            float k = s->net ? shknum(b) : 1;
            if (k > 0) camshk("ZigZagStrong", 1.5f * k);
        }
    }
};

HOOK_DEFINE_TRAMPOLINE(lzrad) {
    static float Callback(ptr b) {
        bool hit = cameby(r_hitrad);
        float r = Orig(b);
        if (!hit || !bget(b)) return r;
        float n = at<float>(b, 0x1a4), k = n / 30.0f;
        if (k <= 0) return 0;
        return r * wavwide(n) / (k < 1 ? k : 1);   // caller multiplies by k again
    }
};

// middle of the hit pass, right before it asks what the beam touches. grizz uses the same code so only touch ours
HOOK_DEFINE_INLINE(hitq) {
    static void Callback(exl::hook::InlineCtx* c) {
        if (!bget(c->X[20])) return;
        c->W[8] = hitmask;
        at<u32>(c->X[0], 0x118) &= ~2u;   // 5.1 one does this too, finds nothing without it
    }
};

HOOK_DEFINE_TRAMPOLINE(lzcb) {
    static void Callback(ptr self, ptr hit) {
        ptr b = at<ptr>(self, 8);
        beam* s = bget(b);
        if (s && s->age % 30 == 0) {
            float* c = *reinterpret_cast<float**>(**reinterpret_cast<ptr**>(hit + 0x38));
            float x = c[0] - at<float>(b, 0x1e0), y = c[1] - at<float>(b, 0x1e4), z = c[2] - at<float>(b, 0x1e8);
            wlog("wail: %s hit %.1f away, f%d", s->net ? "net" : "my", sqrtf(x * x + y * y + z * z), (int)at<float>(b, 0x1a4));
        }
        Orig(self, hit);
    }
};

// the big map. inkstrike keeps it open till you pick, A or ZR
HOOK_DEFINE_TRAMPOLINE(mscalc) {
    static void Callback(ptr m) {
        dropgo();
        int t = now();
        strk* s = nullptr;
        // you drop in from the sky so take the lowest of the first 10 secs
        if (ptr a = mypl()) for (auto& q : strks) if (q.wep && q.homed < 600) {
            float y = at<float>(a, 0x290);
            if (!q.homed++ || y < q.home) q.home = y;
        }
        for (auto& q : strks) if (q.wep && t >= q.seen && t - q.seen <= 3) s = &q;
        ptr p = s || mapmine ? padp() : 0;
        mapup = at<u8>(m, 0x108);
        if (!p) { Orig(m); return; }
        u32 old = at<u32>(p, 8), b = old;
        if (!s) {
            if (mapup) b |= b_map;   // ran out of time
            mapmine = false;
        } else if (s->pick) {
            b &= ~(b_ok | b_fire | b_map);
            if (mapup) b |= b_map;
            mapmine = false;
        } else {
            mapmine = true;
            b &= ~(b_ok | b_fire | b_map);   // A would super jump, X would close it
            if (!mapup) b |= b_map;
            else if ((old & (b_ok | b_fire)) && mapspot(m, s->home + ceil_, &s->to)) { s->pick = true; b |= b_map; mapmine = false; }
        }
        if (mapmine && mapup) {   // map was already up
            if (card) fn<void (*)(ptr)>(a_uihide)(card);
            if (xup) fn<void (*)()>(a_xhide)();
        }
        at<u32>(p, 8) = b;
        Orig(m);
        at<u32>(p, 8) = old;
        if (mapmine) mapbare(m);
        mapup = at<u8>(m, 0x108);
        if (mapmine && mapup) cardgo();
    }
};

HOOK_DEFINE_TRAMPOLINE(uishow) {
    static void Callback(ptr u) {
        if (at<ptr>(u, 0) == fn<ptr>(a_cardvt)) {
            if (mapmine) return;
            card = u;
        }
        Orig(u);
    }
};

HOOK_DEFINE_TRAMPOLINE(uihide) {
    static void Callback(ptr u) {
        if (at<ptr>(u, 0) == fn<ptr>(a_cardvt)) {
            if (card != u) return;
            card = 0;
        }
        Orig(u);
    }
};

// close button in the corner
HOOK_DEFINE_TRAMPOLINE(xshow) {
    static void Callback(u32 a) {
        if (mapmine) return;
        xup = true;
        Orig(a);
    }
};

HOOK_DEFINE_TRAMPOLINE(xhide) {
    static void Callback() {
        if (!xup && mapmine) return;
        xup = false;
        Orig();
    }
};

// dotted lines to your team
HOOK_DEFINE_TRAMPOLINE(mline) {
    static u64 Callback(float x, float y, float z, float w, u64 a, u64 b, u64 c, u64 d, u64 e, u64 f, u64 g, u64 h) {
        return mapmine ? 0 : Orig(x, y, z, w, a, b, c, d, e, f, g, h);
    }
};

// nothing else gets the card while youre aiming
HOOK_DEFINE_TRAMPOLINE(plgd) {
    static void Callback(ptr u, int id) {
        if (!mapmine || !mapup) { Orig(u, id); return; }
        if (id != strkid) return;
        plhit = true;
        u8 off = at<u8>(u, 0x226);
        at<u8>(u, 0x226) = 0;
        if (at<int>(u, 0x21c) != id) at<u8>(u, 0x225) = 0;
        Orig(u, id);
        at<u8>(u, 0x226) = off;
    }
};

// hud turns itself off while the map is up. ours has to stay
HOOK_DEFINE_INLINE(hudhid) {
    static void Callback(exl::hook::nx64::InlineCtx* c) {
        static u8 nah[0x120] = {};
        ptr u = c->X[19];
        if (mapmine && at<ptr>(u, 0) == fn<ptr>(a_plvt) && at<int>(u, 0x21c) == strkid) c->X[8] = (ptr)nah;
    }
};

HOOK_DEFINE_TRAMPOLINE(pltxt) {
    static void Callback(ptr u, ptr s, int id) {
        static const char k[] = "SpInkstrike";
        if (id != strkid || !s || at<int>(s, 0x10) < (int)sizeof k) { Orig(u, s, id); return; }
        memcpy(at<char*>(s, 8), k, sizeof k);
    }
};

// the rocket sits on your back while youre picking a spot. game does this for the 3 strikes one
// by name so ours just gets added next to it
HOOK_DEFINE_TRAMPOLINE(bktank) {
    static void Callback(ptr c, int id) {
        static const char* nm = "PlayerTank_TripleTornadoInk";   // has to have TripleTornado in it, game checks the name
        ptr cur = at<ptr>(c, 0x2c0);
        const char* cn = cur ? at<const char*>(cur, 0x50) : 0;
        bool on = cn && !strcmp(cn, nm);
        if (id != strkid) {
            if (on) fn<void (*)(ptr, ptr)>(a_tkrm)(c, c + 0x2c0);
            else {
                int k = 7;
                ptr f[4] = { fn<ptr>(a_tkfn), (ptr)&k, (ptr)&nm, 0 };
                fn<void (*)(ptr, void*)>(a_tkdrop)(c, f);
                at<void (*)(void*)>(f[0], 0x18)(f);
            }
            return Orig(c, id);
        }
        Orig(c, id);
        if (on) return;
        int n = fn<int (*)(int, const char**)>(a_tkid)(7, &nm);
        if (n < 0) { wlog("strike: no tank row"); return; }
        for (int i = 0; i < at<int>(c, 0xe0); i++) {   // already on its way
            ptr q = at<ptr*>(c, 0xe8)[i];
            if (!at<u8>(q, 0x41) && at<int>(q, 0x10) == 7 && at<int>(q, 0x14) == n) return;
        }
        int v = fn<int (*)(int, const char**)>(a_tkvar)(7, &nm);
        fn<void (*)(ptr, int, int, int, const char**, int)>(a_tkadd)(c, 7, n, v, &nm, 1);
        wlog("strike: tank on %d", n);
    }
};

// normal ones die the second theyre full size. ours stays a bit
HOOK_DEFINE_INLINE(blend) {
    static void Callback(exl::hook::nx64::InlineCtx* c) {
        if (c->W[8] != (u32)grow) return;
        c->W[8] = stay;
        twist(c->X[19]);
    }
};

// once its full size it kept painting while spinning, which rounds the swirl off into a circle
HOOK_DEFINE_INLINE(inkst) {
    static void Callback(exl::hook::nx64::InlineCtx* c) {
        if ((int)c->W[27] > grow) c->W[8] = 99999;
    }
};

HOOK_DEFINE_INLINE(fxfin) {
    static void Callback(exl::hook::nx64::InlineCtx* c) {
        if (drpn) fxsize(c->X[0]);
    }
};

// every effect in the game goes through these 2 so get out quick
HOOK_DEFINE_TRAMPOLINE(emmtx) {
    static void Callback(ptr q, float* m) {
        drop* d;
        if (!drpn || !twis(q, &d)) { Orig(q, m); return; }
        // real size and right on the spot, the game wants to blow it up and lift it
        float b[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, d->to.x, d->to.y, d->to.z, 1 };
        Orig(q, b);
    }
};

// rings in the middle burn white, the bands around it keep the team color
HOOK_DEFINE_TRAMPOLINE(emcol) {
    static void Callback(float x, float y, ptr e) {
        int i = drpn ? mkis(e) : -1;
        if (i >= 0) {
            static const float hot[3] = { 12, 3, 1 };
            float g = hot[i % 3];
            at<v3>(at<ptr>(e, 0x80), 0x130) = v3{ g, g, g };
        }
        Orig(x, y, e);
    }
};

HOOK_DEFINE_TRAMPOLINE(misl) {
    static void Callback(ptr b) {
        if (drpn) marky(b);
        Orig(b);
    }
};

void unmeow() {
    int n = 0;
    for (auto& e : ogl) {
        if (*fn<u32*>(e[0]) == e[1]) continue;
        exl::patch::CodePatcher p(e[0]);
        p.Write<u32>(e[1]);
        n++;
    }
    if (n) wlog("put back %d", n);
}

extern "C" void exl_main(void*, void*) {
    exl::hook::Initialize();
    unmeow();
    fwinit::InstallAtOffset(a_fwinit);
    fwtrig::InstallAtOffset(a_fwtrig);
    fwgnd::InstallAtOffset(a_fwgnd);
    fwtgt::InstallAtOffset(a_fwtgt);
    fwaim::InstallAtOffset(a_fwaim);
    fwput::InstallAtOffset(a_fwput);
    fwshot::InstallAtOffset(a_fwshot);
    lzset::InstallAtOffset(a_lzset);
    lzend::InstallAtOffset(a_lzend);
    lztick::InstallAtOffset(a_lztick);
    lzrad::InstallAtOffset(a_lzrad);
    lzcb::InstallAtOffset(a_lzcb);
    hitq::InstallAtOffset(a_hitq);
    mscalc::InstallAtOffset(a_mscalc);
    uishow::InstallAtOffset(a_uishow);
    uihide::InstallAtOffset(a_uihide);
    mline::InstallAtOffset(a_mline);
    blend::InstallAtOffset(a_blend);
    inkst::InstallAtOffset(a_inkst);
    fxfin::InstallAtOffset(a_fxfin);
    misl::InstallAtOffset(a_misl);
    emmtx::InstallAtOffset(a_emmtx);
    emcol::InstallAtOffset(a_emcol);
    plgd::InstallAtOffset(a_plgd);
    pltxt::InstallAtOffset(a_pltxt);
    hudhid::InstallAtOffset(a_hudhid);
    bktank::InstallAtOffset(a_tank);
    xshow::InstallAtOffset(a_xshow);
    xhide::InstallAtOffset(a_xhide);

    exl::patch::CodePatcher g(a_gauge);
    for (u32 op : { 0x1ac80a89u, 0x5100112au, 0x7100055fu, 0x54000089u, 0x1b08d134u }) g.Write<u32>(op);

    // game wont let effects last longer than they were made for, tornado vanished after 0.8s cause of it.
    // cap is 4x now, nothing else in elink goes over 1
    exl::patch::CodePatcher lc(a_lifcap);
    lc.Write<u32>(0x1e221001);
    wlog("subsdk4 up");
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT("Default exception handler called!");
}
