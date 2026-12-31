// v2.11.0 PRINT: the printed pattern against what the sequencer plays, block by block.
#include "../src/steprunner8.cpp"
#include <random>
static int bad = 0, n_ok = 0; static void ok(bool b, const char *s) { if (b) n_ok++; else { printf("FAIL %s\n", s); bad++; } }
struct Hit { int64_t at, len; int note, vel, ti; bool operator<(const Hit &o) const { return std::tie(at, ti, note, vel, len) < std::tie(o.at, o.ti, o.note, o.vel, o.len); } };
static void live(Seq s, int64_t ticks, std::vector<Hit> &h, std::vector<PrPoint> &p) {   // one tick at a time, from step 1, as run_transport does it
    s.start(0); s.nout = 0; int open[NTRACKS]; std::fill(open, open + 8, -1); auto take = [&](int64_t at) { for (int k = 0; k < s.nout; k++) { const Event &m = s.out[k]; const int t = m.trk - 1, st = m.status & 0xF0; if (st == 0x80) { if (open[t] >= 0) h[(size_t)open[t]].len = std::max<int64_t>(1, at - h[(size_t)open[t]].at); open[t] = -1; } else if (st == 0x90) { open[t] = (int)h.size(); h.push_back({at, 0, m.d1, m.d2, t}); } else if (m.lane) p.push_back({at, ((m.lane & 127) - 1) / NCC, ((m.lane & 127) - 1) % NCC, (m.lane & 128) != 0, m.d2}); else p.push_back({at, t, NCC, true, m.d2}); } s.nout = 0; };
    for (int64_t at = 0; at < ticks; at++) { s.process((at - .5) / 960., (at + .5) / 960.); take(at); }
    for (int i = 0; i < 8; i++) if (open[i] >= 0) h[(size_t)open[i]].len = std::max<int64_t>(1, ticks - h[(size_t)open[i]].at);
}
int main() {
    std::mt19937 g(11); auto r = [&](int n) { return (int)(g() % (unsigned)n); }; int hits = 0, pts = 0, off = 0, wrongLen = 0;
    for (int round = 0; round < 300; round++) {
        Seq s; for (int i = 0; i < 8; i++) { Track &t = s.t[i]; t.num = (uint8_t)(36 + i); t.len = (uint8_t)(1 + r(round % 3 ? 16 : 64)); t.speed = (uint8_t)r(NSPEEDS); t.gate = (uint8_t)(1 + r(12)); t.dir = (uint8_t)r(4); t.mute = r(6) == 0; t.ccb[0] = 40;
            for (int k = 0; k < 64; k++) { Step &x = t.st[k]; x.on = r(3) == 0; x.cond = r(4) ? 0 : (uint8_t)r(NCOND); x.vel = r(3) ? 0 : (uint8_t)(1 + r(127)); x.len = r(5) ? 0 : (uint8_t)(1 + r(30)); x.ratch = r(8) ? 0 : (uint8_t)r(RATCH_MAX); x.micro = round % 2 && r(4) == 0 ? (int8_t)(r(2 * MICRO_MAX) - MICRO_MAX) : 0; if (r(5) == 0) x.cc[r(NCC)] = (uint8_t)(1 + r(128)); if (r(6) == 0) x.pan = (uint8_t)(1 + r(128)); } s.link_v[i][1] = 65; s.ext_pan[i] = 64; }
        s.shuffle = (uint8_t)(round % 4 ? 0 : r(20)); const int bars = 1 + r(5); const int64_t ticks = bars * 3840; Seq c = s; pr_plain(c, 0); std::vector<PrNote> n; std::vector<PrPoint> q, lq; std::vector<Hit> a, b; pr_render(c, ticks, n, q); Seq d = s; pr_plain(d, 0); live(d, ticks, b, lq);
        for (auto &x : n) a.push_back({x.at, x.len, x.note, x.vel, x.ti}); std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end());
        const bool micro = round % 2; if (micro) continue;   // early steps at the end belong to the next round: compared below
        hits += (int)b.size(); pts += (int)lq.size(); if (a.size() != b.size()) { off++; continue; } for (size_t k = 0; k < a.size(); k++) { if (std::llabs(a[k].at - b[k].at) > 1 || a[k].note != b[k].note || a[k].vel != b[k].vel) { off++; break; } wrongLen += std::llabs(a[k].len - b[k].len) > 2; } off += q.size() != lq.size();
    }
    printf("     150 patterns, %d notes, %d changes of values: %d patterns differ, %d lengths\n", hits, pts, off, wrongLen); ok(hits > 5000 && !off && !wrongLen, "what is printed is what is played");
    { Seq s; Track &t = s.t[0]; t.len = 16; t.st[0].on = 1; t.st[0].micro = -6; t.st[8].on = 1; for (int i = 1; i < 8; i++) s.t[i].mute = 1; pr_plain(s, 0); std::vector<PrNote> n; std::vector<PrPoint> q; pr_render(s, 3840, n, q); ok(n.size() == 2 && n[0].at == 0 && n[1].at == 1920, "step 1 a little early: once, at the start"); }
    { Seq s; for (int i = 0; i < 8; i++) { s.t[i].len = 16; s.t[i].st[0].on = i == 0; } ok(pr_bars(s, 3840, 16) == 1, "16 steps: a bar"); s.t[1].st[0].on = 1; s.t[1].len = 12; ok(pr_bars(s, 3840, 16) == 3, "16 against 12: three"); s.t[0].st[0].cond = 0; for (int c = 0; c < NCOND; c++) { int a, b; if (seqcore::cond_ab(c, &a, &b) && b == 4) { s.t[0].st[0].cond = (uint8_t)c; break; } } ok(pr_bars(s, 3840, 16) == 12, "and one of four: twelve"); s.t[2].st[0].on = 1; s.t[2].len = 7; ok(pr_bars(s, 3840, 16) == 17, "with 7 steps too: more than 16"); s.t[2].mute = 1; ok(pr_bars(s, 3840, 16) == 12, "a muted track does not count"); ok(pr_bars(s, 2880, 16) == 16 || pr_bars(s, 2880, 16) == 17, "three quarters"); for (auto &t : s.t) t.mute = 1; ok(!pr_bars(s, 3840, 16), "nothing plays: nothing"); pr_plain(s, 1); ok(pr_bars(s, 3840, 16) == 4, "muted by a print: played all the same"); }
    { mc::Events there, ev; there.insert(mc::noteEvent(0, 36, 1, 10)); there.insert(mc::noteEvent(3840, 36, 1, 10)); there.insert(mc::autoEvent(5, 36, 517, .5f)); there.insert(mc::autoEvent(5, 36, 518, .5f)); ev.insert(mc::autoEvent(0, 36, 517, .2f)); int n; const auto t = pr_there(there, ev, 3840, n); ok(n == 1 && t.size() == 2, "replaced: the notes in those bars and the same parameter, nothing else"); }
    printf("PRINT: %d checks passed, %d failed\n", n_ok, bad); return bad;
}
