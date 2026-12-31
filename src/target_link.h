// target_link.h - find the other VST2 plugins loaded in this MPC process, read their Q-Link pages, move their parameters.
// SPDX-License-Identifier: MIT
// Uses only public facts: the VST2 AEffect layout, dladdr(), and the target's own "Plugin Skins/*.json". No MPC addresses,
// so nothing here is tied to a firmware version. It is NOT part of the SDK's host contract.
// Threads: scan() on a worker thread. alive() / get() / set() on any thread (the contract lets parameter writes race process).
// Learned on the device (2026-12-27): resvd2 must be 0 when a plugin loads and holds the host's pointer afterwards; on a
// 64-bit kernel a 32-bit stack ends at the top of the address space, so a loop must count offsets, not addresses.
#pragma once
#include "mpc_vst2_abi.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <string>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>
#include <vector>
namespace mq { struct Mpc; }
namespace tl {
struct Bank { std::string title; int q[16]; bool more = false; std::string group; };   // more: named by its first parameter; group (v2.8.0): what the GROUP arrows jump over                      // q[n] = parameter of Q-Link n + 1, -1 = none
struct Target { mq::Mpc *trk = nullptr;   /* v2.2.0: the MPC track it is on, if found */ mq::Mpc *mpc = nullptr; AEffect *fx = nullptr;   /* mpc (v2.1.0): one of the MPC's own tracks, see mpc_targets.h; fx is then only a name for it */ AEffect id{}; int hook = -1; unsigned gen = 0; std::string name, sig; std::vector<Bank> banks; int units = 0, per = 0;   /* v2.8.0: pads of a drum program, drums of DrumSynth Multi: the first units * per pages, per for each */ std::vector<std::string> names; };

inline std::atomic<int> reader{0};                                  // 0 not chosen, 1 process_vm_readv, else fd + 2 of /proc/self/mem
inline bool safeRead(const void *src, void *dst, size_t n)          // fails instead of crashing on unmapped memory
{
    auto call = [](const void *from, void *to, size_t k) { iovec l{to, k}, r{const_cast<void *>(from), k}; return process_vm_readv(getpid(), &l, 1, &r, 1, 0) == (ssize_t)k; };
    int how = reader;
    if (!how) { int x = 7, y = 0; how = 1; if (!call(&x, &y, sizeof x) || y != 7) { int fd = open("/proc/self/mem", O_RDONLY | O_CLOEXEC); if (fd >= 0) how = fd + 2; } reader = how; }
    return how == 1 ? call(src, dst, n) : pread64(how - 2, dst, n, (off64_t)(uintptr_t)src) == (ssize_t)n;
}
struct Map { uintptr_t a, b; bool w, x, heap; };   // heap: no file behind it
/* Where a scan is, for the LINK tab and the log: a scan that stops half-way says where. */
inline std::atomic<const char *> stage{""}; inline std::atomic<uintptr_t> stageAt{0};
/* A thread of our own. Asked for by an audio worker it would take over that thread's real-time priority and its one core: then a scan holds up
 * the MPC (2.4.1), and where the MPC refuses the attributes (EINVAL on some devices) there was no thread at all (2.3, 2.4.0). So the thread itself
 * sees to it, first thing, with bare system calls. rt: 0 = ordinary and yielding, else SCHED_RR with that priority. */
struct Spawn { void *(*f)(void *); void *arg; int rt; };
inline void *spawned(void *p)
{
    const Spawn s = *(Spawn *)p; delete (Spawn *)p; sched_param q{}; q.sched_priority = s.rt;
    syscall(SYS_sched_setscheduler, 0, s.rt ? SCHED_RR : SCHED_OTHER, &q);
    cpu_set_t c; CPU_ZERO(&c); const long n = std::min(sysconf(_SC_NPROCESSORS_CONF), (long)CPU_SETSIZE); for (int k = 0; k < n; k++) CPU_SET(k, &c);
    if (FILE *f = fopen("/sys/devices/system/cpu/isolated", "r")) { int x, y; while (fscanf(f, "%d", &x) == 1) { y = x; int d = fgetc(f); if (d == '-') { if (fscanf(f, "%d", &y) != 1) break; d = fgetc(f); } for (int k = x; k <= y && k < n; k++) CPU_CLR(k, &c); if (d != ',') break; } fclose(f); }
    if (CPU_COUNT(&c)) syscall(SYS_sched_setaffinity, 0, sizeof c, &c);
    if (!s.rt) setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);
    return s.f(s.arg);
}
inline int spawn(pthread_t *t, void *(*f)(void *), void *arg, int rt, bool detach)   // 0, or the last error
{
    int r = 0; for (int pass = 0; pass < 3; ++pass) {
        pthread_attr_t a; pthread_attr_init(&a); if (detach) pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
        if (pass < 2) pthread_attr_setstacksize(&a, pass ? 1 << 21 : 1 << 20);
        if (!pass) { pthread_attr_setinheritsched(&a, PTHREAD_EXPLICIT_SCHED); pthread_attr_setschedpolicy(&a, SCHED_OTHER); }
        auto *s = new Spawn{f, arg, rt}; r = pthread_create(t, &a, spawned, s); pthread_attr_destroy(&a); if (!r) return 0; delete s;
    }
    return r;
}
inline std::vector<Map> maps()
{
    std::vector<Map> v; FILE *f = fopen("/proc/self/maps", "r"); if (!f) return v; char s[1024];
    while (fgets(s, sizeof s, f)) {
        unsigned long a, b; char p[8], w[512] = {}; if (sscanf(s, "%lx-%lx %7s %*s %*s %*s %511[^\n]", &a, &b, p, w) < 3) continue;
        const bool plain = p[3] == 'p' && strncmp(w, "/dev/", 5) && strncmp(w, "[v", 2);   // shared and device memory is never searched
        v.push_back({a, b, p[0] == 'r' && p[1] == 'w' && plain && ((unsigned long long)(b - a) >> 32) < 2, p[2] == 'x', !w[0] || !strncmp(w, "[heap", 5) || !strncmp(w, "[anon", 5)});   // (8 GB and more: address space set aside, not memory)
    }
    fclose(f); return v;
}
inline bool plausible(const AEffect &e, const std::vector<Map> &m)
{
    // resvd2 == 0: made, but not (or no longer) held by the host
    if (e.magic != kEffectMagic || !e.object || !e.resvd2 || e.numParams < 1 || e.numParams > 20000 || e.numInputs < 0 || e.numInputs > 64 || e.numOutputs < 0 || e.numOutputs > 128) return false;
    auto code = [&](uintptr_t p) { for (auto &r : m) if (r.x && p >= r.a && p < r.b) return true; return false; };
    if (!code((uintptr_t)e.dispatcher) || !code((uintptr_t)e.setParameter) || !code((uintptr_t)e.getParameter) || !code((uintptr_t)e.processReplacing)) return false;
    Dl_info a, b; return dladdr((void *)e.dispatcher, &a) && dladdr((void *)e.setParameter, &b) && a.dli_fbase == b.dli_fbase;
}
/* Knowing for certain that a target still exists. The host reaches a plugin through AEffect::dispatcher; ours goes in between,
 * passes everything on, and on effClose first shuts the door and waits for a write in progress. So a write never meets a plugin
 * that is being removed. The table is shared by all StepRunner-8s; this library is never unloaded (RTLD_NODELETE). */
