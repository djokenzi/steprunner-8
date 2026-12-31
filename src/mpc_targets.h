// mpc_targets.h - v2.1.0: the MPC's own tracks as LINK targets (Akai / AIR plugins, drum programs, keygroups) and the drum pad
// layout for our own track. SPDX-License-Identifier: MIT
// The audio thread never enters the MPC: get() answers from a table, set() leaves the value there and wakes one worker thread,
// shared by all StepRunner-8s, which does the calls. The MPC itself queues a change for its audio engine.
#pragma once
#include "mpc_tracks.h"
#include <dirent.h>
#include <mutex>
#include <pthread.h>
#include <semaphore.h>
namespace mq {
using mt::U;
#include "mpc_ids.inc"
enum { K = 10000 };                                  // a parameter's number in a link: (instrument + 1) * K + id, so never below K
enum { PADS = 128, KEYS = 8, NPAD = sizeof PAD / sizeof PAD[0], NKEY = sizeof KEY / sizeof KEY[0], NKGP = sizeof KGP / sizeof KGP[0] };
struct Mpc { std::atomic<bool> padKnown{false}; uint8_t padOf[128] = {}; long noteMap = -1; mt::World w; mt::Track t; std::vector<std::string> names; std::vector<tl::Bank> banks; int units = 0, per = 0; };   // one program; made once, never deleted: the worker may still hold it
inline int code(int inst, int id) { return (inst + 1) * K + id; }
inline const Id *idOf(int id) { for (auto &x : IDS) if (x.id == id) return &x; return nullptr; }
inline int padOf(int param) { const int i = param / K - 1; return param >= K && i < PADS ? i : -1; }
inline std::string padName(int p) { char b[8]; snprintf(b, sizeof b, "%c%02d", 'A' + p / 16, p % 16 + 1); return b; }
inline std::string name(const Mpc &m, int param)
{
    const int i = param / K - 1, id = param % K;
    if (i == mt::ThePlugin) { const int p = id - mt::PluginParam; return p >= 0 && p < (int)m.names.size() ? m.names[(size_t)p] : std::string(); }
    const Id *x = idOf(id); if (!x) for (auto &y : IDS) if (i == 258 && y.hidden == id) x = &y;
    if (!x) return {}; return (i >= PADS ? std::string() : m.t.kind == mt::Drum ? padName(i) + " " : "KG" + std::to_string(i + 1) + " ") + x->name;
}
/* ---- the table between the threads ---- */
struct Entry { std::atomic<Mpc *> m{nullptr}; int param = 0; std::atomic<float> want{0}, seen{0}; std::atomic<bool> dirty{false}, known{false}; std::atomic<int64_t> setAt{0}, used{0}; };
enum { ENTRIES = 1024 };
inline Entry entries[ENTRIES];
inline std::atomic_flag entryLock = ATOMIC_FLAG_INIT;
inline sem_t wake; inline std::atomic<bool> running{false}; inline std::atomic<int> failed{0};
inline int64_t ms() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
inline Entry *entry(Mpc *m, int param)
{
    for (auto &e : entries) { Mpc *x = e.m.load(std::memory_order_acquire); if (!x) break; if (x == m && e.param == param) return &e; }
    while (entryLock.test_and_set(std::memory_order_acquire)) sched_yield();
    Entry *r = nullptr; for (auto &e : entries) { Mpc *x = e.m.load(); if (x == m && e.param == param) { r = &e; break; } if (!x) { e.param = param; e.m.store(m, std::memory_order_release); r = &e; break; } }
    entryLock.clear(std::memory_order_release); return r;   // (all 1024 in use: nullptr, that link stays still)
}
inline bool get(Mpc *m, int param, float &v) { Entry *e = entry(m, param); if (!e) return false; e->used = ms(); if (!e->known) return false; v = e->seen; return true; }
inline bool set(Mpc *m, int param, float v)
{ Entry *e = entry(m, param); if (!e) return false; e->used = e->setAt = ms(); e->want = std::fmin(1.f, std::fmax(0.f, v)); e->seen = e->want.load(); e->dirty = true; sem_post(&wake); return true; }
inline bool alive(const Mpc *m) { return mt::alive(m->w, m->t); }
inline void *work(void *)
{
    for (int64_t next = 0;;) {
        timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_nsec += 100000000; if (t.tv_nsec >= 1000000000) { t.tv_nsec -= 1000000000; t.tv_sec++; } sem_timedwait(&wake, &t);
        for (auto &e : entries) { Mpc *m = e.m.load(std::memory_order_acquire); if (!m) break; if (e.dirty.exchange(false)) mt::set(m->w, m->t, e.param / K - 1, e.param % K, e.want); }
        const int64_t now = ms(); if (now < next) continue; next = now + 100;
        for (auto &e : entries) {   // the program's own values, but not while a change of ours may still be on its way
            Mpc *m = e.m.load(std::memory_order_acquire); if (!m) break; if (now - e.used > 2000 || now - e.setAt < 300 || e.dirty) continue;
            float v; if (!mt::get(m->w, m->t, e.param / K - 1, e.param % K, v) || !(v >= -.001f && v <= 1.001f)) continue;
            if (!e.dirty && now - e.setAt >= 300) { e.seen = std::fmin(1.f, std::fmax(0.f, v)); e.known = true; }
        }
    }
    return nullptr;
}
inline void start()   // on the scan thread
{
    static std::mutex g; std::lock_guard<std::mutex> l(g); if (running) return; static bool made = false; if (!made) { sem_init(&wake, 0, 0); made = true; }
    pthread_t th; failed = tl::spawn(&th, work, nullptr, 5, true); running = !failed;   // a little above ordinary threads: a lock must be there before its note
}
/* ---- the programs as targets ---- */
inline std::string plain(const std::string &s) { std::string r; for (unsigned char c : s) if (isalnum(c)) r += (char)tolower(c); return r; }
inline std::string skinOf(const std::string &plugin)   // the folder that holds an Akai / AIR plugin's Q-Link pages
{
    static const char *roots[] = {"/sdcard/Synths", "/usr/share/Akai/Content/Synths", "/media/az01-internal/Synths", "/usr/share/Akai/SME0/Synths"}; const std::string want = plain(plugin);
    for (int pass = 0; pass < 2; ++pass) for (auto r : roots) if (DIR *d = opendir(getenv("SR8_SYNTHS") ? getenv("SR8_SYNTHS") : r)) {
        std::string hit; while (dirent64 *e = readdir64(d)) { const std::string n = e->d_name; const size_t k = n.rfind(" - "); const std::string p = plain(k == std::string::npos ? n : n.substr(k + 3));
            if (p == want || (pass && (p == "air" + want || "air" + p == want))) { const std::string f = std::string(r) + "/" + n; if (getenv("SR8_SYNTHS") || !access((f + "/Plugin Skins/Q-Links.json").c_str(), R_OK)) { hit = (getenv("SR8_SYNTHS") ? getenv("SR8_SYNTHS") : std::string(r)) + "/" + n; break; } } }
        closedir(d); if (!hit.empty()) return hit; }
    return {};
}
inline void addPages(std::vector<tl::Bank> &v, const Page *p, int n, int inst, const std::string &pre)
{ for (int k = 0; k < n; ++k) { tl::Bank b; b.title = p[k].name; b.group = *p[k].group ? p[k].group : pre; for (int q = 0; q < 16; ++q) { const Id *x = idOf(p[k].id[q]); b.q[q] = !x ? -1 : inst == mt::WholeProgram && p == KGP && x->hidden >= 0 ? code(258, x->hidden) : code(inst, x->id); } v.push_back(b); } }
/* v2.8.0: DrumSynth Multi's pages drum by drum: its own three, then what they leave out (the sends first). Its 403 parameters: 47 for each of the
 * eight drums, 27 for all, of which eight more belong to one drum each. Read out of its Q-Links.json; if that looks different: false, as it was. */
enum { DS_DRUMS = 8, DS_PER = 4, DS_STEP = 47, DS_ALL = 403, DS_TAIL = 395, DS_PAN = 45 };
inline int dsDrum(int p) { return p >= 0 && p < DS_DRUMS * DS_STEP ? p / DS_STEP : p >= DS_TAIL && p < DS_TAIL + DS_DRUMS ? p - DS_TAIL : -1; }   // the drum a parameter belongs to
inline int dsMove(int p, int by) { return p >= DS_TAIL ? p + by : p + by * DS_STEP; }
inline bool drumPages(std::vector<tl::Bank> &v, const std::vector<std::string> &names)
{
    static const char *T[DS_PER] = {"SYNTH", "TRANS/DIST", "EQ/COMP", "SENDS"}; if (names.size() != DS_ALL || v.size() < DS_DRUMS * 3) return false; std::vector<tl::Bank> r;
    for (int d = 0; d < DS_DRUMS; ++d) {
        std::vector<bool> on(DS_STEP); for (int k = 0; k < 3; ++k) { tl::Bank b = v[(size_t)(d * 3 + k)]; for (int q : b.q) { if (q >= 0 && dsDrum(q) != d) return false; if (q >= 0 && q < DS_TAIL) on[(size_t)(q % DS_STEP)] = true; } b.title = b.group = T[k]; r.push_back(b); }
        tl::Bank b; b.title = b.group = T[3]; std::fill(b.q, b.q + 16, -1); int n = 0; for (int k = 42; k < 45; ++k) if (!on[(size_t)k]) { b.q[n++] = d * DS_STEP + k; on[(size_t)k] = true; }
        for (int k = 0; k < DS_STEP; ++k) if (!on[(size_t)k]) { if (n > 15) return false; b.q[n++] = d * DS_STEP + k; } r.push_back(b);
    }
    r.insert(r.end(), v.begin() + DS_DRUMS * 3, v.end()); v.swap(r); tl::addMore(v, names); return true;
}
/* v2.20.0: which of a drum's 47 parameters the Default Drum Synth map moves: Tune, Model, Click, Noise, Sweep, Diffuser / Delay / Reverb Send. Model
 * (0) and the sends (43, 42, 44) are always there. The eight knobs 7..14 are named after the drum's kind and model: they are looked for by name
 * on drum 1, and what its model does not have gets the place it has in the kick model Eighty (the default kit). The other drums get the same
 * places, as COPY TO ALL does. (Read from DrumSynth Multi's TUI.json and its .adsm files.) */
inline bool hasWord(const std::string &s, const char *w) { const size_t n = strlen(w); for (size_t k = 0; k + n <= s.size(); ++k) if (!strncasecmp(s.c_str() + k, w, n)) return true; return false; }
inline void dsMap(const Mpc &m, int *at)
{
    static const char *W[4] = {"Tune", "Click", "Noise", "Sweep"}; static const int SLOT[4] = {0, 2, 3, 4}, EIGHTY[4] = {7, 12, 13, 10}; bool used[15] = {}; int got[4] = {-1, -1, -1, -1};
    const auto ends = [&](const std::string &s, const char *w) { const size_t n = strlen(w); return s.size() >= n && !strcasecmp(s.c_str() + s.size() - n, w) && (s.size() == n || s[s.size() - n - 1] == ' '); };
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < 4; ++i) for (int k = 7; k < 15 && got[i] < 0; ++k) if (!used[k] && k < (int)m.names.size() && (pass ? hasWord(m.names[(size_t)k], W[i]) : ends(m.names[(size_t)k], W[i]))) { got[i] = k; used[k] = true; }
    for (int i = 0; i < 4; ++i) if (got[i] < 0) { int k = EIGHTY[i]; for (int n = 0; n < 8 && used[k]; ++n) k = 7 + (k - 6) % 8; got[i] = k; used[k] = true; }
    for (int i = 0; i < 4; ++i) at[SLOT[i]] = got[i]; at[1] = 0; at[5] = 43; at[6] = 42; at[7] = 44;
}
inline std::string signature(const Mpc &m)
{
    std::string s; for (int i = 0; i < 32; ++i) { float v = 0; int inst, id;
        if (m.t.kind == mt::Plugin) { inst = mt::ThePlugin; id = mt::PluginParam + (int)((long)i * (long)m.names.size() / 32); } else if (m.t.kind == mt::Drum) { inst = i / 2; id = i & 1 ? 513 : 518; } else { const int q = KGP[i / 16].id[i % 16]; const Id *x = idOf(q); inst = x && x->hidden >= 0 ? 258 : mt::WholeProgram; id = !x ? 7 : x->hidden >= 0 ? x->hidden : x->id; }
        mt::get(m.w, m.t, inst, id, v); char b[4]; snprintf(b, sizeof b, "%02x", (unsigned)std::lround(std::fmin(1.f, std::fmax(0.f, v)) * 255) & 255); s += b; }
    return s;
}
/* Where a program keeps "pad n plays note x" (juce-free: two arrays of 128 ints, note of each pad ("noteForPad" in a project), then pad of each note): the one place
 * where two such arrays are each other's inverse. -1: not found. */
