/* print.hpp (v2.11.0): PRINT on PATTERN EDIT: the pattern as a clip, or into the arrangement, of the track the notes go to. Included by
 * steprunner8.cpp after links.hpp.
 *   What: a copy of the sequencer plays from step 1 with nobody listening; its notes and locks become the MPC's own events (mpc_clip.h).
 *   Decided by the owner: a clip goes to the first empty slot and is as long as it takes until all tracks line up again, 16 bars at most; the
 *   arrangement gets the bars of the active sequence. An empty clip counts as an empty slot. While the MPC plays, the new clip is launched, and
 *   our tracks are muted at the moment it begins; while stopped it is armed: it plays with the next PLAY (v2.12.0). A warning if that is too short for the pattern, one if there are notes already (they can be
 *   replaced). Locks on other tracks than the target are left out, and counted. Then our tracks are muted.
 *   Who: buttons only ask (pr_press); the work is done when the MPC asks for a value text on its UI thread (pr_ui), with no lock held while the
 *   MPC is called: it calls back at once. Finding the MPC's functions takes a second or two, on a thread of its own, at the first PRINT only. */
enum { PR_TICKS = mc::PPQ, PR_CLIP_BARS = 16, PR_MANY = 64 };
static mc::Clips pr_clips; static std::mutex pr_find_lock; static std::atomic<int> pr_state{0};   /* 0 not looked for, 1 looking, 2 done; for every StepRunner-8 in the process */
static void pr_log(const char *f, ...) { char b[400]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof b, f, a); va_end(a); LOG("%s%s\n", b[0] == '[' ? "" : "[steprunner8] print:", b); }

