// mpc_tracks.h - the MPC's own tracks from inside a plugin: which program is on each one (drum, keygroup, plugin), move its
// parameters, play notes on it without a MIDI port. SPDX-License-Identifier: MIT
//
// No fixed addresses. The MPC app carries the names and the base-class offsets of its C++ classes (RTTI, Itanium ABI); everything is
// looked up through those at run time. What is taken for granted, read in the 32-bit 3.10.1.12 program (2026-12-27):
//   Program : AutomationParameterSettable  slot 2 set(instrument, id, value), slot 4 get(instrument, id)   [same as paramBridge, MIT, biomassa]
//             MidiPlayable                 slot 2 noteOn(offset, source, channel, const NoteOn&), slot 3 noteOff(offset, source, channel, note)
//             Renderable                   slot 6 render(buffer, ...), called once per block on the audio thread
//   JUCE plugin object: slot 2 name, slot 24 number of parameters, slot 25 name of a parameter
// So it is used only on the versions in `known`. NOT part of the SDK's host contract.
// Threads: scan / names / get / set on a worker thread, never the audio thread. note() on any one thread. The notes go in at the
// start of the program's own render(), on the thread that renders it, so nothing of the MPC is entered from two threads.
#pragma once
#include "target_link.h"
#include <link.h>
namespace mt {
typedef uintptr_t U;
struct Seg { U a, b; bool x; };                                   // the MPC program's own segments
struct Exe { U base = 0; std::vector<Seg> seg; std::string version; bool ok = false; };
inline U rd(U a) { U v = 0; return tl::safeRead((void *)a, &v, sizeof v) ? v : 0; }
inline bool in(const Exe &e, U p, bool code) { for (auto &s : e.seg) if (p >= s.a && p < s.b && (!code || s.x)) return true; return false; }
inline std::string cstr(U p, size_t max = 160)
{ std::string s; char b[32]; for (size_t i = 0; i < max; i += sizeof b) { size_t n = sizeof b; while (n && !tl::safeRead((void *)(p + i), b, n)) n /= 2; if (!n) break; for (size_t k = 0; k < n; ++k) { if (!b[k]) return s; s += b[k]; } if (n < sizeof b) break; } return std::string(); }
inline Exe exe()
{
    Exe e;
    dl_iterate_phdr([](dl_phdr_info *i, size_t, void *p) -> int {   // the first one is the program itself
        Exe &x = *(Exe *)p; x.base = i->dlpi_addr;
        for (int k = 0; k < i->dlpi_phnum; ++k) { auto &h = i->dlpi_phdr[k]; if (h.p_type == PT_LOAD) x.seg.push_back({x.base + h.p_vaddr, x.base + h.p_vaddr + h.p_memsz, (h.p_flags & PF_X) != 0});
            if (h.p_type == PT_NOTE && x.version.empty()) for (U a = x.base + h.p_vaddr, z = a + h.p_memsz; a + 16 < z;) { uint32_t n[3]; if (!tl::safeRead((void *)a, n, 12) || n[0] > 64 || n[1] > 256) break;
                if (n[0] == 4 && cstr(a + 12, 8) == "MPC") x.version = cstr(a + 16, 40); a += 12 + ((n[0] + 3) & ~3u) + ((n[1] + 3) & ~3u); } }
        return 1; }, &e);
    static const char *known[] = {"3.10.1.12 ", "3.11.0.12 "};
    for (auto k : known) e.ok |= sizeof(void *) == 4 && e.version.compare(0, strlen(k), k) == 0;
    return e;
}
/* ---- classes ---- */
inline U typeOf(const Exe &e, U obj) { const U v = rd(obj); return v && !(v & 3) && in(e, v, false) && rd(v - 2 * sizeof(U)) == 0 ? rd(v - sizeof(U)) : 0; }   // of a complete object
inline std::string className(const Exe &e, U ti) { if (!ti || (ti & 3) || !in(e, ti, false)) return {}; const U n = rd(ti + sizeof(U)); return n && in(e, n, false) ? cstr(n) : std::string(); }
inline long baseOff(const Exe &e, U ti, const char *name, int depth = 0)   // where the base class `name` sits in the class ti, -1: it has none
{
    if (depth > 24) return -1; const std::string me = className(e, ti); if (me.empty()) return -1; if (me == name) return 0;
    const U b = rd(ti + 2 * sizeof(U)); if (!className(e, b).empty()) return baseOff(e, b, name, depth + 1);   // one base
    uint32_t fc[2]; if (!tl::safeRead((void *)(ti + 2 * sizeof(U)), fc, 8) || fc[0] > 3 || !fc[1] || fc[1] > 64) return -1;   // several
    for (uint32_t i = 0; i < fc[1]; ++i) { const U at = ti + 2 * sizeof(U) + 8 + i * 2 * sizeof(U), k = rd(at); const long f = (long)rd(at + sizeof(U));
        if (f & 1) continue; const long r = baseOff(e, k, name, depth + 1); if (r >= 0) return (f >> 8) + r; }
    return -1;
}
inline U slot(const Exe &e, U sub, int n) { const U v = rd(sub), f = v ? rd(v + (U)n * sizeof(U)) : 0; return in(e, f, true) ? f : 0; }

/* ---- tracks ---- */
enum Kind { Drum, Keygroup, Plugin, Other };
struct Track { U obj = 0, prog = 0, progVt = 0, plug = 0; Kind kind = Other; bool vst = false; U aps = 0, midi = 0, render = 0; std::string name, plugin; AEffect *fx = nullptr; std::vector<std::string> names; std::string cls; };   // cls: the class of the MPC's plugin object, if a VST plugin is wrapped in one of its own
struct World { U shiftVt = 0; std::vector<U> shifts; std::string all; U vec = 0; std::vector<U> list; std::vector<Track> stray; Exe exe; U trackVt = 0; long progOff = -1; std::vector<Track> t; std::string why; int objects = 0; };

struct NoteOn { uint8_t note, z0[3]; int32_t channel; float velocity; uint8_t mod[18], z1[2]; float a, b; uint8_t c, z2[3]; };   // as the MPC fills it in for a note of its own
static_assert(sizeof(NoteOn) == 44 && offsetof(NoteOn, mod) == 12 && offsetof(NoteOn, a) == 32 && offsetof(NoteOn, c) == 40, "NoteOn");
inline NoteOn makeNote(int note, float vel) { static const uint8_t M[18] = {0, 0, 120, 120, 0, 0, 0, 50, 100}; NoteOn n; memset(&n, 0, sizeof n); n.note = (uint8_t)note; n.velocity = vel; memcpy(n.mod, M, 18); n.a = n.b = 0.5f; return n; }

template <class F> inline bool sweep(const std::vector<tl::Map> &m, const std::atomic<bool> &quit, F f, bool files = false)   // every word of writable private memory
{
    std::vector<U> buf((1 << 20) / sizeof(U)); const U lo = (U)buf.data(), hi = lo + (1 << 20); timespec b, n; clock_gettime(CLOCK_MONOTONIC, &b); bool ok = true;
    for (auto &r : m) if (r.w && (r.heap || files)) for (U off = 0, size = r.b - r.a; ok && off < size; off += 1 << 20) {
        clock_gettime(CLOCK_MONOTONIC, &n); if (quit || n.tv_sec - b.tv_sec > 30) { ok = false; break; }
        tl::stageAt = r.a + off; const size_t k = std::min<U>(1 << 20, size - off); if (!tl::safeRead((void *)(r.a + off), buf.data(), k)) continue;
        for (size_t i = 0; i < k / sizeof(U); ++i) { const U at = r.a + off + i * sizeof(U); if (at >= lo && at < hi) continue; f(at, buf[i]); }
    }
    volatile U *w = buf.data(); for (size_t i = 0; i < buf.size(); ++i) w[i] = 0;
    return ok;
}
inline U findVtable(const Exe &e, const char *name, const std::atomic<bool> &quit)   // of a class, from the MPC program's read-only data
{
    const size_t L = strlen(name) + 1; std::vector<char> b((1 << 20) + 64); U str[8]; int ns = 0;
    auto each = [&](bool all, auto f) { for (auto &s : e.seg) if (all || !s.x) for (U off = 0, z = s.b - s.a; off < z; off += 1 << 20) { if (quit) return; const size_t k = std::min<U>((1 << 20) + 64, z - off); if (tl::safeRead((void *)(s.a + off), b.data(), k)) f(s.a + off, k); } };
    each(true, [&](U at, size_t k) { for (size_t i = 0; i + L <= k && ns < 8; ++i) { const char *q = (const char *)memmem(b.data() + i, k - i, name, L); if (!q) break; i = (size_t)(q - b.data()); const U p = at + i; bool dup = false; for (int j = 0; j < ns; ++j) dup |= str[j] == p; if (!dup) str[ns++] = p; } });
    U ti = 0, vt = 0;
    each(false, [&](U at, size_t k) { for (size_t i = 0; !ti && i + sizeof(U) <= k; i += sizeof(U)) { U v; memcpy(&v, &b[i], sizeof v); for (int j = 0; j < ns; ++j) if (v == str[j] && className(e, at + i - sizeof(U)) == name) ti = at + i - sizeof(U); } });
    if (ti) each(false, [&](U at, size_t k) { for (size_t i = 0; !vt && i + sizeof(U) <= k; i += sizeof(U)) { U v; memcpy(&v, &b[i], sizeof v); if (v == ti && rd(at + i - sizeof(U)) == 0 && in(e, rd(at + i + sizeof(U)), true)) vt = at + i + sizeof(U); } });
    return vt;
}
inline bool ends(const std::string &s, const char *t) { const size_t n = strlen(t); return s.size() >= n && !s.compare(s.size() - n, n, t); }
inline std::string text(U at) { const U p = rd(at); std::string s = p ? cstr(p, 96) : std::string(); for (unsigned char c : s) if (c < 32) return {}; return s; }   // a juce::String is one pointer to its text

inline bool alive(const World &w, const Track &t) { return t.prog && rd(t.obj) == w.trackVt && rd(t.obj + (U)w.progOff) == t.prog && rd(t.prog) == t.progVt; }

/* ---- a VST plugin inside another plugin object of the MPC ---- 2.0.0 build 2. On the MPC Live (3.11.0.12) the program of StepRunner-8's track does not hold
 * JUCE's VSTPluginInstance but an object of the MPC's own in front of it. Which class that is is not asked: it is a wrapper if a VSTPluginInstance with
 * the very same name is among its members. */
constexpr const char *kVst = "N4juce17VSTPluginInstanceE", *kPlug = "N4juce19AudioPluginInstanceE", *kOwnName = "StepRunner-8";
inline std::string plugName(const Exe &e, U plug) { const U f = plug ? slot(e, plug, 2) : 0; if (!f) return {}; const char *s = nullptr; ((void (*)(const char **, U))f)(&s, plug); return text((U)&s); }   // (the String is never given back: a few bytes)
inline U inside(const Exe &e, U plug, const std::string &name) { if (!name.empty()) for (U o = sizeof(U); o < 0x400; o += sizeof(U)) { const U q = rd(plug + o); if (q && !(q & 3) && q != plug && className(e, typeOf(e, q)) == kVst && plugName(e, q) == name) return q; } return 0; }
inline U plugOf(const Exe &e, U prog, U *type = nullptr) { for (U o = 0; o < 0x3000; o += sizeof(U)) { const U q = rd(prog + o); if (q && !(q & 3)) { const U qt = typeOf(e, q); if (qt && baseOff(e, qt, kPlug) == 0) { if (type) *type = qt; return q; } } } return 0; }

inline bool doorIs(U midi);   // our own function table is already in front of this one
inline Track readTrack(const World &w, U obj)   // kind Other: not one of interest
{
    const Exe &e = w.exe; const U ti = rd(w.trackVt - sizeof(U)); const long named = baseOff(e, ti, "5Named");
    Track t; t.obj = obj; t.prog = rd(t.obj + (U)w.progOff); const U pt = typeOf(e, t.prog); const std::string c = className(e, pt);
        t.kind = c == "11DrumProgram" ? Drum : c == "15KeygroupProgram" ? Keygroup : c == "13PluginProgram" ? Plugin : Other; if (t.kind == Other) return t;
        t.progVt = rd(t.prog); t.name = text(t.obj + (U)named + 40);
        const long a = baseOff(e, pt, "27AutomationParameterSettable"), p = baseOff(e, pt, "12MidiPlayable"), r = baseOff(e, pt, "10Renderable");
        if (a > 0 && slot(e, t.prog + (U)a, 2) && slot(e, t.prog + (U)a, 4)) t.aps = t.prog + (U)a;
        if (p > 0 && (doorIs(t.prog + (U)p) || (slot(e, t.prog + (U)p, 2) && slot(e, t.prog + (U)p, 3)))) t.midi = t.prog + (U)p;
        if (r > 0 && (rd(t.prog + (U)r) & 3) == 0) t.render = t.prog + (U)r;
        if (t.kind == Plugin) { U qt = 0; t.plug = plugOf(e, t.prog, &qt); t.vst = t.plug && className(e, qt) == kVst; if (t.plug) t.plugin = plugName(e, t.plug); if (t.plug && !t.vst) if (const U v = inside(e, t.plug, t.plugin)) { t.cls = className(e, qt); t.plug = v; t.vst = true; } }
        return t;
}
/* the same list, read again without a search. false: it is not there any more */
inline bool listNow(const World &w, std::vector<U> &l)
{
    if (!w.vec) return false; const U b = rd(w.vec), z = rd(w.vec + sizeof(U)); if (!b || z <= b || (z - b) > 2048 || ((z - b) & 3)) return false;
    l.resize((z - b) / sizeof(U)); if (!tl::safeRead((void *)b, l.data(), z - b)) return false; for (U &o : l) { if (!o || (o & 3) || rd(o) != w.trackVt) return false; o = ~o; } return true;
}
/* ---- the MPC's SHIFT button ---- v2.5.0. An object ShiftMuteController (one, made when the MPC starts) points at the state of SHIFT as the MPC's
 * screens see it: a property at p, true / false at p + 15. Around it (p - 48) lies a block with five such states, 16 bytes apart; that is
 * checked, on any other shape nothing is used. Read in 3.10.1.12: the property is set from the control surface's button "shift". */
struct Shift { std::atomic<bool> looked{false}; std::atomic<U> at{0}; U obj = 0, vt = 0; std::string why = "not looked for"; }; inline Shift shift;
inline bool shiftDown() { const U p = shift.at.load(std::memory_order_acquire); uint8_t b = 0; return p && rd(shift.obj) == shift.vt && tl::safeRead((void *)(p + 15), &b, 1) && b == 1; }
inline void shiftFrom(const World &w)
{
    struct Done { ~Done() { shift.looked = true; } } done;
    if (shift.at || !w.shiftVt) { if (!shift.at) shift.why = "no such class"; return; } char s[160]; snprintf(s, sizeof s, "%d objects, none fits", (int)w.shifts.size()); shift.why = s;
    for (U k : w.shifts) {
        const U o = ~k, p = rd(o + 0x1c); uint32_t v[32]; if (!p || (p & 3) || !tl::safeRead((void *)(p - 48), v, sizeof v)) continue; const uint8_t *b = (const uint8_t *)v; bool good = !(v[0] & 3) && v[1] && !(v[1] & 3) && v[1] == v[3] && v[2] < 16 && !b[0x3f];   // v[0]: 0 or, in the running MPC, a pointer (2.5.0 wanted 0: log of 2026-12-27)
        for (int i = 0x3f; i < 0x80; i += 16) good &= b[i] < 2; if (!good) { snprintf(s, sizeof s, "%d objects; last %x %x %x %x, %d %d %d %d %d", (int)w.shifts.size(), v[0], v[1], v[2], v[3], b[0x3f], b[0x4f], b[0x5f], b[0x6f], b[0x7f]); shift.why = s; continue; }
        shift.obj = o; shift.vt = w.shiftVt; shift.why = "found"; shift.at.store(p, std::memory_order_release); return; }
}
inline World scan(const std::atomic<bool> &quit, const Exe *use = nullptr)
{
    tl::stage = "version"; World w; w.exe = use ? *use : exe(); Exe &e = w.exe;
    if (!e.ok) { w.why = "MPC " + (e.version.empty() ? std::string("version unknown") : e.version.substr(0, e.version.find(' '))) + (sizeof(void *) == 4 ? " not supported" : " 64-bit not supported"); return w; }
    tl::stage = "classes"; w.trackVt = findVtable(e, "5Track", quit); if (!w.trackVt) { w.why = "No Track class"; return w; } if (!shift.at) w.shiftVt = findVtable(e, "19ShiftMuteController", quit);
    tl::stage = "tracks"; const auto m = tl::maps(); std::vector<U> obj;   // our own lists hold every address inverted, or a search would find them and take them for the MPC's
    const U ti = rd(w.trackVt - sizeof(U)); const long mute = baseOff(e, ti, "8Muteable"), named = baseOff(e, ti, "5Named");
    if (mute <= 0 || named <= 0) { w.why = "Track class differs"; return w; }
    if (!sweep(m, quit, [&](U at, U v) { if (w.shiftVt && v == w.shiftVt && w.shifts.size() < 64) w.shifts.push_back(~at); if (v == w.trackVt && obj.size() < 512) { const U s = rd(at + (U)mute); if (in(e, s, false) && rd(s - sizeof(U)) == ti && (long)rd(s - 2 * sizeof(U)) == -mute) obj.push_back(~at); } })) { w.why = "Search stopped"; return w; }
    shiftFrom(w); w.objects = (int)obj.size(); if (obj.empty()) { w.why = "No tracks found"; return w; }
    // where a track keeps its program: the same place in every one of them
    tl::stage = "programs"; size_t best = 0; for (long o = 0; o < 0x1000; o += sizeof(U)) { size_t n = 0; for (size_t k = 0; k < obj.size(); ++k) { const U p = rd(~obj[k] + (U)o); if (p && !(p & 3) && ends(className(e, typeOf(e, p)), "Program")) ++n; else if (k > 8 && !n) break; } if (n > best) { best = n; w.progOff = o; } }
    if (!best) { w.why = "No programs found"; return w; }
    // the track list: the longest array that starts a heap block, holds each track once and holds the main output's track
    tl::stage = "list"; std::vector<U> sorted = obj; std::sort(sorted.begin(), sorted.end()); std::vector<U> at, to;
    if (!sweep(m, quit, [&](U a, U v) { if (~v >= sorted.front() && ~v <= sorted.back() && std::binary_search(sorted.begin(), sorted.end(), ~v) && at.size() < 65536) { at.push_back(a); to.push_back(~v); } })) { w.why = "Search stopped"; return w; }
    size_t from = 0, len = 0;
    for (size_t i = 0; i < at.size();) {
        size_t j = i + 1; while (j < at.size() && at[j] == at[j - 1] + sizeof(U)) ++j;
        size_t n = 0; bool master = false; while (i + n < j && std::find(to.begin() + (long)i, to.begin() + (long)(i + n), to[i + n]) == to.begin() + (long)(i + n)) { master |= className(e, typeOf(e, rd(~to[i + n] + (U)w.progOff))) == "19MasterOutputProgram"; ++n; }
        const U head = rd(at[i] - sizeof(U)) & ~(U)7; if (n > len && master && head >= n * sizeof(U) + sizeof(U) && head <= 16384) { len = n; from = i; }
        i = j;
    }
    if (!len) { w.why = "No track list"; return w; }
    w.list.assign(to.begin() + (long)from, to.begin() + (long)(from + len));
    // the vector that owns this array (its begin, end and capacity): from then on the list can be looked at without a search
    tl::stage = "owner"; { const U b0 = at[from]; sweep(m, quit, [&](U a, U v) { if (v == b0 && !w.vec) { const U z = rd(a + sizeof(U)), c = rd(a + 2 * sizeof(U)); if (z == b0 + len * sizeof(U) && c >= z && c - b0 <= 16384 && !(c & 3)) w.vec = a; } }, true); }
    tl::stage = "reading"; for (U o : w.list) { const Track t = readTrack(w, ~o); if (t.kind != Other) w.t.push_back(t); }
    for (U o : obj) if (std::find(w.list.begin(), w.list.end(), o) == w.list.end()) { const Track t = readTrack(w, ~o); if (t.kind != Other) w.stray.push_back(t); }   // not in the list: see mq::strays
    for (U o : obj) { const std::string c = className(e, typeOf(e, rd(~o + (U)w.progOff))); w.all += (w.all.empty() ? "" : ", ") + c + " '" + text(~o + (U)named + 40) + "'"; }
    if (w.t.empty()) w.why = "No drum, keygroup or plugin track";
    return w;
}
/* ---- parameters: instrument = pad or keygroup 0..127, 257 the whole program, 256 the plugin with id 4096 + n ---- */
enum { WholeProgram = 257, ThePlugin = 256, PluginParam = 4096 };
inline bool get(const World &w, const Track &t, int inst, int id, float &v) { if (!t.aps || !alive(w, t)) return false; v = ((float (*)(U, int, int))slot(w.exe, t.aps, 4))(t.aps, inst, id); return true; }
inline bool set(const World &w, const Track &t, int inst, int id, float v) { if (!t.aps || !alive(w, t)) return false; ((void (*)(U, int, int, float))slot(w.exe, t.aps, 2))(t.aps, inst, id, std::fmin(1.f, std::fmax(0.f, v))); return true; }
inline int numParams(const World &w, const Track &t) { const U f = t.plug ? slot(w.exe, t.plug, 24) : 0; return f && alive(w, t) ? ((int (*)(U))f)(t.plug) : 0; }
inline std::string paramName(const World &w, const Track &t, int i) { const U f = t.plug ? slot(w.exe, t.plug, 25) : 0; if (!f || !alive(w, t)) return {}; const char *s = nullptr; ((void (*)(const char **, U, int))f)(&s, t.plug, i); return text((U)&s); }

/* ---- notes: a copy of the program's Renderable function table with our render() in front ---- */
struct Ev { uint8_t on, note; float vel; };
struct Live { uint8_t on; int off, src, ch; unsigned note, at; int64_t us; NoteOn n; };
struct Door { std::atomic<U> sub{0}; U orig = 0, midi = 0, obj = 0; U vt[2 + 48]; Ev q[256]; std::atomic_flag in = ATOMIC_FLAG_INIT; std::atomic<unsigned> w{0}, r{0}, blocks{0};
    U morig = 0, mvt[2 + 48]; std::atomic<bool> own{false}; std::atomic_flag lk = ATOMIC_FLAG_INIT; Live l[64]; int nl = 0; bool gone[128] = {}; std::atomic<uint8_t> from[128] = {}; };   // from (our own track): 1 = the last hit of this note was played, 2 = it came from a clip
enum { DOORS = 128, RENDER = 6, GATE = 48 };
inline Door doors[DOORS];
inline Door *doorOf(U sub) { for (auto &d : doors) if (d.sub.load(std::memory_order_acquire) == sub) return &d; return nullptr; }
inline Door *doorOfMidi(U sub) { for (auto &d : doors) if (d.midi == sub && d.sub.load(std::memory_order_acquire)) return &d; return nullptr; }
inline bool doorIs(U midi) { Door *d = doorOfMidi(midi); return d && rd(midi) == (U)&d->mvt[2]; }
struct Spin { std::atomic_flag &f; explicit Spin(std::atomic_flag &x) : f(x) { while (f.test_and_set(std::memory_order_acquire)) sched_yield(); } ~Spin() { f.clear(std::memory_order_release); } };
inline U rd2(U vt, int n) { return *(U *)(vt + (U)n * sizeof(U)); }
/* ---- pads only for us ---- The MPC gives a pad hit to the selected track and to every armed one. A hit that also reached StepRunner-8's own
 * track is kept from the others. Who gets it first is not known, so a pad note for another track waits for that track's next block. */
inline int64_t us() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000; }
inline std::atomic<int> only{0};                                    // how many StepRunner-8s want this now
inline std::atomic<int> learnt[4];                                  // more sources that turned out to be pads
struct Hit { std::atomic<int> src{0}; std::atomic<int64_t> us{0}; }; inline Hit hits[8];   // the last hit on our own track, per source
struct Seen { std::atomic<int> src{0}, note{0}, own{0}, n{0}; }; inline Seen seen[12];     // for the log
inline bool padSource(int s) { if (s >= 0x7ffffff4 && s != 0x7ffffff5) return true; for (auto &x : learnt) if (s && x == s) return true; return false; }   // 0x7ffffffa: the MPC's pads (3.10.1), 0x7ffffff4: pads that arrive through another port (3.11), the others: more ways in; ..f5: our own notes
/* 2.0.0 build 5. In 3.10.1.12 a track hands every note to its program with the number of its own MIDI output (track + 0x3cc, 0x2a08490), no matter who
 * played it, and a new track's output is "none" = 0x7ffffff5 (constructor, 0x2a08714). So the number says nothing there: every note that comes through a
 * door is taken for a pad's. (Our own notes do not come through the doors.) Builds 2 to 4 left 0x7ffffff5 out, as the MPC's own, and so every pad hit. A
 * clip on StepRunner-8's track, which it keeps empty, counts as pads too. For other tracks only those are looked at that pads can reach: armed, or
 * monitoring on. */