inline long noteMapAt(U prog)
{
    std::vector<int> v(0x2400 / 4); size_t n = v.size(); while (n > 512 && !tl::safeRead((void *)prog, v.data(), n * 4)) n -= 256; if (n <= 512) return -1;
    for (size_t k = 0x400 / 4; k + 256 <= n; ++k) { bool ok = true; for (int i = 0; ok && i < 128; ++i) { const int p = v[k + (size_t)i]; ok = p >= 0 && p < 128 && v[k + 128 + (size_t)p] == i; } if (ok) return (long)k * 4; }   // the first: another program may lie right behind this one
    return -1;
}
inline bool padNotes(const Mpc &m, int *eight) { return m.noteMap >= 0 && alive(&m) && tl::safeRead((void *)(m.t.prog + (U)m.noteMap), eight, 32) && std::all_of(eight, eight + 8, [](int x) { return x >= 0 && x < 128; }); }
/* The track a VST plugin is on. JUCE leaves its own plugin object in the effect's resvd2; else the object that names the effect soonest
 * (its neighbour in memory may name one too, further on). */
inline const mt::Track *trackOf(const mt::World &w, const AEffect *fx)
{
    const U host = mt::rd((U)&fx->resvd2); const mt::Track *best = nullptr; U at = 0x800;
    for (auto &t : w.t) if (t.kind == mt::Plugin && t.vst && t.plug) { if (t.plug == host) return &t; for (U o = 0; o < at; o += sizeof(U)) if (mt::rd(t.plug + o) == (U)fx) { best = &t; at = o; } }
    return best;
}
/* Our own track. If nothing leads from it to our effect: the only track there is with a plugin of our name (2.0.0 build 2). */
inline const mt::Track *ownTrack(const mt::World &w, const AEffect *self)
{
    if (const mt::Track *t = trackOf(w, self)) return t; const mt::Track *one = nullptr; int n = 0;
    for (auto &t : w.t) if (t.kind == mt::Plugin && t.plugin == mt::kOwnName) { one = &t; ++n; } for (auto &t : w.stray) n += t.kind == mt::Plugin && t.plugin == mt::kOwnName; return n == 1 ? one : nullptr;
}
inline void readPads(Mpc &m)   // the pad of each note, as it is now
{
    int v[128]; if (m.noteMap < 0 || !alive(&m) || !tl::safeRead((void *)(m.t.prog + (U)m.noteMap + 512), v, sizeof v)) return;
    for (int i = 0; i < 128; ++i) if (v[i] >= 0 && v[i] < 128) m.padOf[i] = (uint8_t)v[i]; m.padKnown = true;
}
inline std::vector<Mpc *> made; inline std::mutex madeLock;
inline std::vector<tl::Target> targets(const mt::World &w, const std::atomic<bool> &quit, std::vector<tl::Target> &vst)   // on the scan thread; tells the VST targets their tracks
{
    std::vector<tl::Target> out; if (w.t.empty()) return out; tl::stage = "pages"; start(); std::lock_guard<std::mutex> l(madeLock);
    for (const mt::Track &t : w.t) {
        if (quit) break; if (!t.aps || (t.kind == mt::Plugin && (!t.plug || (!t.vst && (t.plugin.empty() || t.plugin == mt::kOwnName))))) continue;
        tl::Target *mine = nullptr; if (t.vst) { for (auto &g : vst) if (trackOf(w, g.fx) == &t) mine = &g; if (!mine) continue; }   // VST plugins come from tl::scan: only their track is of interest
        Mpc *m = nullptr; for (Mpc *x : made) if (x->t.obj == t.obj && x->t.prog == t.prog && x->t.plug == t.plug && x->t.kind == t.kind) m = x;
        if (!m) {
            m = new Mpc; m->w = w; m->w.t.clear(); m->t = t; m->noteMap = noteMapAt(t.prog); readPads(*m); const int n = t.kind == mt::Plugin && !t.vst ? mt::numParams(w, t) : 0; if (t.kind == mt::Plugin && !t.vst && (n < 1 || n > 4096)) { delete m; continue; }
            for (int i = 0; i < n; ++i) m->names.push_back(mt::paramName(w, t, i));
            if (t.vst) {}
            else if (t.kind == mt::Plugin) { m->banks = tl::loadBanks(skinOf(t.plugin), n); if (t.plugin == "DrumSynth:Multi" && drumPages(m->banks, m->names)) { m->units = DS_DRUMS; m->per = DS_PER; } else tl::addMore(m->banks, m->names); for (auto &b : m->banks) for (int &q : b.q) if (q >= 0) q = code(mt::ThePlugin, mt::PluginParam + q); }
            else if (t.kind == mt::Drum) { for (int p = 0; p < PADS; ++p) { addPages(m->banks, PAD, NPAD, p, ""); m->units = PADS; m->per = NPAD; } addPages(m->banks, KIT, 1, mt::WholeProgram, ""); }
            else { addPages(m->banks, KGP, NKGP, mt::WholeProgram, ""); for (int k = 0; k < KEYS; ++k) addPages(m->banks, KEY, NKEY, k, "KEYGROUP " + std::to_string(k + 1)); }
            made.push_back(m);
        }
        m->t.name = t.name; if (mine) { mine->trk = m; continue; } tl::Target g; g.mpc = g.trk = m; g.fx = (AEffect *)t.prog; g.name = t.kind == mt::Plugin ? t.plugin : t.name.empty() ? "Track" : t.name; g.banks = m->banks; g.units = m->units; g.per = m->per; g.sig = signature(*m);
        uint32_t h = 2166136261u; for (unsigned char c : t.kind == mt::Plugin ? "AIR " + t.plugin : std::string(t.kind == mt::Drum ? "Drum" : "Keygroup")) { h ^= c; h *= 16777619u; } g.id.uniqueID = (VstInt32)h; out.push_back(g);
    }
    return out;
}
/* ---- pads ---- The MPC keeps, in the program of a plugin track, a byte that says "drum pads" and sets it by itself only for its own
 * DrumSynth:Multi. Two tiny virtual functions return it (slot 7) and its opposite (slot 6); where the byte is, is read out of them.
 * Only our own track is changed, nothing else, and nothing if any of this looks different. true = done. */
