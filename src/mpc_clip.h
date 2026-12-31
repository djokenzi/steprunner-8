#pragma once
// mpc_clip.h: make a clip on one of the MPC's tracks and put notes and automation into it, with the MPC's own functions (undoable commands).
// Read in MPC 3.10.1.12, 32-bit. Every function is found by its code: all instructions must be the ones read there, only the targets of calls may
// differ. Anything else: nothing is called, and the differences go to the log. NOT part of the SDK's host contract.
// How it hangs together: MpcClipLanes (the clip matrix) has the tracks as columns and the clip rows; row 0 is the arrangement.
// The MPC makes two of them (0x1002a6c, 0x1002b74), for the same project; only the list of tracks they show differs. Take one that shows the track.
//   lanes + 0x17c the commands, + 0x184 Project, + 0x1bc {.., first track, end}, + 0x1c0 the clips, + 0x34 columns, + 0x48 rows
// Everything here must run on the MPC's UI thread, with no lock of ours held: the MPC tells its listeners (us too) at once.
#include "mpc_tracks.h"
#include <set>
namespace mc {
using mt::U;
#include "mpc_clip_code.inc"
enum { PPQ = 960, C_CMDS = 0x17c, C_PROJECT = 0x184, C_TRACKS = 0x1bc, C_CLIPS = 0x1c0, C_COLS = 0x34, C_ROWS = 0x48, S_ROWS = 0x2c, P_SEQ = 0xe4 };
typedef void (*Log)(const char *, ...);
/* one event, as the MPC's own constructors fill it in (0x2724d84, 0x2725438) */
struct Event {
    int64_t at; int32_t type; int32_t z0; union { struct { float vel; uint8_t mod[20]; } n; struct { int32_t inst; float value; int32_t param; int32_t z[3]; } a; }; int64_t len; uint8_t note, z1, prob, x; int32_t z2; };
static_assert(sizeof(Event) == 56 && offsetof(Event, len) == 40 && offsetof(Event, note) == 48, "Event");
inline Event noteEvent(int64_t at, int note, float vel, int64_t len) { Event e; memset(&e, 0, sizeof e); e.at = at; e.type = 3; e.n.vel = vel; e.n.mod[2] = e.n.mod[3] = 0x78; e.n.mod[7] = 0x32; e.n.mod[8] = 0x64; e.len = len; e.note = (uint8_t)note; e.prob = 100; e.x = 0xc5; return e; }
/* Which pad a point belongs to, as the MPC's own event factory (0x27ea708) decides it. NOT the index mt::set takes: most of a pad's parameters want
 * the pad's NOTE (program: noteForPad, 128 ints), some its index; the whole program 257, the plugin itself 256. Compared with the factory, run offline,
 * for all 453 ids StepRunner-8 can link (tests/factory.cpp). -1: not known */
inline int context(int inst, int param, const int *noteForPad)
{
    if (inst == 256 || inst == 257) return inst; if (inst < 0 || inst > 127) return -1; static const short R[][2] = {{605, 637}, {1109, 1112}, {1163, 1166}, {1171, 1177}, {1207, 1217}, {1219, 1237}, {1241, 1242}, {1244, 1250}, {1252, 1252}, {1255, 1257}, {1259, 1259}, {1262, 1264}, {1266, 1266}, {1269, 1271}, {1273, 1273}, {1277, 1288}, {3143, 3146}, {3208, 3215}, {3224, 3255}};
    for (auto &r : R) if (param >= r[0] && param <= r[1]) return inst; return noteForPad ? noteForPad[inst] : -1;
}
/* inst: from context(); param: as in mt::set. mt::set's inst: pad or keygroup, 257 the program, 256 the plugin with id 4096 + n */
inline Event autoEvent(int64_t at, int inst, int param, float v) { Event e; memset(&e, 0, sizeof e); e.at = at; e.type = 2; e.a.inst = inst; e.a.value = v; e.a.param = param; e.prob = 100; return e; }
/* ids whose values are not 0..1 in an event (the owner's handover document, 3.5): not written */
inline bool unscaled(int id) { static const short R[][2] = {{0x103, 0x109}, {0x10b, 0x10b}, {0x40d, 0x40d}, {0x415, 0x415}, {0x41d, 0x41d}, {0x425, 0x425}, {0x45d, 0x45d}, {0x462, 0x46d}, {0x488, 0x488}, {0x48f, 0x492}, {0xc07, 0xc07}, {0xc0f, 0xc0f}, {0xc17, 0xc17}, {0xc1f, 0xc1f}, {0xc2b, 0xc36}, {0xc43, 0xc46}, {0xc6e, 0xc76}, {0xc90, 0xc97}}; for (auto &r : R) if (id >= r[0] && id <= r[1]) return true; return false; }
struct Coords { U track; U row; uint8_t arrangement; uint8_t z[3]; };   // arrangement 1: row is the Sequence instead, the list is the track's own in it
/* a task for the MPC's audio thread, in the MPC's own layout: what to run, how to copy it (0 copy, 1 throw away, 2: does not need the heap), 144 bytes of its own */
struct Task { void (*run)(U *); int (*manage)(int, U *, U *); U st[36]; };
struct Ptr { U p = 0, count = 0; };   // a shared_ptr of the MPC's
struct Fns { void (*clipAt)(Ptr *, U lanes, int col, int row) = nullptr; void (*create)(U lanes, int col, int row, int64_t len) = nullptr; U (*listOf)(U clips, const Coords *) = nullptr; void (*add)(Ptr *, U cmds, U list, const Event *) = nullptr; void (*release)(U count) = nullptr;
    void (*modify)(Ptr *, U cmds, U list, const void *take, const void *add, const void *pairs, const void *name, const void *what, int, int) = nullptr; U lenBars = 0; bool ok = false;
    /* v2.12.0, each may be missing: */ int (*remove)(U lanes, int col, int row) = nullptr; void (*launch)(U lanes, int col, int row) = nullptr;   // launch: also starts the MPC if it is stopped
    bool (*mark)(U scheduler, U track, int row) = nullptr; void (*lock)(U) = nullptr; void (*unlock)(U) = nullptr; bool (*push)(U queue, Task *, U owner) = nullptr; };   // for arm() and Watch; the first is for the audio thread only   // modify: nullptr = event by event. lenBars: a Sequence's length in bars is at this offset, 0 = not known
inline void drop(const Fns &f, Ptr &p) { if (p.count) f.release(p.count); p = Ptr(); }

/* ---- finding them ---- */
inline uint32_t strict(uint32_t x) { return (x >> 24 & 15) == 11 ? x & 0xff000000u : x; }
inline uint32_t loose(uint32_t x) { const uint32_t k = x >> 25 & 7; return (x >> 24 & 14) == 10 ? x & 0xff000000u : k == 2 || k == 1 ? x & 0xfffff000u : x; }   // also without offsets and constants
inline int diff(const uint32_t *got, const uint32_t *want, int n, Log log, const char *name)
{
    int bad = 0; for (int i = 0; i < n; ++i) if (strict(got[i]) != want[i]) { if (++bad <= 12 && log) log("   %s[%d] is %08x, not %08x", name, i, got[i], want[i]); }
    return bad;
}
inline void dump(U at, const uint32_t *b, int n, Log log, const char *name) { for (int i = 0; i < n; i += 8) { char s[120]; int k = 0; for (int j = i; j < i + 8 && j < n; ++j) k += snprintf(s + k, sizeof s - (size_t)k, " %08x", b[j]); log("   %s +%03x%s", name, i * 4, s); } (void)at; }
inline U callAt(U f, int i) { const uint32_t x = (uint32_t)mt::rd(f + (U)i * 4); return x >> 24 == 0xeb ? f + (U)i * 4 + 8 + (U)((int32_t)(x << 8) >> 6) : 0; }
/* the same function compiled twice (const and not const) is fine: same instructions, same calls */
inline bool twins(U a, U b, int n) { for (int i = 0; i < n; ++i) if (callAt(a, i) != callAt(b, i)) return false; return true; }
template <int N> inline U findCode(const mt::Exe &e, const uint32_t (&want)[N], const std::atomic<bool> &quit, Log log, const char *name)
{
    std::vector<uint32_t> b((1 << 18) + N); U hit = 0, near[3] = {}; int n = 0, nn = 0;
    for (auto &s : e.seg) if (s.x) for (U off = 0, z = s.b - s.a; off < z; off += 1 << 20) {
        if (quit) return 0; const size_t k = std::min<U>((1 << 20) + N * 4, z - off) / 4; if (!tl::safeRead((void *)(s.a + off), b.data(), k * 4)) continue;
        for (size_t i = 0; i + N <= k && i < 1 << 18; ++i) { if (loose(b[i]) != loose(want[0]) || loose(b[i + 1]) != loose(want[1])) continue; int j = 2; while (j < N && strict(b[i + (size_t)j]) == want[j]) ++j; const U at = s.a + off + (U)i * 4;
            if (j == N && strict(b[i]) == want[0] && strict(b[i + 1]) == want[1]) { if (!n) { hit = at; n = 1; } else if (!twins(hit, at, N)) ++n; continue; } j = 2; while (j < N && loose(b[i + (size_t)j]) == loose(want[j])) ++j; if (j >= 24) { if (nn < 3) near[nn] = at; ++nn; } } }
    if (n == 1) { log(" %s at +0x%lx", name, (unsigned long)(hit - e.base)); return hit; }
    log(" %s: %d times, %d like it", name, n, nn); for (int i = 0; i < std::min(nn, 3); ++i) { uint32_t g[N]; if (tl::safeRead((void *)near[i], g, sizeof g)) { log("  like it at +0x%lx", (unsigned long)(near[i] - e.base)); diff(g, want, N, log, name); dump(near[i], g, N, log, name); } }
    return 0;
}
template <int N> inline U checkSlot(const mt::Exe &e, U vt, int k, const uint32_t (&want)[N], Log log, const char *name)
{
    const U f = mt::rd(vt + (U)k * sizeof(U)); uint32_t g[N]; if (!f || (f & 3) || !mt::in(e, f, true) || !tl::safeRead((void *)f, g, sizeof g)) { log(" %s: slot %d is no code", name, k); return 0; }
    if (const int d = diff(g, want, N, log, name)) { log(" %s: %d instructions differ, at +0x%lx", name, d, (unsigned long)(f - e.base)); dump(f, g, N, log, name); return 0; }
    log(" %s at +0x%lx", name, (unsigned long)(f - e.base)); return f;
}
template <int N> inline bool same(const mt::Exe &e, U f, const uint32_t (&want)[N], Log log, const char *name)
{ uint32_t g[N]; if ((f & 3) || !mt::in(e, f, true) || !tl::safeRead((void *)f, g, sizeof g)) { log(" %s: no code", name); return false; } const int d = diff(g, want, N, log, name); log(" %s at +0x%lx, %d differ", name, (unsigned long)(f - e.base), d); if (d) dump(f, g, N, log, name); return !d; }
/* where a Sequence has its length in bars: out of the code that shows it on a Q-Link (QLinkLengthBarsLogic, slot 5: project->sequence->length) */
inline U lengthAt(const mt::Exe &e, const std::atomic<bool> &quit)
{ const U vt = mt::findVtable(e, "20QLinkLengthBarsLogic", quit), f = vt ? mt::rd(vt + 5 * sizeof(U)) : 0; uint32_t c[5]; if (!f || (f & 3) || !tl::safeRead((void *)f, c, sizeof c)) return 0; return (c[0] & 0xfffff000u) == 0xe5903000u && c[1] == (0xe5933000u | P_SEQ) && (c[2] & 0xffffff00u) == 0xed930a00u && c[3] == 0xeeb80ac0u && c[4] == 0xe12fff1eu ? (c[2] & 255) * 4 : 0; }
struct Clips { Fns f; U vt = 0; std::vector<U> lanes; mt::Exe exe; U trackVt = 0; std::string why = "not looked for"; };
inline bool lanesOk(const Clips &c, U l)
{
    const U t = mt::rd(l + C_TRACKS), a = t ? mt::rd(t + 4) : 0, z = t ? mt::rd(t + 8) : 0, s = mt::rd(l + C_CLIPS), cmd = mt::rd(l + C_CMDS), prj = mt::rd(l + C_PROJECT);
    return mt::rd(l) == c.vt && a && z > a && z - a <= 2048 && mt::rd(mt::rd(a)) == c.trackVt && s && cmd && mt::rd(l + C_ROWS) < 4096 && mt::rd(s + S_ROWS) < 4096
        && mt::className(c.exe, mt::typeOf(c.exe, prj)) == "7Project" && mt::className(c.exe, mt::typeOf(c.exe, mt::rd(cmd + 0x30))) == "14CommandManager";
}
inline Clips find(const mt::World &w, const std::atomic<bool> &quit, Log log)   // on an ordinary thread
{
    Clips c; c.exe = w.exe; c.trackVt = w.trackVt; if (!w.exe.ok || !w.trackVt) { c.why = "no tracks"; return c; }
    c.vt = mt::findVtable(w.exe, "12MpcClipLanes", quit); if (!c.vt) { c.why = "no clip matrix class"; return c; }
    c.f.clipAt = (decltype(c.f.clipAt))checkSlot(w.exe, c.vt, 7, SLOT7, log, "clipAt"); c.f.create = (decltype(c.f.create))checkSlot(w.exe, c.vt, 11, SLOT11, log, "create");
    c.f.listOf = (decltype(c.f.listOf))findCode(w.exe, LISTOF, quit, log, "listOf"); const U add = findCode(w.exe, ADD, quit, log, "add"); c.f.add = (decltype(c.f.add))add;
    if (add) c.f.release = (decltype(c.f.release))callAt(add, (0x1ac7768 - 0x1ac766c) / 4);
    if (const U mod = findCode(w.exe, MODIFY, quit, log, "modify")) c.f.modify = (decltype(c.f.modify))mod;
    c.f.remove = (decltype(c.f.remove))checkSlot(w.exe, c.vt, 12, SLOT12, log, "delete");
    if (const U l = checkSlot(w.exe, c.vt, 16, SLOT16, log, "launch")) {
        c.f.launch = (decltype(c.f.launch))l; const U task = l + 0xbc + mt::rd(l + 0x1a4), go = same(w.exe, task, TASK, log, "task") ? callAt(task, 7) : 0, mark = go && same(w.exe, go, LAUNCH, log, "start") ? callAt(go, 6) : 0;   // 0x1027040 + 8 + the constant at 0x1027130
        if (mark && same(w.exe, mark, MARK, log, "mark")) { c.f.lock = (decltype(c.f.lock))callAt(l, 37); c.f.push = (decltype(c.f.push))callAt(l, 51); c.f.unlock = (decltype(c.f.unlock))callAt(l, 59); if (c.f.lock && c.f.push && c.f.unlock) c.f.mark = (decltype(c.f.mark))mark; }
    }
    c.f.lenBars = lengthAt(w.exe, quit); log(" sequence length at +0x%lx", (unsigned long)c.f.lenBars);
    c.f.ok = c.f.clipAt && c.f.create && c.f.listOf && c.f.add && c.f.release; if (!c.f.ok) { c.why = "other code in this MPC"; return c; }
    std::vector<U> at; mt::sweep(tl::maps(), quit, [&](U a, U v) { if (v == c.vt && at.size() < 64) at.push_back(~a); }); int good = 0;
    for (U x : at) { const U l = ~x; const bool k = lanesOk(c, l); const U t = mt::rd(l + C_TRACKS); log(" clip matrix: %d columns, %d rows, %d tracks, %s", (int)mt::rd(l + C_COLS), (int)mt::rd(l + C_ROWS), t ? (int)((mt::rd(t + 8) - mt::rd(t + 4)) / 4) : -1, k ? "usable" : "not usable"); if (k) { ++good; c.lanes.push_back(l); } }
c.why = good ? "found" : "no clip matrix"; c.f.ok = good > 0; return c;
}
inline int column(U lanes, U track) { const U t = mt::rd(lanes + C_TRACKS), a = mt::rd(t + 4); const int n = std::min((int)((mt::rd(t + 8) - a) / sizeof(U)), (int)mt::rd(lanes + C_COLS)); for (int i = 0; i < n; ++i) if (mt::rd(a + (U)i * sizeof(U)) == track) return i; return -1; }
/* the clip matrix that shows this track; "" = found */
inline std::string choose(const Clips &c, U track, U &lanes, int &col)
{
    if (!c.f.ok) return c.why; int n = 0; lanes = 0; col = -1;
    for (U l : c.lanes) { if (!lanesOk(c, l)) continue; ++n; const int k = column(l, track); if (k < 0) continue; if (!lanes) { lanes = l; col = k; } else if (mt::rd(l + C_PROJECT) != mt::rd(lanes + C_PROJECT) || mt::rd(l + C_CLIPS) != mt::rd(lanes + C_CLIPS) || mt::rd(l + C_CMDS) != mt::rd(lanes + C_CMDS)) return "Two projects, SCAN"; }
    return lanes ? "" : n ? "Track not in the matrix" : "Clip matrix gone, SCAN";
}
/* ---- many events at once ---- (0x1ac7a64: a set to take away, a set to add, a set of changed pairs) */
/* the MPC keeps events in a multiset (tree at list + 0x30), sorted by time, kind, then note number or pad (0x117e6dc) */
struct Less { bool operator()(const Event &a, const Event &b) const { if (a.at != b.at) return a.at < b.at; const int x = a.type & 255, y = b.type & 255; if (x != y) return x < y; return x == 3 ? a.note < b.note : a.a.inst < b.a.inst; } };
typedef std::multiset<Event, Less> Events;
/* a juce::String whose text is never freed (the MPC neither counts nor frees one with this mark) */
struct Text { struct { int32_t mark = 0x3fffffff; uint32_t size = 0; char s[40] = ""; } h; const char *p = h.s; explicit Text(const char *t) { snprintf(h.s, sizeof h.s, "%s", t); h.size = sizeof h.s; } };
/* v2.11.1: such a set for the MPC, made by hand. The MPC is built with GNU's C++ library, we are not (the SDK's compiler brings LLVM's, whose multiset
 * is 12 bytes and laid out otherwise): 2.11.0 passed its own sets and crashed the MPC. So NO std:: type may ever go into or out of the MPC.
 * A red-black tree as GNU's: a header {colour, root, first, last}, the count, nodes with the event behind their links. The MPC copies it. */
struct Tree {
    struct Node { uint32_t colour, up, left, right; Event e; }; struct { uint32_t compare, colour, root, first, last, count; } h = {};
    explicit Tree(const Events &ev) : n(ev.size())
    {
        h.first = h.last = head(); size_t k = 0; for (const Event &e : ev) { memset(&n[k], 0, sizeof(Node)); n[k++].e = e; } if (n.empty()) return; int full = 0; while (((size_t)2 << full) - 1 <= n.size()) ++full;   // the levels that are full are black, what hangs below is red
        h.count = (uint32_t)n.size(); h.root = part(0, n.size(), head(), 0, full); h.first = at(0); h.last = at(n.size() - 1);
    }
    Tree(const Tree &) = delete; Tree &operator=(const Tree &) = delete;
private:
    std::vector<Node> n; uint32_t head() const { return (uint32_t)(uintptr_t)&h.colour; } uint32_t at(size_t k) const { return (uint32_t)(uintptr_t)&n[k]; }
    uint32_t part(size_t a, size_t b, uint32_t up, int depth, int full) { if (a >= b) return 0; const size_t m = (a + b) / 2; Node &x = n[m]; x.up = up; x.colour = depth < full; x.left = part(a, m, at(m), depth + 1, full); x.right = part(m + 1, b, at(m), depth + 1, full); return at(m); }
};
static_assert(sizeof(Tree::Node) == 72 && offsetof(Tree::Node, e) == 16, "Tree");
/* what is in a list now. false: it does not look like one. Kinds 0..3 only (audio events hold pointers) */
inline bool readList(U list, Events &out)
{
    const U h = list + 0x34, n = mt::rd(h + 16), root = mt::rd(h + 4); out.clear(); if (n > 200000) return false; if (!n) return !root && mt::rd(h + 8) == h && mt::rd(h + 12) == h;
    struct Node { uint32_t colour, up, left, right; Event e; }; static_assert(sizeof(Node) == 72, "Node"); if (sizeof(U) != 4) return false;
    std::vector<Node> st; U seen = 0; Node x; U at = root; int64_t was = INT64_MIN;
    while (at || !st.empty()) { while (at) { if ((at & 3) || st.size() > 64 || !tl::safeRead((void *)at, &x, sizeof x)) return false; st.push_back(x); at = x.left; } x = st.back(); st.pop_back(); if (++seen > n || x.e.at < was) return false; was = x.e.at; if ((x.e.type & 255) < 4) out.insert(x.e); at = x.right; }
    return seen == n;
}
inline U currentSequence(const Clips &c, U lanes) { const U q = mt::rd(mt::rd(lanes + C_PROJECT) + P_SEQ); return q && mt::className(c.exe, mt::typeOf(c.exe, q)) == "8Sequence" ? q : 0; }
inline int sequenceBars(const Clips &c, U lanes) { const U q = currentSequence(c, lanes); int n = 0; return q && c.f.lenBars && tl::safeRead((void *)(q + c.f.lenBars), &n, 4) && n > 0 && n < 10000 ? n : 0; }
inline U arrangementOf(const Clips &c, U lanes, U track) { const U q = currentSequence(c, lanes); if (!q) return 0; const Coords at = {track, q, 1, {}}; return c.f.listOf(mt::rd(lanes + C_CLIPS), &at); }
/* UI thread, no lock of ours held */
inline bool change(const Fns &f, U cmds, U list, const Events &take, const Events &add, const char *name)
{
    if (!f.modify) { if (!take.empty()) return false; for (const Event &e : add) { Ptr q; f.add(&q, cmds, list, &e); drop(f, q); } return true; }
    static Text *t = nullptr, *none = nullptr; if (!t) { t = new Text(name); none = new Text(""); } const Tree a(take), b(add), pairs{Events()}; Ptr q; f.modify(&q, cmds, list, &a.h, &b.h, &pairs.h, &t->p, &none->p, 0, 0); const bool done = q.p != 0; drop(f, q); return done || (take.empty() && add.empty());
}
/* ---- playing it ---- (v2.12.0) */
/* The MPC's launch is a task for its audio thread: tell the clip scheduler which row the track plays next (mark), then start the MPC if it is stopped.
 * To arm a clip while stopped only the first half is wanted; the MPC does the same with row 0 (0x1026730: a track back to its arrangement). */
inline decltype(Fns::mark) &theMark() { static decltype(Fns::mark) m = nullptr; return m; }
inline U scheduler(U lanes) { const U q = mt::rd(lanes + 0x1a8); return q ? mt::rd(q + 0x3f4) : 0; }
inline void armRun(U *st) { if (const U s = scheduler(st[1])) theMark()(s, st[2], (int)st[3]); __atomic_fetch_sub((U *)(st[0] + 4), 1, __ATOMIC_SEQ_CST); }
inline int armManage(int op, U *from, U *to) { if (op == 0) for (int i = 0; i < 4; ++i) to[i] = from[i]; return op == 2; }
inline bool arm(const Fns &f, U lanes, U track, int row)   // UI thread
{
    if (!f.mark) return false; const U me = lanes + 0x154, owner = mt::rd(me); if (!owner || !scheduler(lanes)) return false; theMark() = f.mark; Task t; memset(&t, 0, sizeof t); t.run = armRun; t.manage = armManage; t.st[0] = me; t.st[1] = lanes; t.st[2] = track; t.st[3] = (U)row;
    __atomic_fetch_add((U *)(me + 4), 1, __ATOMIC_SEQ_CST); f.lock(owner + 0x128); const bool ok = f.push(owner + 0x100, &t, me & ~(U)3); t.manage(1, t.st, nullptr); f.unlock(owner + 0x128); if (!ok) __atomic_fetch_sub((U *)(me + 4), 1, __ATOMIC_SEQ_CST); return ok;
}
/* the row a track plays now (0 the arrangement): the scheduler sets it when a launched clip really begins. row() is safe on the audio thread */
struct Watch { U node = 0, track = 0; int row() const { uint32_t b[0x8c / 4]; return node && tl::safeRead((void *)node, b, sizeof b) && b[0x88 / 4] == track ? (int)b[0x58 / 4] : -1; } };
inline Watch watch(const Fns &f, U lanes, U track)
{ Watch w; const U s = f.mark ? scheduler(lanes) : 0; if (s) for (U off : {0xa0, 0xac}) { const U head = s + off; U n = mt::rd(head); for (int i = 0; i < 1024 && n && n != head; ++i, n = mt::rd(n)) if (mt::rd(n + 0x88) == track) { w.node = n; w.track = track; return w; } } return w; }
/* a new clip on the track's first empty slot; a clip with nothing in it counts as empty (v2.12.0) and is made anew, so its length is right. "" = done */
inline std::string newClip(const Clips &c, U lanes, int col, U track, int64_t len, const Events &ev, int &row, Log log)
{
    const Fns &f = c.f; const U clips = mt::rd(lanes + C_CLIPS); const int rows = (int)std::min(mt::rd(lanes + C_ROWS), mt::rd(clips + S_ROWS));
    for (row = 1; row < rows; ++row) { Ptr p; f.clipAt(&p, lanes, col, row); bool free_ = !p.p; if (!free_ && f.remove) { const Coords at = {track, (U)row, 0, {}}; const U l = f.listOf(clips, &at); if (l && !mt::rd(l + 0x44) && !mt::rd(l + 0x38)) { drop(f, p); log(" the clip in row %d is empty: it is made anew", row); const int no = f.remove(lanes, col, row); f.clipAt(&p, lanes, col, row); free_ = !p.p; if (!free_) log(" it stays (%d)", no); } } drop(f, p); if (free_) break; } if (row >= rows) return "No empty clip slot";
    log(" making a clip in column %d row %d", col, row); f.create(lanes, col, row, len); Ptr p; f.clipAt(&p, lanes, col, row); if (!p.p) { drop(f, p); return "Clip was not made"; }
    const Coords at = {track, (U)row, 0, {}}; const U list = f.listOf(clips, &at); log(" made; handing over %d events", (int)ev.size()); const bool ok = list && change(f, mt::rd(lanes + C_CMDS), list, Events(), ev, "Print StepRunner-8"); log("[steprunner8] print: clip in column %d row %d, %d events, %s", col, row, (int)ev.size(), ok ? "done" : "NOT added"); drop(f, p); return ok ? "" : "Clip stayed empty";
}
}