struct Hook { std::atomic<AEffect *> fx; AEffectDispatcherProc orig; std::atomic<int> users; std::atomic<unsigned> gen; std::atomic<bool> closing; };
enum { HOOKS = 128 };
inline Hook hooks[HOOKS];
inline std::atomic_flag hookLock = ATOMIC_FLAG_INIT;
inline Hook *hookOf(const AEffect *e) { for (auto &h : hooks) if (h.fx.load(std::memory_order_acquire) == e) return &h; return nullptr; }
inline VstIntPtr between(AEffect *e, VstInt32 op, VstInt32 i, VstIntPtr v, void *p, float o)
{
    Hook *h = hookOf(e); if (!h) return 0; const AEffectDispatcherProc f = h->orig;
    if (op == effClose) { h->closing = true; while (h->users.load()) sched_yield(); e->dispatcher = f; h->gen++; h->fx = nullptr; }
    return f(e, op, i, v, p, o);
}
inline bool hook(Target &t)
{
    while (hookLock.test_and_set(std::memory_order_acquire)) sched_yield();
    Hook *h = hookOf(t.fx);
    if (!h) for (auto &x : hooks) if (!x.fx.load()) { h = &x; h->orig = t.id.dispatcher; h->closing = false; h->fx = t.fx; __atomic_store_n(&t.fx->dispatcher, &between, __ATOMIC_RELEASE); break; }
    if (h) { t.hook = (int)(h - hooks); t.gen = h->gen; }
    hookLock.clear(std::memory_order_release); return h != nullptr;
}
struct Hold {   /* while one of these says ok, the target cannot go away */
    Hook *h; bool ok;
    explicit Hold(const Target &t) : h(t.hook >= 0 ? &hooks[t.hook] : nullptr), ok(false) { if (h) { h->users++; ok = !h->closing && h->gen == t.gen && h->fx == t.fx; } }
    ~Hold() { if (h) h->users--; }
    Hold(const Hold &) = delete; Hold &operator=(const Hold &) = delete;
};
inline bool alive(const Target &t) { Hold g(t); return g.ok; }
inline bool get(const Target &t, int p, float &v) { Hold g(t); if (!g.ok || p < 0 || p >= t.id.numParams) return false; v = std::fmin(1.f, std::fmax(0.f, t.fx->getParameter(t.fx, p))); return true; }
inline bool set(const Target &t, int p, float v) { Hold g(t); if (!g.ok || p < 0 || p >= t.id.numParams) return false; t.fx->setParameter(t.fx, p, std::fmin(1.f, std::fmax(0.f, v))); return true; }
inline std::string text(const Target &t, int op, int i) { char s[256] = {}; { Hold g(t); if (g.ok) hooks[t.hook].orig(t.fx, op, i, 0, s, 0); } s[255] = 0; return s; }
/* 32 of its values as hex: tells two copies of one plugin apart when a project is loaded again */
inline std::string signature(const Target &t)
{ std::string s; for (int i = 0; i < 32; ++i) { float v = 0; get(t, (int)((long)i * t.id.numParams / 32), v); char b[4]; snprintf(b, sizeof b, "%02x", (unsigned)std::lround(v * 255) & 255); s += b; } return s; }
inline int sameness(const std::string &a, const std::string &b) { int n = 0; for (size_t i = 0; i + 1 < a.size() && i + 1 < b.size(); i += 2) n += a[i] == b[i] && a[i + 1] == b[i + 1]; return n; }