inline long flagAt(const mt::World &w, U prog)
{
    uint32_t a[4], b[3]; const U n = mt::slot(w.exe, prog, 6), y = mt::slot(w.exe, prog, 7); if (!n || !y || ((n | y) & 3) || !tl::safeRead((void *)n, a, 16) || !tl::safeRead((void *)y, b, 12)) return -1;
    if (a[0] != b[0] || a[1] != b[1] || a[2] != 0xE2200001u || a[3] != 0xE12FFF1Eu || b[2] != 0xE12FFF1Eu || (b[0] & 0xFFFFF000u) != 0xE2800000u || (b[1] & 0xFFFFF000u) != 0xE5D00000u) return -1;   // add r0, r0, #x; ldrb r0, [r0, #y]; (eor r0, r0, #1;) bx lr
    const uint32_t i = b[0] & 255, r = (b[0] >> 8 & 15) * 2, x = r ? i >> r | i << (32 - r) : i; const long at = (long)x + (long)(b[1] & 4095); return at > 0 && at < 0x8000 ? at : -1;
}
/* Tracks that exist but are not in the list that was found: real ones are being rendered. Puts a door in front of every track. */
inline void doorsFor(mt::World &w, const AEffect *self, const std::atomic<bool> &quit)
{
    tl::stage = "doors"; static std::mutex g; std::lock_guard<std::mutex> l(g); std::vector<std::pair<mt::Track, unsigned>> s;
    for (auto &t : w.stray) if (mt::Door *d = mt::open(w, t)) s.push_back({t, d->blocks.load()});
    if (!s.empty()) { for (int i = 0; i < 20 && !quit; ++i) usleep(10000); for (auto &x : s) if (mt::Door *d = mt::doorOf(x.first.render)) if (d->blocks != x.second && mt::alive(w, x.first)) w.t.push_back(x.first); }
    const mt::Track *me = ownTrack(w, self); for (auto &t : w.t) if (mt::Door *d = mt::open(w, t)) if (me == &t) d->own = true;
}
struct Own { mt::World w; mt::Track t; std::atomic<U> fn{0}; std::atomic<U> trk{0}; U trkVt = 0; long trkOff = 0; bool armed = false, mon = false; };   // our own track, once found; trk: the MPC's Track object
inline void setTrk(Own &o, U k, long off) { o.trkVt = mt::rd(k); o.trkOff = off; o.trk.store(k, std::memory_order_release); }
/* ---- recording into the pattern instead of the MPC's clip ---- v2.5.0. While the MPC records it also writes a pad's notes into the clip of the
 * track, if the track is armed. The sequencer asks one small function (monitoring, kind of input, armed), so for as long as the MPC records, our
 * own track's "armed" reads false and its input monitoring, if on auto (2), reads on (3): it is heard as before, and nothing is written.
 * Both are put back when the recording ends. Where the two are is read out of that function's callers: all must agree. */