inline std::atomic<bool> older{false};                              // it is 3.10.1
inline int key(int s) { return older.load() ? 0x7ffffffa : s; }   // the number to go by
inline std::atomic<long> armAt{0}, monAt{0};                        // in the Track object, once known (mq::armFind)
inline bool reach(U obj) { const long a = armAt.load(), m = monAt.load(); uint8_t x = 1; int y = 3; if (!older.load() || !obj || !a || !m || !tl::safeRead((void *)(obj + (U)a), &x, 1) || !tl::safeRead((void *)(obj + (U)m), &y, 4)) return true; return x || y == 3; }
inline std::atomic<int> passed[2];                                  // notes that came through the doors: other tracks, our own
inline void saw(int src, int note, bool own) { passed[own]++; if (!older.load() && src == 0x7ffffff5) return; for (auto &x : seen) { int z = 0; if (x.src == src && x.own == (int)own) { x.n++; return; } if (x.src.compare_exchange_strong(z, src)) { x.note = note; x.own = own; x.n = 1; return; } } }
inline bool ours(int src, int64_t t) { for (auto &h : hits) if (h.src == src) { const int64_t d = h.us - t; return d > -3000 && d < 3000; } return false; }
inline std::atomic<int64_t> lastOwn{0}, lastOther{0};                // v2.9.1: the last pad hit on StepRunner-8's own track, and the last one that was only for another
inline std::atomic<void (*)()> onOwn{nullptr};                     // called at a pad hit on our own track, while the MPC records
typedef void (*OnFn)(U, int, int, int, const NoteOn *); typedef void (*OffFn)(U, int, int, int, unsigned);
inline void gateOn(U self, int off, int src, int ch, const NoteOn *n)
{
    Door *d = doorOfMidi(self); if (!d) return; const bool own = d->own; const int k = key(src); saw(src, n->note, own); if (own) d->from[n->note & 127] = padSource(k) ? 1 : 2;
    if (own && padSource(k)) { for (auto &h : hits) { int z = 0; if (h.src == k || h.src.compare_exchange_strong(z, k)) { h.us = us(); break; } } lastOwn = us(); if (auto f = onOwn.load()) f(); }
    else if (!own && padSource(k) && only.load() > 0 && reach(d->obj)) { Spin g(d->lk); if (d->nl < 64) { Live &x = d->l[d->nl++]; x.on = 1; x.off = 0; x.src = src; x.ch = ch; x.note = n->note & 127; x.at = d->blocks; x.us = us(); x.n = *n; return; } }
    ((OnFn)rd2(d->morig, 2))(self, off, src, ch, n);
}
inline void gateOff(U self, int off, int src, int ch, unsigned note)
{
    Door *d = doorOfMidi(self); if (!d) return;
    if (!d->own && padSource(key(src))) { Spin g(d->lk); if (d->gone[note & 127] && !d->nl) { d->gone[note & 127] = false; return; } if (d->nl && d->nl < 64) { Live &x = d->l[d->nl++]; x.on = 0; x.off = 0; x.src = src; x.ch = ch; x.note = note & 127; x.at = d->blocks; return; } }
    ((OffFn)rd2(d->morig, 3))(self, off, src, ch, note);
}
inline void gateRun(Door *d)   // at the start of the track's render()
{
    Live go[64]; int n = 0; { Spin g(d->lk); int k = 0;
        for (; k < d->nl; ++k) { Live &x = d->l[k]; bool &gone = d->gone[x.note];
            if (x.on) { if (ours(key(x.src), x.us)) { gone = true; continue; } if (x.at == d->blocks) break; gone = false; lastOther = x.us; go[n++] = x; }
            else if (gone) gone = false; else go[n++] = x; }
        if (k) { memmove(d->l, d->l + k, sizeof(Live) * (size_t)(d->nl - k)); d->nl -= k; } }
    for (int i = 0; i < n; ++i) { Live &x = go[i]; if (x.on) ((OnFn)rd2(d->morig, 2))(d->midi, x.off, x.src, x.ch, &x.n); else ((OffFn)rd2(d->morig, 3))(d->midi, x.off, x.src, x.ch, x.note); }
}
inline long passRender(U self, long a, long b, long c)
{
    Door *d = doorOf(self); if (!d) return 0; const U vt = d->orig; if (d->nl) gateRun(d);
    for (unsigned r = d->r.load(std::memory_order_relaxed); r != d->w.load(std::memory_order_acquire); d->r.store(++r, std::memory_order_release)) {
        const Ev &v = d->q[r & 255]; const U mv = d->morig;
        if (v.on) { NoteOn n = makeNote(v.note, v.vel); ((void (*)(U, int, int, int, const NoteOn *))(*(U *)(mv + 2 * sizeof(U))))(d->midi, 0, 0x7ffffff5, 0, &n); }
        else ((void (*)(U, int, int, int, unsigned))(*(U *)(mv + 3 * sizeof(U))))(d->midi, 0, 0x7ffffff5, 0, v.note);
    }
    d->blocks.fetch_add(1, std::memory_order_relaxed);
    return ((long (*)(U, long, long, long))(*(U *)(vt + RENDER * sizeof(U))))(self, a, b, c);
}
inline Door *open(const World &w, const Track &t)
{
    if (!t.render || !t.midi || !alive(w, t)) return nullptr; const U cur = rd(t.render);
    if (Door *d = doorOf(t.render)) { if (cur == (U)&d->vt[2]) { d->midi = t.midi; d->obj = t.obj; return d; } d->sub = 0; }   // else: another program was made at the same place
    if (!in(w.exe, cur, false) || !slot(w.exe, t.render, RENDER)) return nullptr;
    for (auto &d : doors) if (!d.sub.load()) {
        if (!tl::safeRead((void *)(cur - 2 * sizeof(U)), d.vt, sizeof d.vt)) return nullptr;
        const U mc = rd(t.midi); if (!in(w.exe, mc, false) || !tl::safeRead((void *)(mc - 2 * sizeof(U)), d.mvt, sizeof d.mvt)) return nullptr;
        d.morig = mc; d.mvt[2 + 2] = (U)&gateOn; d.mvt[2 + 3] = (U)&gateOff; d.own = false; d.nl = 0; memset(d.gone, 0, sizeof d.gone);
        d.orig = cur; d.midi = t.midi; d.obj = t.obj; d.w = d.r = d.blocks = 0; d.vt[2 + RENDER] = (U)&passRender; d.sub.store(t.render, std::memory_order_release);
        __atomic_store_n((U *)t.render, (U)&d.vt[2], __ATOMIC_RELEASE); __atomic_store_n((U *)t.midi, (U)&d.mvt[2], __ATOMIC_RELEASE); return &d; }
    return nullptr;
}
inline bool note(Door *d, bool on, int n, float vel) { if (!d) return false; while (d->in.test_and_set(std::memory_order_acquire)) sched_yield(); struct Out { Door *d; ~Out() { d->in.clear(std::memory_order_release); } } out{d}; const unsigned w = d->w.load(std::memory_order_relaxed); if (w - d->r.load(std::memory_order_acquire) >= 256) return false; d->q[w & 255] = {on, (uint8_t)(n & 127), vel}; d->w.store(w + 1, std::memory_order_release); return true; }
}