inline std::string slurp(const std::string &p)
{ std::string s; if (FILE *f = fopen(p.c_str(), "rb")) { std::vector<char> b(65536); size_t n; while ((n = fread(b.data(), 1, b.size(), f)) > 0) s.append(b.data(), n); fclose(f); } return s; }
inline int jnum(const std::string &s, const std::string &key, size_t from, size_t to, int def)
{ const std::string k = "\"" + key + "\""; size_t p = s.find(k, from); if (p == std::string::npos || p >= to) return def; p = s.find(':', p + k.size()); return p == std::string::npos ? def : atoi(s.c_str() + p + 1); }

inline std::vector<Bank> loadBanks(const std::string &folder, int numParams)
{
    struct Tab { int fn, sub; std::string name; }; std::vector<Tab> tabs; std::vector<Bank> v;
    const std::string s = slurp(folder + "/Plugin Skins/Q-Links.json"), u = slurp(folder + "/Plugin Skins/TUI.json");
    for (size_t p = u.find("\"tabName\""); p != std::string::npos; p = u.find("\"tabName\"", p + 9)) {   // the page names
        const size_t a = u.find('"', u.find(':', p) + 1), b = a == std::string::npos ? a : u.find('"', a + 1); if (b == std::string::npos) break;
        const size_t from = p > 200 ? p - 200 : 0; size_t f = u.find("\"fnKeyIndex\"", p); if (f == std::string::npos || f > b + 200) f = u.find("\"fnKeyIndex\"", from);
        if (f != std::string::npos && f < b + 200) { const int fn = jnum(u, "fnKeyIndex", f, f + 40, 0), sub = jnum(u, "fnKeySubIndex", f, f + 200, 0); tabs.push_back({fn, sub, u.substr(a + 1, b - a - 1)}); }
    }
    size_t p = s.find("\"map\""), end = s.find("\"Program Mode Q-Links\""); if (end == std::string::npos || (p != std::string::npos && end < p)) end = s.size();
    while (p != std::string::npos && (p = s.find("\"Tab\"", p)) != std::string::npos && p < end) {
        const size_t e = std::min(s.find("\"Tab\"", p + 5), end); Bank b; int used = 0;
        for (int i = 0; i < 16; ++i) { b.q[i] = jnum(s, "Q-Link " + std::to_string(i + 1), p, e, -1); if (b.q[i] >= numParams) b.q[i] = -1; used += b.q[i] >= 0; }
        const int tab = jnum(s, "Tab", p, e, 1), sub = jnum(s, "SubTab", p, e, 1);
        b.title = "Page " + std::to_string(tab); bool own = false; for (auto &t : tabs) if (t.fn == tab - 1 && !t.name.empty() && (t.sub == 0 || t.sub == sub - 1)) { b.title = t.name; own = t.sub == sub - 1; if (!t.sub || b.group.empty()) b.group = t.name; }
        if (b.group.empty()) b.group = b.title;
        if (sub > 1 && !own) b.title += " " + std::to_string(sub);
        if (used) v.push_back(b);
        p = e;
    }
    if (v.empty()) for (int k = 0; k * 16 < numParams && k < 64; ++k) {   // no map: the MPC lays the parameters out in order
        Bank b; b.group = "ALL"; b.title = "Page " + std::to_string(k + 1); for (int i = 0; i < 16; ++i) b.q[i] = k * 16 + i < numParams ? k * 16 + i : -1; v.push_back(b); }
    return v;
}
/* v2.6.0: pages for the parameters that are on no Q-Link page: in the plugin's order, those without a name left out */
inline void addMore(std::vector<Bank> &v, const std::vector<std::string> &names)
{
    std::vector<bool> on(names.size()); for (auto &b : v) for (int q : b.q) if (q >= 0 && (size_t)q < on.size()) on[(size_t)q] = true;
    int n = 0; for (size_t p = 0; p < names.size(); ++p) { if (on[p] || names[p].find_first_not_of(" -") == std::string::npos) continue; if (!(n & 15)) { Bank b; b.more = true; b.group = "OTHER"; std::fill(b.q, b.q + 16, -1); v.push_back(b); } v.back().q[n++ & 15] = (int)p; }
}
/* Every plugin the host holds, except `self` and plugins with self's uid. Empty and ok = false when it gave up. */
inline std::vector<Target> scan(const AEffect *self, const std::atomic<bool> &quit, bool &ok)
{
    std::vector<Target> out; std::vector<AEffect *> hits; std::vector<char> buf(1 << 20); stage = "plugins"; const auto m = maps(); ok = false;
    timespec begun, now; clock_gettime(CLOCK_MONOTONIC, &begun);
    for (auto &r : m) if (r.w) for (uintptr_t off = 0, size = r.b - r.a; off < size; off += buf.size()) {
        if (quit) return out;
        clock_gettime(CLOCK_MONOTONIC, &now); if (now.tv_sec - begun.tv_sec > 30) return out;
        const uintptr_t a = r.a + off; stageAt = a; const size_t n = std::min<uintptr_t>(buf.size(), size - off); if (!safeRead((void *)a, buf.data(), n)) continue;
        for (size_t i = 0; i + 4 <= n; i += 4) {
            VstInt32 w; memcpy(&w, &buf[i], 4); if (w != kEffectMagic) continue;
            const uintptr_t at = a + i; if (at + 4 > (uintptr_t)buf.data() && at < (uintptr_t)buf.data() + buf.size()) continue;
            hits.push_back((AEffect *)at);
        }
    }
    volatile char *wipe = buf.data(); for (size_t i = 0; i < buf.size(); ++i) wipe[i] = 0;
    stage = "their names";
    for (AEffect *e : hits) {
        if (quit) return out;
        AEffect c; if (e == self || e == &c || !safeRead(e, &c, sizeof c)) continue;
        if (c.dispatcher == &between) { if (Hook *h = hookOf(e)) c.dispatcher = h->orig; }
        const bool good = plausible(c, m); *(volatile VstInt32 *)&c.magic = 0; if (!good || c.uniqueID == self->uniqueID) continue;
        Target t; t.fx = e; t.id = c; Dl_info d; if (!dladdr((void *)c.dispatcher, &d) || !d.dli_fname || !hook(t)) continue;
        dlopen(d.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);   // its code stays mapped even after it is removed
        std::string folder = d.dli_fname;
        for (int k = 0; k < 2; ++k) { size_t s = folder.rfind('/'); if (s != std::string::npos) folder.resize(s); if (!access((folder + "/Plugin Skins").c_str(), R_OK)) break; }
        t.name = text(t, effGetEffectName, 0); if (t.name.empty()) t.name = "Plugin";
        t.banks = loadBanks(folder, c.numParams); t.names.resize((size_t)std::min(c.numParams, 4096));
        for (size_t i = 0; i < t.names.size() && !quit; ++i) t.names[i] = text(t, effGetParamName, (int)i); if (quit) break; addMore(t.banks, t.names);
        t.sig = signature(t); out.push_back(std::move(t));
    }
    std::sort(out.begin(), out.end(), [](const Target &a, const Target &b) { return a.name != b.name ? a.name < b.name : a.fx < b.fx; });
    ok = true; return out;
}
}