struct Arm { std::atomic<int> state{0}; long arm = 0, mon = 0; int callers = 0; }; inline Arm arm;   // state 0 not looked for, 1 busy, 2 there, 3 not possible
inline void armFind(const mt::Exe &e, U trackTi, const std::atomic<bool> &quit)
{
    int z = 0; if (!arm.state.compare_exchange_strong(z, 1)) return; int res = 3; const long ra = mt::baseOff(e, trackTi, "13RecordArmable"), mo = mt::baseOff(e, trackTi, "15MidiMonitorable");
    arm.callers = 0; static const uint32_t A[9] = {0xe3510003, 0x03a00000, 0x12020001, 0xe3500000, 0x0a000002, 0xe3d13004, 0x13a00001, 0x03a00000, 0xe12fff1e}; std::vector<uint32_t> b((1 << 18) + 16); U fn = 0; int n = 0; long at = -1; bool same = ra > 0 && mo > 0;
    auto each = [&](auto f) { for (auto &s : e.seg) if (s.x) for (U off = 0, len = s.b - s.a; off < len; off += 1 << 20) { if (quit) return; const size_t k = std::min<U>((1 << 20) + 64, len - off); if (tl::safeRead((void *)(s.a + off), b.data(), k)) f(s.a + off, k / 4); } };
    if (same) each([&](U a, size_t k) { for (size_t i = 0; i + 9 <= k && i < 1 << 18; ++i) if (b[i] == A[0] && !memcmp(&b[i], A, sizeof A)) { fn = a + (U)i * 4; ++n; } });
    if (n == 1) { uint32_t p[40]; long mode = -1; if (tl::safeRead((void *)(fn - sizeof p), p, sizeof p)) for (int i = 0; i + 1 < 40; ++i) if ((p[i] & 0xfffff000u) == 0xe5903000u && p[i + 1] == 0xe3530003u) mode = (long)(p[i] & 4095);
        each([&](U a, size_t k) { for (size_t i = 0; i < k && i < 1 << 18; ++i) { const uint32_t x = b[i]; if ((x >> 24) != 0xeb || a + (U)i * 4 + 8 + (U)((int32_t)(x << 8) >> 6) != fn) continue;
            uint32_t q[8]; long ar = -1, m = -1; int r1 = -1, r2 = -2; if (!tl::safeRead((void *)(a + (U)i * 4 - 32), q, 32)) { same = false; continue; }
            for (uint32_t y : q) { if ((y & 0xfff0f000u) == 0xe5d02000u) { ar = (long)(y & 4095); r1 = y >> 16 & 15; } if ((y & 0xfff0f000u) == 0xe2800000u) { const uint32_t v = y & 255, r = (y >> 8 & 15) * 2; m = (long)(r ? v >> r | v << (32 - r) : v); r2 = y >> 16 & 15; } }
            ++arm.callers; same &= ar >= ra && ar < ra + 0x34 && m == mo && r1 == r2 && (at < 0 || at == ar); at = ar; } });
        if (same && arm.callers >= 3 && mode > 0 && mode < 0x20) { arm.arm = at; arm.mon = mo + mode; res = 2; mt::armAt = arm.arm; mt::monAt = arm.mon; } }
    arm.state.store(quit ? 0 : res, std::memory_order_release);   // cut short: again at the next SCAN
}
inline bool trkAlive(const Own &o, U k) { return k && mt::rd(k) == o.trkVt && mt::rd(k + (U)o.trkOff) == o.t.prog; }
inline bool recHold(Own &o, bool rec)   // audio thread; true: our track was armed until now
{
    const U k = o.trk.load(std::memory_order_acquire); if (!k || arm.state.load(std::memory_order_acquire) != 2 || (!rec && !o.armed) || !trkAlive(o, k)) { if (!rec) o.armed = o.mon = false; return false; }
    uint8_t *a = (uint8_t *)(k + (U)arm.arm); int *m = (int *)(k + (U)arm.mon);
    if (rec) { if (__atomic_load_n(a, __ATOMIC_RELAXED) != 1) return false; if (__atomic_load_n(m, __ATOMIC_RELAXED) == 2) { __atomic_store_n(m, 3, __ATOMIC_RELEASE); o.mon = true; } __atomic_store_n(a, (uint8_t)0, __ATOMIC_RELEASE); o.armed = true; return true; }
    else { __atomic_store_n(a, (uint8_t)1, __ATOMIC_RELEASE); if (o.mon) __atomic_store_n(m, 2, __ATOMIC_RELEASE); o.armed = o.mon = false; }
    return false;
}
/* v2.9.1: the same for every OTHER armed track that pads can play (the owner's report: with OVERDUB on, the pads that write into StepRunner-8 were
 * written into the clip of armed track 1 too; it was only kept from sounding). Held as long as the pads go to StepRunner-8: from the start of the
 * recording if our track is armed or got the last pad hit, else from the first hit on it, until a pad hit that is only for another track. Audio
 * tracks are left alone. A track armed by hand meanwhile is held at the next hit on our track; its new state wins over what is put back. */