/* ---- the pattern as events ---- */
struct PrPoint { int64_t at; int ti, j; bool lock; int v7; };          /* j: a CC lane, NCC = pan */
struct PrNote { int64_t at, len; int note, vel, ti; };
static int64_t pr_lcm(int64_t a, int64_t b) { int64_t x = a, y = b; while (y) { const int64_t r = x % y; x = y; y = r; } return a / x * b; }
/* in how many bars all tracks that play are back at the start together, their A:B conditions too. most + 1: longer than `most` */
static int pr_bars(const Seq &s, int64_t bar, int most) {
    int64_t all = bar; bool any = false;
    for (int i = 0; i < NTRACKS; i++) {
        const Track &tr = s.t[i]; if (tr.mute) continue; int64_t c = 1; bool on = false;
        for (int k = 0; k < Seq::eff_len(tr); k++) { const Step &st = tr.st[k]; if (!st.on) continue; on = true; int a, b; if (seqcore::cond_ab(st.cond, &a, &b)) c = pr_lcm(c, b); else if (st.cond == seqcore::C_1ST || st.cond == seqcore::C_N1ST) c = pr_lcm(c, 2); }
        if (!on) continue; any = true; all = pr_lcm(all, std::llround(Seq::step_dur(tr) * PR_TICKS) * Seq::round_len(tr) * c); if (all > bar * most) return most + 1;
    }
    return any ? (int)(all / bar) : 0;
}
/* the PERFORM pads are not printed (they are played by hand); PERFORM ALL's offsets are */
static void pr_plain(Seq &s, unsigned unmute) {
    s.set_loop(0); s.no_locks = s.rnd_step = s.reverse = s.roll = s.scatter = s.humanize = s.build = s.echo = s.fade = s.ghost = s.poly = s.downbeat = s.alt_bar = s.auto_fill = s.stop_cc = s.fill = false; s.warp = 1.0;
    for (int i = 0; i < NTRACKS; i++) { if (unmute >> i & 1) s.t[i].mute = 0; s.rec_skip[i] = -1; s.t[i].rt_left = 0; s.t[i].sounding = false; s.pan_dirty[i] = false; for (int j = 0; j < NCC; j++) s.cc_dirty[i][j] = false; }
}
static void pr_render(Seq &s, int64_t ticks, std::vector<PrNote> &notes, std::vector<PrPoint> &points) {
    const double end = (double)ticks / PR_TICKS; s.playing = false; s.nout = 0; s.start(0.0); s.nout = 0; int open[NTRACKS]; std::fill(open, open + NTRACKS, -1); bool over[NTRACKS] = {}; double was = 0.0;
    for (int guard = 0; guard < 400000; guard++) {
        double t = 1e300;
        for (int i = 0; i < NTRACKS; i++) {
            Track &tr = s.t[i]; if (!over[i] && s.step_time(tr, tr.next_k) >= end - 1e-9) { over[i] = true; tr.next_k = (int64_t)1 << 40; }   /* a step belongs to the round it is in, also when it is played a little early */
            if (tr.rt_left > 0 && tr.rt_at >= end - 1e-9) tr.rt_left = 0;
            if (!over[i]) t = std::min(t, s.fire_time(i, tr.next_k)); if (tr.rt_left > 0 && !tr.mute) t = std::min(t, tr.rt_at); if (tr.sounding) t = std::min(t, tr.off_at);
        }
        if (t >= end - 1e-9) break;
        t = std::max(t, 0.0); const int64_t at = std::min<int64_t>(std::llround(t * PR_TICKS), ticks - 1); s.nout = 0; s.process(was, t + 1e-7); was = t;
        for (int k = 0; k < s.nout; k++) {
            const Event &m = s.out[k]; const int ti = m.trk - 1, st = m.status & 0xF0; if (ti < 0 || ti >= NTRACKS) continue;
            if (st == 0x80 || (st == 0x90 && !m.d2)) { if (open[ti] >= 0) notes[(size_t)open[ti]].len = std::max<int64_t>(1, at - notes[(size_t)open[ti]].at); open[ti] = -1; }
            else if (st == 0x90) { open[ti] = (int)notes.size(); notes.push_back({at, 0, m.d1 & 127, m.d2 & 127, ti}); }
            else if (st == 0xB0 && m.lane) { const int x = (m.lane & 0x7F) - 1; points.push_back({at, x / NCC, x % NCC, (m.lane & 0x80) != 0, m.d2}); }
            else if (st == 0xB0 && m.d1 == PAN_CC[ti]) points.push_back({at, ti, NCC, true, m.d2});
        }
    }
    for (int i = 0; i < NTRACKS; i++) if (open[i] >= 0) notes[(size_t)open[i]].len = std::max<int64_t>(1, ticks - notes[(size_t)open[i]].at);
    s.nout = 0;
}
/* what a print is made of, copied under the lock */
struct PrSource { Seq seq; const mq::Mpc *trk = nullptr; std::string name; struct Par { bool here = false; int inst = 0, id = 0; float base = 0; bool on = false; } par[NTRACKS][NCC + 1]; int notes[128]; bool map = false; int64_t bar = 3840; };
static bool pr_take(Plugin *w, PrSource &p) {   /* under the lock */
    const LinkState &L = w->lk; const int k = L.out >= 0 ? L.ref[(size_t)L.out].tgt : -1; if (k < 0 || k >= (int)L.tg.size() || !L.tg[(size_t)k].trk) return false;
    const tl::Target &t = L.tg[(size_t)k]; p.trk = t.trk; p.name = t.name; p.seq = w->seq; p.bar = w->bar_ticks; pr_plain(p.seq, w->pr.mask);
    for (int i = 0; i < NTRACKS; i++) for (int j = 0; j <= NCC; j++) {
        PrSource::Par &a = p.par[i][j]; int param = 0, key = -1; const tl::Target *g = j == NCC ? pan_to(w, i, param, key) : lk_target(w, i, j); if (j < NCC) param = L.ln[i][j].param;
        a.on = j == NCC ? g != nullptr : lk_on(w, i, j); if (!g || !g->trk || g->trk->t.obj != t.trk->t.obj) continue;   /* another track, or not there */
        a.here = true; a.base = j == NCC ? L.pan[i] : L.ln[i][j].base; if (g->mpc) { a.inst = param / mq::K - 1; a.id = param % mq::K; } else { a.inst = mt::ThePlugin; a.id = mt::PluginParam + param; }
    }
    return true;
}
/* the MPC's events; left: links that would have moved something on another track */
static mc::Events pr_events(PrSource &p, int64_t ticks, int &left) {
    p.map = p.trk->noteMap >= 0 && tl::safeRead((void *)(p.trk->t.prog + (mt::U)p.trk->noteMap), p.notes, sizeof p.notes); std::vector<PrNote> n; std::vector<PrPoint> q; pr_render(p.seq, ticks, n, q); mc::Events ev;
    std::map<std::pair<int64_t, int>, PrNote> best; for (const PrNote &x : n) { auto r = best.insert({{x.at, x.note}, x}); if (!r.second && x.vel > r.first->second.vel) r.first->second = x; }   /* two tracks, one note, one moment: the louder one */
    for (auto &x : best) ev.insert(mc::noteEvent(x.second.at, x.second.note, (float)x.second.vel / 127.0f, x.second.len));
    std::map<std::pair<int, int>, std::map<int64_t, float>> par; std::map<std::pair<int, int>, float> rest; std::set<int> gone;
    for (const PrPoint &x : q) {
        const PrSource::Par &a = p.par[x.ti][x.j]; const int c = a.here ? mc::context(a.inst, a.id, p.map ? p.notes : nullptr) : -1; if (c < 0 || mc::unscaled(a.id)) { if (a.on) gone.insert(x.ti * 16 + x.j); continue; }
        const int b7 = (int)std::lround(a.base * 127.0f); par[{c, a.id}][x.at] = (x.j == NCC ? x.v7 == b7 : !x.lock && x.v7 == b7) ? a.base : (float)x.v7 / 127.0f; rest[{c, a.id}] = a.base;   /* the target's own value exactly, as while playing */
    }
    for (auto &x : par) { if (!x.second.count(0)) x.second[0] = rest[x.first]; float was = -1; for (auto &y : x.second) if (y.second != was) { ev.insert(mc::autoEvent(y.first, x.first.first, x.first.second, y.second)); was = y.second; } }   /* a value at the start: a clip comes round with the last lock still on */
    left = (int)gone.size(); return ev;
}
/* of what is there: all that a print over the same bars takes the place of. The notes, what belongs to each note (types 1, ids 0x84 / 0x85), the parameters printed */
static mc::Events pr_there(const mc::Events &there, const mc::Events &ev, int64_t ticks, int &notes) {
    std::set<std::pair<int, int>> par; for (const mc::Event &e : ev) if ((e.type & 255) == 2) par.insert({e.a.inst, e.a.param}); mc::Events out; notes = 0;
    for (const mc::Event &e : there) { if (e.at >= ticks) break; const int k = e.type & 255; if (k == 3) { notes++; out.insert(e); } else if ((k == 1 && (e.a.param == 0x84 || e.a.param == 0x85)) || (k == 2 && par.count({e.a.inst, e.a.param}))) out.insert(e); }
    return out;
}

