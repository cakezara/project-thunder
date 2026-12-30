#include "lib.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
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

    constexpr ptr r_net = 0x29df948;   // launch came from someone elses friggin packet yo
    constexpr ptr r_hitrad = 0x1ba5b0c;

    constexpr u32 tag = 0x7a11;   // game only sends 16 bits of this!! bigger = nobody else sees the beam
    static_assert(tag < 0x10000);
    constexpr u32 hitmask = 0x0f099028;   // same one the 5.1 lasers use

    constexpr float muzy = 0.304f, muzz = 2.1306f;
    constexpr float legs = 0.7951f;
    constexpr float ahead = 0.6f;
    constexpr float wide = 0.9f;
    constexpr float shknear = 6, shkfar = 30;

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

    wail wails[16];
    beam beams[16];
    want wants[16];
    ptr me = 0;
    alignas(16) u8 argbuf[0x100];
    void* larg = nullptr;

    template<class T> T fn(ptr o) { return reinterpret_cast<T>(exl::util::modules::GetTargetOffset(o)); }
    template<class T> T& at(ptr b, ptr o) { return *reinterpret_cast<T*>(b + o); }
    template<class T> T vf(ptr o, ptr s) { return reinterpret_cast<T>(at<ptr>(at<ptr>(o, 0), s)); }
#define cameby(o) (reinterpret_cast<ptr>(__builtin_return_address(0)) == fn<ptr>(o))

    // arg ctor wants a heap so give it one that only knows about argbuf
    void* fakealc(void*, u64 n, u64) { return n <= sizeof argbuf ? argbuf : nullptr; }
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

    // sit it on the floor and keep it out of walls
    void thunput(const float* ft, const float* r, const float* u, const float* f, const float* fl, float* o) {
        float g = ft[1], c[3], go = ahead, sd = 0;
        flory(ft[0], ft[2], ft[1] + 1.0f, ft[1] - 30.0f, &g);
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
        float up = -100;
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
    ptr mypl() {
        ptr g = *fn<ptr*>(a_plys);
        if (!g) return 0;
        int i = at<int>(g, 0xdcd4);
        if (i < 0 || i >= at<int>(g, 0xc8)) return 0;
        ptr e = at<ptr>(at<ptr>(g, 0xd0), i * 8);
        if (!e) return 0;
        ptr l = at<ptr>(e, 0x10);
        int id = at<int>(e, 0x18);
        if (id == -1 || !l || at<int>(l, 0x88) != id) return 0;
        ptr a = at<ptr>(l, 0x80);
        return a && (u32)(at<int>(a, 0x24) - 7) >= 5 ? a : 0;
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
        if (!(ret & 1) || !inf || !inf[0]) return ret;
        ptr cmp = at<ptr>(inf[0], 0x208);
        if (!cmp) return ret;
        ptr tbl = at<ptr>(cmp, at<u32>(inf[0], 0x200) < 0x18 ? 0 : 0xb8);
        if (!tbl) return ret;
        const char* n = "SuperLaserParam";
        ptr prm = fn<ptr (*)(ptr, const char**)>(a_find)(tbl, &n);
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
        if (!wget(at<ptr>(act, 0x38))) { Orig(act, inp); return; }
        ptr own = at<ptr>(act, 0x58);
        me = own ? at<ptr>(own, 0x108) : 0;
        Orig(act, inp);
        at<u32>(act, 0x40) = 0;   // chump only has launcher 0, if this stays at 1 your next chump is a dud
        me = 0;
    }
};

HOOK_DEFINE_TRAMPOLINE(fwgnd) {
    static u64 Callback(ptr w, ptr own) { return wget(w) ? 1 : Orig(w, own); }
};

HOOK_DEFINE_TRAMPOLINE(fwtgt) {
    static u64 Callback(ptr w, v3* t, v3* p, ptr own, u64 x, u32 md) {
        if (!wget(w)) return Orig(w, t, p, own, x, md);
        if (t) *t = v3{};
        if (p) *p = v3{};
        return 1;
    }
};

HOOK_DEFINE_TRAMPOLINE(fwaim) {
    static void Callback(ptr w, ptr own, u64 x) {
        wail* s = wget(w);
        if (!s) { Orig(w, own, x); return; }
        if (me) guid(s, me);
    }
};

HOOK_DEFINE_TRAMPOLINE(fwput) {
    static void Callback(ptr w) {
        wail* s = wget(w);
        ptr a = s ? at<ptr>(w, 0x10) : 0;
        float m[12];
        if (s && s->fx.a && ++s->idle > 3) guidoff(s);
        if (!s || !a || !handmtx(w, m)) { Orig(w); return; }
        fn<void (*)(ptr, const float*)>(a_setmtx)(a, m);
        fn<void (*)(ptr, float)>(a_setscl)(a, 1.0f);
    }
};

HOOK_DEFINE_TRAMPOLINE(fwshot) {
    static u32 Callback(ptr w, ptr sh, ptr pkt, float* t, float* face, u32 ix, u32 tick) {
        wail* s = wget(w);
        if (!s || !sh) return Orig(w, sh, pkt, t, face, ix, tick);
        bool net = cameby(r_net);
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

    exl::patch::CodePatcher g(a_gauge);
    for (u32 op : { 0x1ac80a89u, 0x7100113fu, 0x540000a0u, 0x1b08d134u, 0x14000003u }) g.Write<u32>(op);
    wlog("subsdk4 up");
}

extern "C" NORETURN void exl_exception_entry() {
    EXL_ABORT("Default exception handler called!");
}