struct Held { U obj = 0, prog = 0; bool mon = false; };
struct RecAll { std::atomic<bool> scanned{false}; std::atomic_flag in = ATOMIC_FLAG_INIT; mt::World w; U own = 0; bool rec = false, on = false; int64_t due = 0; Held h[64]; int n = 0; std::atomic<int> most{0}; }; inline RecAll all;
struct AllIn { bool ok; explicit AllIn(bool wait) { ok = !all.in.test_and_set(std::memory_order_acquire); while (!ok && wait) { sched_yield(); ok = !all.in.test_and_set(std::memory_order_acquire); } } ~AllIn() { if (ok) all.in.clear(std::memory_order_release); } };
inline void othersKnow(const mt::World &w) { if (!w.trackVt || w.progOff < 0) return; mt::World c = w; AllIn g(true); std::swap(all.w, c); all.scanned = true; }   // after a scan
inline bool padProgram(const mt::Exe &e, U prog) { const std::string c = mt::className(e, mt::typeOf(e, prog)); return c == "11DrumProgram" || c == "15KeygroupProgram" || c == "13PluginProgram" || c == "11MidiProgram" || c == "9CVProgram" || c == "11ClipProgram"; }
inline void othersHold()   // with all.in
{
    if (!all.scanned || arm.state.load(std::memory_order_acquire) != 2) return; const mt::World &w = all.w;
    const auto one = [&](U o) {
        if (!o || (o & 3) || o == all.own || mt::rd(o) != w.trackVt) return; uint8_t a = 0; int m = 0; const U pa = o + (U)arm.arm, pm = o + (U)arm.mon, prog = mt::rd(o + (U)w.progOff);
        if (!tl::safeRead((void *)pa, &a, 1) || a != 1 || !tl::safeRead((void *)pm, &m, 4) || !prog || !padProgram(w.exe, prog)) return;
        int i = 0; while (i < all.n && all.h[i].obj != o) ++i; if (i == 64) return; Held &h = all.h[i]; if (i == all.n) { h = {o, prog, false}; ++all.n; } h.prog = prog;
        if (m == 2) { __atomic_store_n((int *)pm, 3, __ATOMIC_RELEASE); h.mon = true; } __atomic_store_n((uint8_t *)pa, (uint8_t)0, __ATOMIC_RELEASE); if (all.n > all.most) all.most = all.n; };
    U l[256]; const U b = w.vec ? mt::rd(w.vec) : 0, z = b ? mt::rd(w.vec + sizeof(U)) : 0; const size_t k = z > b && z - b <= sizeof l && !((z - b) & 3) ? (z - b) / sizeof(U) : 0;   // the MPC's list as it is now
    if (k && tl::safeRead((void *)b, l, k * sizeof(U)) && mt::rd(l[0]) == w.trackVt) for (size_t i = 0; i < k; ++i) one(l[i]);
    for (const mt::Track &t : w.t) one(t.obj);   // and the ones the scan found outside it
    all.on = true;
}
inline void othersFree()   // with all.in
{
    for (int i = 0; i < all.n; ++i) { const Held &h = all.h[i]; if (mt::rd(h.obj) != all.w.trackVt || mt::rd(h.obj + (U)all.w.progOff) != h.prog) continue; uint8_t a = 1; int m = 0;
        if (tl::safeRead((void *)(h.obj + (U)arm.arm), &a, 1) && a == 0) __atomic_store_n((uint8_t *)(h.obj + (U)arm.arm), (uint8_t)1, __ATOMIC_RELEASE);
        if (h.mon && tl::safeRead((void *)(h.obj + (U)arm.mon), &m, 4) && m == 3) __atomic_store_n((int *)(h.obj + (U)arm.mon), 2, __ATOMIC_RELEASE); }
    all.n = 0; all.on = false;
}
inline void othersHit() { AllIn g(false); if (g.ok && all.rec) { all.due = 0; othersHold(); } }   // a pad has just played StepRunner-8
/* audio thread, with recHold. armed: our own track was armed until just now */
inline void recOthers(Own *o, bool rec, bool armed)
{
    AllIn g(!rec); if (!g.ok) return; const int64_t now = mt::us(); if (o && o->trk) all.own = o->trk;
    if (!rec) { if (all.rec) { mt::onOwn = nullptr; othersFree(); all.rec = false; all.due = 0; } return; }
    if (!all.rec) { all.rec = true; mt::onOwn = &othersHit; if (armed || (mt::lastOwn && mt::lastOwn >= mt::lastOther)) { mt::lastOwn = now; othersHold(); } return; }
    if (armed && !all.on) all.due = now + 100000;   // armed or selected meanwhile: the MPC may still be taking the arming off the track before it
    if (all.due && now >= all.due) { all.due = 0; mt::lastOwn = now; othersHold(); }
    if (all.on && mt::lastOther > mt::lastOwn) othersFree();   // the pads play another track now: that one records as always
}
/* The MPC's own function that gives a track its first pad colours and pad notes. For a track with drum pads: the DrumSynth:Multi colours and
 * pad n = note n - 1. Found by its code: every instruction must be the one read in 3.10.1.12 (hash; only call targets may differ). */