/* ---- the panel ---- */
static void pr_say(Plugin *w, const char *f, ...) { va_list a; va_start(a, f); std::vsnprintf(w->pr.line[3], sizeof w->pr.line[3], f, a); va_end(a); w->src_gen++; }   /* under the lock; 23 characters are shown */
static void pr_show(Plugin *w, int view) { w->pr.view = view; w->src_gen++; }
static void pr_close(Plugin *w) { if (w->pr.view) { w->pr.view = PV_HIDDEN; w->pr.ask = PA_NONE; w->src_gen++; } }
static void *pr_find(void *) {
    static std::atomic<bool> never{false}; mt::World x; x.exe = mt::exe(); if (x.exe.ok) x.trackVt = mt::findVtable(x.exe, "5Track", never); const int64_t t0 = mq::ms(); mc::Clips c;
#ifdef STEPRUNNER_TEST
    if (auto f = (void (*)(uint32_t *))dlsym(RTLD_DEFAULT, "mockClips")) { uint32_t m[14]; f(m); c.exe = x.exe; c.trackVt = x.trackVt; c.vt = mt::rd(m[0]); c.lanes = {(mt::U)m[0]}; c.why = "found";   /* plain numbers: the mock may be built with another library */
        c.f.clipAt = (decltype(c.f.clipAt))(uintptr_t)m[1]; c.f.create = (decltype(c.f.create))(uintptr_t)m[2]; c.f.listOf = (decltype(c.f.listOf))(uintptr_t)m[3]; c.f.add = (decltype(c.f.add))(uintptr_t)m[4]; c.f.release = (decltype(c.f.release))(uintptr_t)m[5]; c.f.modify = (decltype(c.f.modify))(uintptr_t)m[6]; c.f.lenBars = m[7]; c.f.ok = true;
        c.f.remove = (decltype(c.f.remove))(uintptr_t)m[8]; c.f.launch = (decltype(c.f.launch))(uintptr_t)m[9]; c.f.mark = (decltype(c.f.mark))(uintptr_t)m[10]; c.f.lock = (decltype(c.f.lock))(uintptr_t)m[11]; c.f.unlock = (decltype(c.f.unlock))(uintptr_t)m[12]; c.f.push = (decltype(c.f.push))(uintptr_t)m[13]; } else
#endif
    c = mc::find(x, never, pr_log);
    LOG("[steprunner8] print: %s, %d ms\n", c.why.c_str(), (int)(mq::ms() - t0)); { std::lock_guard<std::mutex> g(pr_find_lock); pr_clips = c; } pr_state = 2; return nullptr;
}
static void pr_look() { int z = 0; if (!pr_state.compare_exchange_strong(z, 1)) return; pthread_t th; if (tl::spawn(&th, pr_find, nullptr, 0, true)) pr_state = 0; }
static void pr_press(Plugin *w, int i) {   /* a button, under the lock */
    PrintState &P = w->pr; if (P.ask == PA_PRINT && P.view == PV_BUSY) return;
    if (i == P_PRINT) { P.line[0][0] = P.line[1][0] = P.line[2][0] = P.line[3][0] = 0; P.ok_long = P.ok_notes = false; pr_show(w, PV_CHOOSE); P.ask = PA_OPEN; }
    else if (!P.view) return;
    else if (i == P_PR_NO) { if (P.view == PV_CHOOSE) pr_close(w); else { P.ask = PA_NONE; pr_say(w, " "); pr_show(w, PV_CHOOSE); } }
    else if ((i == P_PR_CLIP || i == P_PR_ARR) && P.view == PV_CHOOSE) { P.arr = i == P_PR_ARR; P.ok_long = P.ok_notes = false; P.ask = PA_PRINT; pr_say(w, "Printing..."); }
    else if (i == P_PR_YES && (P.view == PV_LONG || P.view == PV_LONGCLIP)) { P.ok_long = true; P.ask = PA_PRINT; pr_say(w, "Printing..."); }
    else if (i == P_PR_YES && P.view == PV_NOTES) { P.ok_notes = true; P.ask = PA_PRINT; pr_say(w, "Printing..."); }
    P.ask_at = mq::ms(); w->src_gen++;
}
static void pr_mute(Plugin *w) { for (int i = 0; i < NTRACKS; i++) if (!w->seq.t[i].mute) { w->seq.t[i].mute = 1; w->seq.note_off(w->seq.t[i]); w->pr.mask |= 1u << i; } w->inv_mute = false; w->pr.told = true; }
static void pr_done(Plugin *w, const char *how) {   /* under the lock: "Clip 12 armed, 16 bars" */
    const PrintState &P = w->pr; if (P.left) pr_say(w, "Clip %d %s, %d left", P.row, how, P.left); else pr_say(w, "Clip %d %s, %d bar%s", P.row, how, P.bars, P.bars == 1 ? "" : "s");
}
static std::string pr_run(Plugin *w, bool arr, bool ok_long, bool ok_notes, int &view) {   /* on the UI thread, no lock. "" + view: a question. Else what happened */
    auto p = std::make_unique<PrSource>(); { std::lock_guard<std::mutex> g(w->lock); if (!pr_take(w, *p)) return "Choose a target: SETUP"; } mc::Clips c; { std::lock_guard<std::mutex> g(pr_find_lock); c = pr_clips; }
    if (!mq::alive(p->trk)) return "Target is gone, SCAN"; const mt::U track = p->trk->t.obj; mt::U lanes; int col; { const std::string no = mc::choose(c, track, lanes, col); if (!no.empty()) { if (no == "Clip matrix gone, SCAN" && c.f.ok) { pr_state = 0; pr_look(); return "Once more, please"; } return no; } }
    const int most = arr ? 9999 : (int)PR_CLIP_BARS, bars = pr_bars(p->seq, p->bar, most); if (!bars) return "Nothing to print"; const int seq = mc::sequenceBars(c, lanes), len = arr ? seq : std::min(bars, most);
    if (arr && !seq) return "No sequence length"; if (bars > (arr ? seq : most) && !ok_long) { view = arr ? PV_LONG : PV_LONGCLIP; return ""; }
    const int64_t ticks = len * p->bar; int left = 0; const mc::Events ev = pr_events(*p, ticks, left); if (ev.empty()) return "Nothing to print"; char b[64]; mt::U cmds = mt::rd(lanes + mc::C_CMDS);
    LOG("[steprunner8] print: '%s' as %s, pattern %d%s bars, %d bars of %d ticks, %d events, %d links left out\n", p->name.c_str(), arr ? "arrangement" : "clip", std::min(bars, most), bars > most ? "+" : "", len, (int)p->bar, (int)ev.size(), left);
    if (!arr) { int row = 0; const std::string no = mc::newClip(c, lanes, col, track, ticks, ev, row, pr_log); if (!no.empty()) return no;
        const bool plays = w->was_playing || w->counting; const mc::Watch see = mc::watch(c.f, lanes, track); bool wait = false, armed = false;
        if (plays && c.f.launch) { c.f.launch(lanes, col, row); wait = see.node != 0; } else if (!plays) armed = mc::arm(c.f, lanes, track, row);
        LOG("[steprunner8] print: the MPC %s, clip %s\n", plays ? "plays" : "is stopped", wait ? "launched, we go on until it begins" : armed ? "armed" : plays && c.f.launch ? "launched" : "not launched");
        view = PV_CHOOSE; std::lock_guard<std::mutex> g(w->lock); PrintState &P = w->pr; P.row = row; P.bars = len; P.left = left; P.see = wait ? see : mc::Watch(); P.see_at = mq::ms(); if (!wait) pr_mute(w); pr_done(w, wait ? "cued" : armed ? "armed" : plays && c.f.launch ? "launched" : "made"); return "\1"; }
    else {
        const mt::U list = mc::arrangementOf(c, lanes, track); mc::Events there; if (!list) return "Track not in sequence"; if (!mc::readList(list, there)) return "Cannot read the track"; int notes = 0; const mc::Events take = pr_there(there, ev, ticks, notes);
        if (!take.empty() && !ok_notes) { std::lock_guard<std::mutex> g(w->lock); w->pr.found = notes; view = PV_NOTES; return ""; }
        pr_log(" taking away %d, handing over %d events", (int)take.size(), (int)ev.size()); if (!mc::change(c.f, cmds, list, take, ev, "Print StepRunner-8")) return "The MPC did not take it"; LOG("[steprunner8] print: %d events there, %d replaced\n", (int)there.size(), (int)take.size()); std::snprintf(b, sizeof b, "Printed, %d bar%s", len, len == 1 ? "" : "s");
    }
    if (left) std::snprintf(b + std::strlen(b), sizeof b - std::strlen(b), ", %d left", left); view = PV_CHOOSE; { std::lock_guard<std::mutex> g(w->lock); pr_mute(w); } return b;
}
static void pr_ui(Plugin *w) {   /* the MPC asks for a value text */
    PrintState &P = w->pr; if (!P.ask || !on_ui() || P.in.exchange(true)) return; struct Out { std::atomic<bool> &b; ~Out() { b = false; } } out{P.in}; int ask; bool arr, a, b;
    { std::lock_guard<std::mutex> g(w->lock); ask = P.ask; arr = P.arr; a = P.ok_long; b = P.ok_notes; if (ask == PA_OPEN) pr_look(); if (!ask || pr_state != 2) { if (ask && !P.line[3][0]) pr_say(w, "One moment..."); return; } P.ask = PA_NONE; }
    if (ask == PA_OPEN) {   /* what will be printed, and where */
        auto p = std::make_unique<PrSource>(); std::string why; int bars = 0, seq = 0; bool on; { std::lock_guard<std::mutex> g(w->lock); on = pr_take(w, *p); } mc::Clips c; { std::lock_guard<std::mutex> g(pr_find_lock); c = pr_clips; }
        if (on) { mt::U lanes; int col; why = mc::choose(c, p->trk->t.obj, lanes, col); bars = pr_bars(p->seq, p->bar, PR_MANY); if (why.empty()) seq = mc::sequenceBars(c, lanes); } else why = "Choose a target: SETUP";
        std::lock_guard<std::mutex> g(w->lock); std::snprintf(P.line[0], sizeof P.line[0], "%s", on ? p->name.c_str() : "-"); if (bars > PR_MANY) std::snprintf(P.line[1], sizeof P.line[1], "more than %d bars", PR_MANY); else std::snprintf(P.line[1], sizeof P.line[1], bars ? "%d bar%s" : "empty", bars, bars == 1 ? "" : "s");
        if (seq) std::snprintf(P.line[2], sizeof P.line[2], "%d bar%s", seq, seq == 1 ? "" : "s"); else std::snprintf(P.line[2], sizeof P.line[2], "-"); pr_say(w, "%s", why.empty() ? " " : why.c_str()); return;
    }
    int view = PV_CHOOSE; const std::string said = pr_run(w, arr, a, b, view); std::lock_guard<std::mutex> g(w->lock); if (!P.view) return; if (said == "\1") { pr_show(w, view); return; }   /* it has been said */ if (!said.empty()) LOG("[steprunner8] print: %s\n", said.c_str());
    if (view == PV_NOTES) pr_say(w, "%d note%s there now", P.found, P.found == 1 ? "" : "s"); else pr_say(w, "%s", said.empty() ? " " : said.c_str()); pr_show(w, view);
}
static void pr_block(Plugin *w) {
    if (w->pr.see.node) {   /* a launched clip: ours stop at the block it begins in, which has been worked out before the tracks are asked for their sound */
        if (w->pr.see.row() == w->pr.row) { w->pr.see = mc::Watch(); pr_mute(w); pr_done(w, "plays"); LOG("[steprunner8] print: the clip begins\n"); }
        else if (mq::ms() - w->pr.see_at > 60000) { w->pr.see = mc::Watch(); pr_done(w, "waits"); LOG("[steprunner8] print: the clip did not begin within a minute, our tracks stay on\n"); }
    }
    if (w->pr.mask) for (int i = 0; i < NTRACKS; i++) if (!w->seq.t[i].mute) w->pr.mask &= ~(1u << i); if (w->pr.ask && !(w->blocks & 63)) w->src_gen++; }   /* under the lock: until the UI thread has come by */
static bool pr_text(const Plugin *w, int i, char *out, size_t n) { if (i < P_PR_L0 || i >= P_PR_L0 + 4) return false; const char *s = w->pr.line[i - P_PR_L0]; std::snprintf(out, n, "%s", s[0] ? s : " "); return true; }