inline U defaultsFn(const mt::Exe &e, const std::atomic<bool> &quit)
{
    static const uint32_t A[5] = {0xe286400c, 0xe286606c, 0xe514100c, 0xe5142004, 0xe284400c}; std::vector<char> b((1 << 20) + 32); U hit = 0; int n = 0;
    for (auto &s : e.seg) if (s.x) for (U off = 0, z = s.b - s.a; off < z; off += 1 << 20) { if (quit) return 0; const size_t k = std::min<U>((1 << 20) + 16, z - off); if (!tl::safeRead((void *)(s.a + off), b.data(), k)) continue;
        for (const char *p = b.data(); (p = (const char *)memmem(p, (size_t)(b.data() + k - p), A, sizeof A)); ++p) { hit = s.a + off + (U)(p - b.data()); ++n; } }
    if (n != 1) return 0; uint32_t c[131], h = 2166136261u; hit -= 0x258; if (!tl::safeRead((void *)hit, c, sizeof c)) return 0;
    for (uint32_t x : c) { if ((x >> 24 & 15) == 11) x &= 0xff000000u; for (int i = 0; i < 4; ++i) { h ^= x >> (8 * i) & 255; h *= 16777619u; } }
    return h == 0xbc9683ceu ? hit : 0;
}
/* Our own track without any search: the MPC is in our track's render() when it calls us, so the program is on that thread's stack. `words`: a
 * copy of it. On the UI thread. Sets the drum pads too. */
inline bool ownFromStack(const std::vector<U> &words, const AEffect *self, Own &own, std::string &why)
{
    own.w.exe = mt::exe(); const mt::Exe &e = own.w.exe; why = "not on the stack"; if (!e.ok) return false; U was = 0;
    /* ours is the program that holds JUCE's object of our effect, itself or inside a wrapper (mt::inside); else the only one on the stack with a plugin of our name */
    const U host = mt::rd((U)&self->resvd2); std::vector<U> named; int seen = 0;
    const auto ours = [&](U prog) { for (U o = 0; o < 0x3000; o += sizeof(U)) { const U x = mt::rd(prog + o); if (x && x == host) return true; } const U p = mt::plugOf(e, prog); if (!p) return false; const std::string n = mt::plugName(e, p); if (n != mt::kOwnName) return false;
        if (host && mt::inside(e, p, n) == host) return true; if (std::find(named.begin(), named.end(), prog) == named.end()) named.push_back(prog); return false; };
    for (int turn = 0; turn < 2; was = 0, ++turn) for (U q : words) {
        if (!q || (q & 3) || q == was) continue; was = q; const U v = mt::rd(q); if (!v || (v & 3) || !mt::in(e, v, false)) continue;
        const U ti = mt::rd(v - sizeof(U)); if (mt::className(e, ti) != "13PluginProgram") continue; const U prog = q + mt::rd(v - 2 * sizeof(U)); if (mt::typeOf(e, prog) != ti) continue;
        if (!turn) ++seen; if (turn ? named.size() != 1 || prog != named[0] : !ours(prog)) continue;
        const long at = flagAt(own.w, prog); uint8_t b = 255; if (at < 0 || !tl::safeRead((void *)(prog + (U)at), &b, 1) || b > 1) { why = "pad flag not found"; return false; }
        U *pair = new U[2]{0x53523821, prog}; own.w.trackVt = pair[0]; own.w.progOff = sizeof(U); own.t.obj = (U)pair; own.t.prog = prog; own.t.progVt = mt::rd(prog);   // stands in for the Track object
        { const long m = mt::baseOff(e, ti, "12MidiPlayable"), r = mt::baseOff(e, ti, "10Renderable"); if (m > 0) own.t.midi = prog + (U)m; if (r > 0) own.t.render = prog + (U)r; }
        __atomic_store_n((uint8_t *)(prog + (U)at), (uint8_t)1, __ATOMIC_RELEASE); why = "drum pads on, own track from the stack";
        const auto isTrk = [&](U k) { if (!k || (k & 3) || mt::className(e, mt::typeOf(e, k)) != "5Track") return false; for (long o = 0; o < 0x1000; o += sizeof(U)) if (mt::rd(k + (U)o) == prog) { setTrk(own, k, o); return true; } return false; };   // the Track that holds this program
        U last = 0; for (U k : words) { if (k == last) continue; last = k; if (isTrk(k)) return true; } for (U o = 0; o < 0x3000; o += sizeof(U)) if (isTrk(mt::rd(prog + o))) return true;
        why += ", its Track object not"; return true;
    }
    if (seen) why = named.size() > 1 ? "several StepRunner-8 on the stack" : "a program on the stack, not ours";
    return false;
}
/* On the MPC's UI thread only. 0: not possible, 1: they are there, 2: asked for (the MPC's audio engine puts them in). */
inline void *findFn(void *p) { static const std::atomic<bool> no{false}; Own *o = (Own *)p; o->fn = defaultsFn(o->w.exe, no); if (const U k = o->trk) armFind(o->w.exe, mt::typeOf(o->w.exe, k), no); return nullptr; }   // (80 MB of program to go through: not on the UI thread)
inline int drumLook(const Own &o)
{
    static const int C[8] = {0x7f0000, 0x7f7f00, 0x7f3300, 0x7f3300, 0x7f7f00, 0x114f68, 0x114f68, 0x7f3300}; int c[8], type = 0;
    if (!o.fn || !mt::alive(o.w, o.t) || !tl::safeRead((void *)(o.t.prog + 0x167c), c, sizeof c) || !tl::safeRead((void *)(o.t.prog + 0x1140), &type, 4) || type != 3 || noteMapAt(o.t.prog) != 0x1170) return 0;
    if (!memcmp(c, C, sizeof c)) return 1;
    ((void (*)(U, U))o.fn.load())(o.t.prog, o.t.prog + 0x40); return 2;
}
inline bool drumPads(const mt::World &w, const AEffect *self, std::string &why, Own &own)
{
    const mt::Track *me = ownTrack(w, self);
    if (!me) { why = w.t.empty() ? w.why : "own track not found"; return false; }
    const long at = flagAt(w, me->prog); if (at < 0) { why = "pad flag not found"; return false; }
    for (auto &t : w.t) if (t.kind == mt::Plugin) { uint8_t v = 255; const bool ds = t.plugin == "DrumSynth:Multi"; if (!tl::safeRead((void *)(t.prog + (U)at), &v, 1) || v > 1 || (ds && !v)) { why = "pad flag differs"; return false; } }
    if (!mt::alive(w, *me)) { why = "track changed"; return false; }
    __atomic_store_n((uint8_t *)(me->prog + (U)at), (uint8_t)1, __ATOMIC_RELEASE); char b[64]; snprintf(b, sizeof b, "drum pads on, flag at +0x%lx", at); why = b; own.w = w; own.w.t.clear(); own.t = *me; setTrk(own, me->obj, w.progOff); return true;
}
}
