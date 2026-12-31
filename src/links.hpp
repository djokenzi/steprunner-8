/* links.hpp - v2.0.0 LINK: a track's CC lane can drive a parameter of another plugin directly instead of sending MIDI CC.
 * Included by steprunner8.cpp after struct Plugin. Everything here is called with w->lock held unless it says otherwise.
 *
 *  - Seq knows a linked lane only by link_v (the target's own value + 1), which stands in for the lane's base value.
 *  - A lock writes the locked value; the next step without one gives back the exact value the target had before.
 *  - While no lock holds it, the target's value is read again and again, so turning its own knob moves the base.
 *  - Lanes of several tracks may share one parameter: it goes back only when the last of them lets go. */
/* v2.1.0: a target is another VST plugin (target_link.h) or one of the MPC's own tracks (mpc_targets.h) */
static bool lk_get(const tl::Target &t, int p, float &v) { return t.mpc ? mq::get(t.mpc, p, v) : tl::get(t, p, v); }
static void lk_set(const tl::Target &t, int p, float v) { if (t.mpc) mq::set(t.mpc, p, v); else tl::set(t, p, v); }
static bool lk_alive(const tl::Target &t) { return t.mpc ? mq::alive(t.mpc) : tl::alive(t); }
static std::string lk_pname(const tl::Target &t, int p) { return t.mpc ? mq::name(*t.mpc, p) : p >= 0 && (size_t)p < t.names.size() ? t.names[(size_t)p] : std::string(); }
static bool lk_drum(const tl::Target &t) { return t.mpc && t.mpc->t.kind == mt::Drum; }
/* v2.20.0: DrumSynth Multi, its eight drums known. Like a drum program: Pan of a track is the pan of the drum it plays (owner, 2026-12-29) */
static bool lk_ds(const tl::Target &t) { return t.mpc && t.mpc->t.kind == mt::Plugin && t.units == mq::DS_DRUMS; }
static int pad_pan(const tl::Target &t, int pad) { return lk_drum(t) ? mq::code(pad, 517) : mq::code(mt::ThePlugin, mt::PluginParam + pad * mq::DS_STEP + mq::DS_PAN); }
static int lk_pad(const Plugin *w, int ti, const tl::Target &t) {   /* the pad of drum program t that track ti plays: from its own list of notes (v2.4.2), else 36.. = A01.. */
    const int num = w->seq.t[ti].num & 127; if (t.mpc && t.mpc->padKnown) return t.mpc->padOf[num];
    const int n = num - 36; return n >= 0 && n < mq::PADS ? n : ti; }
/* v2.8.0: the pad of a drum program or the drum of DrumSynth Multi that track ti plays: LINK shows its pages */
static int lk_unit(const Plugin *w, int ti, const tl::Target &t) { const int k = lk_pad(w, ti, t); return k < t.units ? k : std::min(ti, t.units - 1); }
/* the same parameter `by` pads or drums further, -1: it belongs to none, -2: there is none */
static int lk_shift(const tl::Target &t, int param, int by) {
    if (!t.units) return -1; const int p = lk_drum(t) ? mq::padOf(param) : mq::dsDrum(param - mq::code(mt::ThePlugin, mt::PluginParam)); if (p < 0) return -1; if (p + by < 0 || p + by >= t.units) return -2;
    return lk_drum(t) ? param + by * mq::K : mq::code(mt::ThePlugin, mt::PluginParam) + mq::dsMove(param - mq::code(mt::ThePlugin, mt::PluginParam), by); }
static bool lk_on(const Plugin *w, int ti, int j) { return w->lk.ln[ti][j].ref >= 0; }
static const tl::Target *lk_target(const Plugin *w, int ti, int j) {
    const int r = w->lk.ln[ti][j].ref; const int k = r >= 0 ? w->lk.ref[(size_t)r].tgt : -1;
    return k >= 0 && k < (int)w->lk.tg.size() ? &w->lk.tg[(size_t)k] : nullptr;
}
static bool lk_pf(const Plugin *w, int j) { return w->seq.pf(Seq::PF_CC0 + j) != 0; }   /* PERFORM ALL moves this lane now */
static Lane *lk_other(Plugin *w, int ti, int j) {   /* another lane that holds the same parameter */
    const Lane &a = w->lk.ln[ti][j];
    for (int t = 0; t < NTRACKS; t++) for (int k = 0; k < NCC; k++) { Lane &b = w->lk.ln[t][k]; if (&b != &a && b.held && b.ref == a.ref && b.param == a.param) return &b; }
    return nullptr;
}
static void lk_base(Plugin *w, int ti, int j, float v) { w->lk.ln[ti][j].base = v; w->seq.link_v[ti][j] = (int16_t)(std::lround(v * 127.0f) + 1); }
static void lk_read(Plugin *w, int ti, int j) {   /* the target's own value becomes the base, unless something of ours moved it */
    Lane &l = w->lk.ln[ti][j]; const tl::Target *t = lk_target(w, ti, j); float v;
    if (!t || l.held || lk_pf(w, j)) return;
    if (Lane *o = lk_other(w, ti, j)) lk_base(w, ti, j, o->base); else if (lk_get(*t, l.param, v)) lk_base(w, ti, j, v);
}
static void lk_lock(Plugin *w, int ti, int j, float v) {
    lk_read(w, ti, j);
    if (!w->seq.link_v[ti][j]) return;   /* v2.1.0: its own value is not known yet: a lock could not be taken back */
    if (const tl::Target *t = lk_target(w, ti, j)) { w->lk.ln[ti][j].held = true; lk_set(*t, w->lk.ln[ti][j].param, v); }
}
static void lk_rest(Plugin *w, int ti, int j, int v7) {   /* v7: what the engine wants (the base, or the base + the PERFORM offset) */
    Lane &l = w->lk.ln[ti][j]; if (!l.held && !w->seq.link_v[ti][j]) return; l.held = false;
    const tl::Target *t = lk_target(w, ti, j); if (!t || lk_other(w, ti, j)) return;
    lk_set(*t, l.param, v7 == (int)std::lround(l.base * 127.0f) ? l.base : (float)v7 / 127.0f);
}
static void out_pan_rest(Plugin *w, int ti);
static void lk_let_go(Plugin *w, int ti, int j) { if (w->lk.ln[ti][j].held) lk_rest(w, ti, j, (int)std::lround(w->lk.ln[ti][j].base * 127.0f)); w->seq.cc_dirty[ti][j] = false; }
static void lk_let_all_go(Plugin *w) { for (int t = 0; t < NTRACKS; t++) for (int j = 0; j < NCC; j++) if (lk_on(w, t, j)) lk_let_go(w, t, j); }
static void lk_unlink(Plugin *w, int ti, int j) { if (!lk_on(w, ti, j)) return; if (j == NCC) { out_pan_rest(w, ti); w->lk.ln[ti][NCC] = Lane(); w->lk.pan_pad[ti] = -2; w->seq.ext_pan[ti] = 0; w->seq.pan_dirty[ti] = false; return; } if (lk_pf(w, j)) w->lk.ln[ti][j].held = true; lk_let_go(w, ti, j); w->lk.ln[ti][j] = Lane(); w->seq.link_v[ti][j] = 0; }
static bool lk_send(Plugin *w, const Event &m) {   /* flush(): true = the event belonged to a linked lane and is dealt with */
    if (!m.lane) return false;
    const int x = (m.lane & 0x7F) - 1, ti = x / NCC, j = x % NCC;
    if (!lk_on(w, ti, j)) return false;
    if (m.lane & 0x80) lk_lock(w, ti, j, (float)m.d2 / 127.0f); else lk_rest(w, ti, j, m.d2);
    return true;
}

/* ---- the targets ---- */
static void lk_say(Plugin *w, const char *s) { std::snprintf(w->lk.stat, sizeof w->lk.stat, "%s", s); w->src_gen++; }
static int lk_missing(const Plugin *w) { int n = w->lk.out >= 0 && w->lk.ref[(size_t)w->lk.out].tgt < 0; for (int t = 0; t < NTRACKS; t++) for (int j = 0; j <= NCC; j++) n += lk_on(w, t, j) && !lk_target(w, t, j); return n; }
static void lk_resolve(Plugin *w) {   /* after a scan: find each saved target among the plugins there are */
    LinkState &L = w->lk;
    for (size_t r = 0; r < L.ref.size(); r++) {
        LinkRef &f = L.ref[r]; if (f.tgt >= 0) continue;
        int best = -1, score = -1;
        for (size_t k = 0; k < L.tg.size(); k++) {
            if (L.tg[k].id.uniqueID != f.uid) continue;
            bool taken = false; for (const LinkRef &o : L.ref) taken |= o.tgt == (int)k;
            int s = tl::sameness(L.tg[k].sig, f.sig); if (lk_drum(L.tg[k]) || L.tg[k].mpc) { const bool same = L.tg[k].name == f.name; if (!same && s < 28) continue; s += same ? 100 : 0; }   /* a track of the MPC: by its name first */
            if (!taken && s > score) { score = s; best = (int)k; }
        }
        if (best < 0 && L.loose) for (int n = -1; n < (int)L.tg.size() && best < 0; n++) { const int k = n < 0 ? L.prefer : n; if (k < 0 || k >= (int)L.tg.size()) continue;   /* v2.20.0: a preset made in another project: the first of the same kind */
            bool taken = false; for (size_t q = 0; q < L.ref.size(); q++) { taken |= L.ref[q].tgt == k; if (q != r && L.ref[q].tgt < 0 && L.ref[q].uid == L.tg[(size_t)k].id.uniqueID && L.ref[q].name == L.tg[(size_t)k].name) taken = true; }
            if (!taken && L.tg[(size_t)k].id.uniqueID == f.uid) best = k; }
        if (best < 0) continue;
        f.tgt = best; const tl::Target &t = L.tg[(size_t)best];
        for (int ti = 0; ti < NTRACKS; ti++) for (int j = 0; j <= NCC; j++) {
            Lane &l = L.ln[ti][j]; if (l.ref != (int)r) continue;
            if (lk_ds(t)) l.pname = lk_pname(t, l.param);   /* v2.20.0: its knobs are renamed with every model: the place counts */
            else if (t.mpc) { if (t.mpc->t.kind == mt::Plugin && mq::name(*t.mpc, l.param) != l.pname) for (size_t p = 0; p < t.mpc->names.size(); p++) if (!l.pname.empty() && t.mpc->names[p] == l.pname) { l.param = mq::code(mt::ThePlugin, mt::PluginParam + (int)p); break; } }
            else if (l.param >= (int)t.names.size() || t.names[(size_t)l.param] != l.pname)   /* another version of the plugin: go by the name */
                for (size_t p = 0; p < t.names.size(); p++) if (!l.pname.empty() && t.names[p] == l.pname) { l.param = (int)p; break; }
            if (j == NCC) { if (l.held) lk_set(t, l.param, l.base); l.held = false; L.pan_pad[ti] = -2; continue; }   /* v2.10.0 */
            if (l.held) { const float b = l.base; lk_rest(w, ti, j, (int)std::lround(b * 127.0f)); }   /* saved while a lock held it: back to its own value */
            lk_read(w, ti, j);
        }
    }
}
static void lk_forget_dead(Plugin *w) {   /* a target was removed: its lanes wait for it */
    LinkState &L = w->lk;
    for (size_t k = 0; k < L.tg.size();) {
        if (lk_alive(L.tg[k])) { k++; continue; }
        for (size_t r = 0; r < L.ref.size(); r++) {
            if (L.ref[r].tgt == (int)k) { L.ref[r].tgt = -1; for (int t = 0; t < NTRACKS; t++) if (L.ln[t][NCC].ref == (int)r) { L.pan_pad[t] = -2; w->seq.ext_pan[t] = 0; w->seq.pan_dirty[t] = false; } for (int t = 0; t < NTRACKS; t++) for (int j = 0; j < NCC; j++) if (L.ln[t][j].ref == (int)r) { L.ln[t][j].held = false; w->seq.link_v[t][j] = 0; w->seq.cc_dirty[t][j] = false; } }
            else if (L.ref[r].tgt > (int)k) L.ref[r].tgt--;
        }
        if (L.out >= 0 && L.ref[(size_t)L.out].tgt < 0) L.door = nullptr;
        L.tg.erase(L.tg.begin() + (long)k); if (L.cur == (int)k) { L.cur = LK_NONE; L.page = 0; L.page_trk = -1; } else if (L.cur > (int)k && L.cur != LK_NONE) L.cur--;   /* v2.7.0: never on to another one by itself: the notes would go there */ L.wait_n = 0; L.wait = (int)(1.5f * w->sample_rate); lk_say(w, "Removed: tap SCAN");
    }
}
/* ---- v2.2.0: all eight tracks play the target itself, no MIDI port; their notes are set to what it listens to. v2.7.0: that is the target
 * the tab shows, always (it was a button, NOTES HERE); one that takes no notes, an effect, leaves them where they are ---- */
/* v2.3.0: the pad of the drum program that a track plays now, -1: none, or notes do not go to a drum program */
static int out_pad(const Plugin *w, int ti) {
    const LinkState &L = w->lk; const int k = L.out >= 0 ? L.ref[(size_t)L.out].tgt : -1; if (k < 0 || !L.door || !(lk_drum(L.tg[(size_t)k]) || lk_ds(L.tg[(size_t)k]))) return -1;
    if (L.tg[(size_t)k].mpc->padKnown) { const int p = L.tg[(size_t)k].mpc->padOf[w->seq.t[ti].num & 127]; return p < L.tg[(size_t)k].units ? p : -1; }   /* v2.10.0: also a note set by hand */
    for (int i = 0; i < NTRACKS; i++) if (L.auton[i] >= 0 && w->seq.t[ti].num == L.auton[i]) return i;
    return -1;
}
/* v2.10.0: what a track's Pan moves: the pan of the pad it plays (a drum program: always, it cannot be changed), else what PAN is linked to.
 * key: tells one from another, -1: nothing */
static const tl::Target *pan_to(const Plugin *w, int ti, int &param, int &key) {
    const LinkState &L = w->lk; const int p = out_pad(w, ti); key = -1; param = 0;
    if (p >= 0) { key = p; const tl::Target &g = L.tg[(size_t)L.ref[(size_t)L.out].tgt]; param = pad_pan(g, p); return &g; }
    const tl::Target *t = lk_target(w, ti, NCC); if (!t) return nullptr; param = L.ln[ti][NCC].param; key = 256 + ((L.ln[ti][NCC].ref * 100003 + param) & 0xffffff); return t;
}
static bool pan_like(const Plugin *w) {   /* the track's Pan is a pan: shown as L / C / R */
    const Lane &l = w->lk.ln[w->track][NCC]; if (l.ref < 0 || out_pad(w, w->track) >= 0) return true;
    for (size_t k = 0; k + 3 <= l.pname.size(); k++) if ((l.pname[k] | 32) == 'p' && (l.pname[k + 1] | 32) == 'a' && (l.pname[k + 2] | 32) == 'n') return true; return false;
}
static void out_pan(Plugin *w, int ti, int v7) {   /* step Pan moves the pad itself, or what it is linked to */
    LinkState &L = w->lk; int p, key; const tl::Target *t = pan_to(w, ti, p, key); if (!t || (key > 255 && !w->seq.ext_pan[ti])) return;   /* its own value is not known yet: it could not be taken back */
    lk_set(*t, p, w->seq.ext_pan[ti] == v7 + 1 ? L.pan[ti] : (float)v7 / 127.0f);
}
static bool out_pan_own(Plugin *w, int ti, int v) {   /* TRACK VALUES' Pan, 1..128: the target's own value */
    int p, key; const tl::Target *t = pan_to(w, ti, p, key); if (!t) return w->lk.ln[ti][NCC].ref >= 0;
    w->lk.pan[ti] = (float)(v - 1) / 127.0f; w->seq.ext_pan[ti] = (uint8_t)v; lk_set(*t, p, w->lk.pan[ti]); w->seq.pan_dirty[ti] = false; return true;
}
static void out_pan_rest(Plugin *w, int ti) { if (w->seq.pan_dirty[ti] && w->seq.ext_pan[ti]) { out_pan(w, ti, w->seq.ext_pan[ti] - 1); w->seq.pan_dirty[ti] = false; } }
static void out_pan_tick(Plugin *w, int ti) {   /* the pad's own pan is what a lock goes back to */
    LinkState &L = w->lk; int q, p; const tl::Target *t = pan_to(w, ti, q, p); float v;
    if (p != L.pan_pad[ti]) { L.pan_pad[ti] = p; w->seq.ext_pan[ti] = 0; w->seq.pan_dirty[ti] = false; }
    L.pan_used[ti] = w->seq.pan_dirty[ti] || w->seq.pf(Seq::PF_PAN); for (const Step &s : w->seq.t[ti].st) L.pan_used[ti] |= s.pan != 0;
    if (!w->seq.playing) out_pan_rest(w, ti);
    if (p >= 0 && !w->seq.pan_dirty[ti] && lk_get(*t, q, v)) { L.pan[ti] = v; w->seq.ext_pan[ti] = (uint8_t)(std::lround(v * 127.0f) + 1); }
}
static bool out_wanted(Plugin *w, int *n, bool fresh) {   /* false: it plays melodies, or nothing is known: the tracks keep their notes */
    LinkState &L = w->lk; const int k = L.ref[(size_t)L.out].tgt; if (k < 0) return false; const tl::Target &t = L.tg[(size_t)k]; if (!t.trk) return false;
    if (t.mpc) return (t.mpc->t.kind == mt::Drum || t.name == "DrumSynth:Multi") && mq::padNotes(*t.trk, n);   /* the MPC's own list: the note of each pad */
    for (size_t p = 0; p < t.names.size(); p++) if (t.names[p] == "Base Note" || t.names[p] == "First Note" || t.names[p] == "Root Note") {   /* DS-8: drum 1 = this note */
        float v = 0; if (!tl::get(t, (int)p, v) || (!fresh && v == L.base_v)) return false;
        L.base_v = v; const std::string s = tl::text(t, effGetParamDisplay, (int)p); char *e; const long b = std::strtol(s.c_str(), &e, 10); if (e != s.c_str() && b >= 0 && b <= 120) { for (int i = 0; i < 8; i++) n[i] = (int)b + i; return true; } }
    static const char *ZERO[] = {"Machinedrum Module", "Machinemodule", "6W6", "8W8", "CW-78", "9W9", "8X8", "9X9", "TR-MPC", "Lucky Dip"};   /* these take pad n as note n - 1 (open-mpc's pad patch) */
    for (auto z : ZERO) if (t.name == z) { for (int i = 0; i < 8; i++) n[i] = i; return true; }
    return false;
}
static bool out_auto(int num, int was, int i) {   /* a note given by us, not by hand. was -1: nothing is known (an older project): the usual sets count */
    static const int KIT[8] = {37, 36, 42, 82, 40, 38, 46, 44}; return was >= 0 ? num == was : num == 36 + i || num == i || num == KIT[i]; }
static void out_notes(Plugin *w, bool all) {   /* all: just chosen. Else only a change in the target. A note set by hand stays (v2.7.0: in both cases) */
    LinkState &L = w->lk; int n[8]; if (L.out < 0) return;
    if (!out_wanted(w, n, all)) { if (!all) return; for (int i = 0; i < 8; i++) n[i] = 36 + i; }   /* it plays melodies: the usual notes, not what a drum plugin wanted */
    for (int i = 0; i < NTRACKS; i++) {
        const int was = L.auton[i]; if (was == n[i] || (!all && was < 0)) continue; L.auton[i] = n[i];
        const auto give = [&](Track &t) { if (out_auto(t.num, was, i)) t.num = (uint8_t)n[i]; };
        if (out_auto(w->seq.t[i].num, was, i)) { w->seq.note_off(w->seq.t[i]); give(w->seq.t[i]); }
        for (auto &p : w->pat) if (p.full) give(p.snap.t[i]);   /* in every pattern and state */
        for (auto &p : w->pst) for (auto &s : p) if (s.full) give(s.snap.t[i]);
    }
    w->scan_now = true;
}
static void out_connect(Plugin *w) { LinkState &L = w->lk; L.door = nullptr; const int k = L.out >= 0 ? L.ref[(size_t)L.out].tgt : -1; if (k >= 0 && L.tg[(size_t)k].trk) { static std::mutex g; std::lock_guard<std::mutex> l(g); mq::Mpc *m = L.tg[(size_t)k].trk; L.door = mt::open(m->w, m->t); } }
static int lk_ref(Plugin *w, int cur) {   /* the saved name of target `cur`, made if new */
    LinkState &L = w->lk; for (size_t k = 0; k < L.ref.size(); k++) if (L.ref[k].tgt == cur) return (int)k;
    const tl::Target &t = L.tg[(size_t)cur]; LinkRef f; f.uid = t.id.uniqueID; f.name = t.name; f.sig = t.sig; f.tgt = cur; L.ref.push_back(f); return (int)L.ref.size() - 1;
}
static bool out_here(const Plugin *w) { const LinkState &L = w->lk; return L.out >= 0 && L.cur < (int)L.tg.size() && L.ref[(size_t)L.out].tgt == L.cur; }
static void out_log(const Plugin *w) { const LinkState &L = w->lk; const tl::Target &t = L.tg[(size_t)L.cur]; int n[8] = {}; const bool k = t.trk && mq::padNotes(*t.trk, n); LOG("[steprunner8] notes go to '%s', pad list %s%lx: %d %d %d %d %d %d %d %d, given %d..\n", t.name.c_str(), k ? "at +0x" : "not found ", t.trk ? t.trk->noteMap : 0, n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], L.auton[0]); }
static void out_follow(Plugin *w, bool tapped) {   /* v2.7.0: the notes go to the target shown */
    LinkState &L = w->lk; if (L.cur >= (int)L.tg.size() || (out_here(w) && L.door)) return;
    if (!L.tg[(size_t)L.cur].trk) { if (tapped) { char b[40]; if (L.out >= 0) std::snprintf(b, sizeof b, "Notes stay on %s", L.ref[(size_t)L.out].name.substr(0, 16).c_str()); else std::snprintf(b, sizeof b, w->midi ? "Notes go out by MIDI" : "It takes no notes"); lk_say(w, b); } return; }
    for (int k = 0; k < NTRACKS; k++) { const uint8_t off[3] = {0x80, (uint8_t)k, 0}; pad_note(w, off); out_pan_rest(w, k); w->seq.ext_pan[k] = 0; L.pan_pad[k] = -1; }
    w->seq.all_off(); flush(w, true); L.port = true;   /* nothing left sounding where the notes went until now */
    const int was = L.out; L.out = lk_ref(w, L.cur); out_connect(w); if (!L.door) { L.out = was; out_connect(w); if (tapped) lk_say(w, "Its track takes no notes"); return; }
    out_notes(w, true); out_log(w); if (tapped) lk_say(w, " ");
}
/* after a scan: the target the notes go to is shown. None yet: one that a lane is linked to, else a drum program, else the first that takes notes */
static void out_pick(Plugin *w) {
    LinkState &L = w->lk; const int nt = (int)L.tg.size(); if (L.cur < nt) { out_follow(w, false); return; }
    if (L.out >= 0) { const int k = L.ref[(size_t)L.out].tgt; if (k >= 0) L.cur = k; return; }   /* not there: nothing else is chosen instead */
    int go = -1; for (int t = 0; t < NTRACKS && go < 0; t++) for (int j = 0; j < NCC && go < 0; j++) if (lk_target(w, t, j) && lk_target(w, t, j)->trk) go = L.ref[(size_t)L.ln[t][j].ref].tgt;
    for (int k = 0; k < nt && go < 0; k++) if (lk_drum(L.tg[(size_t)k])) go = k;
    for (int k = 0; k < nt && go < 0; k++) if (L.tg[(size_t)k].trk) go = k;
    if (nt) { L.cur = go < 0 ? 0 : go; out_follow(w, false); }
}
/* v2.3.0: with a target for the notes nothing goes out by MIDI, and the port is not even there. Not on the audio thread, not under the lock. */
static void port_sync(Plugin *w) {
#ifndef STEPRUNNER_TEST
    std::unique_ptr<alsa::Output> o; bool want; { std::lock_guard<std::mutex> g(w->lock); w->lk.port = false; want = w->midi && w->lk.out < 0; if (want == (bool)w->alsa) return; if (!want) o.swap(w->alsa); }
    if (want) { alsa_make(w, o); std::lock_guard<std::mutex> g(w->lock); o.swap(w->alsa); } else LOG("[steprunner8] MIDI port closed\n");
#else
    w->lk.port = false;
#endif
}
/* ---- v2.20.0: presets ---- A factory preset does not name a target (it cannot know the project): its line "F <kind>" asks for a mapping, made here
 * for all eight tracks as soon as there is a target of that kind. 1: a drum program, each track its own pad; 2: DrumSynth Multi, each its drum. */
static int lk_here(const Plugin *w) { const LinkState &L = w->lk; const int k = L.out >= 0 ? L.ref[(size_t)L.out].tgt : -1; return k >= 0 ? k : L.cur < (int)L.tg.size() ? L.cur : -1; }
static const char *lk_nokind(int map) { return map == 1 ? "Needs a drum kit, SCAN" : "Needs DrumSynth, SCAN"; }
static int lk_kind(const Plugin *w, int map, int first) {   /* the target the notes go to if it is one, else the first there is */
    const auto fits = [&](int k) { const tl::Target &t = w->lk.tg[(size_t)k]; return t.trk && (map == 1 ? lk_drum(t) : lk_ds(t)) && lk_alive(t); };
    if (first >= 0 && fits(first)) return first; for (int k = 0; k < (int)w->lk.tg.size(); k++) if (fits(k)) return k; return -1;
}
static bool lk_map(Plugin *w) {
    LinkState &L = w->lk; if (!L.map || L.cur >= (int)L.tg.size()) return false; const tl::Target &t = L.tg[(size_t)L.cur]; if (!(L.map == 1 ? lk_drum(t) : lk_ds(t))) return false;
    static const int DRUM[NCC] = {513, 514, 515, 1000, 1001, 1002, 522, 523}; int at[NCC]; if (L.map == 1) std::copy(DRUM, DRUM + NCC, at); else mq::dsMap(*t.mpc, at); L.map = 0; const int r = lk_ref(w, L.cur);
    for (int ti = 0; ti < NTRACKS; ti++) { const int u = lk_unit(w, ti, t); L.pick[ti] = -1; L.from[ti] = 0;
        for (int j = 0; j < NCC; j++) { lk_unlink(w, ti, j); Lane l; l.ref = r; l.param = lk_drum(t) ? mq::code(u, at[j]) : mq::code(mt::ThePlugin, mt::PluginParam + mq::dsMove(at[j], u)); l.pname = lk_pname(t, l.param); L.ln[ti][j] = l; w->seq.link_v[ti][j] = 0; w->seq.cc_dirty[ti][j] = false; lk_read(w, ti, j); } }
    for (int j = 0; j < NCC; j++) w->raw[st_cc_param(j)] = w->raw[trk_cc_param(j)] = -1.0f;
    LOG("[steprunner8] preset map on '%s'\n", t.name.c_str()); w->src_gen++; return true;
}
static void lk_loaded(Plugin *w, bool live, int keep) {   /* a project or a preset was read, under the lock */
    LinkState &L = w->lk; L.loose = live || L.map; if (!live && !L.map) { L.after = !L.ref.empty(); return; }
    if (keep >= (int)L.tg.size() || (keep >= 0 && !lk_alive(L.tg[(size_t)keep]))) keep = -1;
    L.prefer = keep; if (!L.tg.empty()) lk_resolve(w); L.prefer = -1; const int k = L.map ? lk_kind(w, L.map, keep) : L.out >= 0 && L.ref[(size_t)L.out].tgt >= 0 ? L.ref[(size_t)L.out].tgt : L.out >= 0 ? -1 : keep;
    if (k >= 0) { L.cur = k; if (L.out >= 0) { out_connect(w); if (L.door) out_notes(w, false); } out_follow(w, false); lk_map(w); }
    else if (L.map && keep >= 0) { L.cur = keep; out_follow(w, false); }   /* no such target: what there is plays the notes meanwhile */
    L.page = 0; L.page_trk = -1; L.after = !L.scans && (L.map || !L.ref.empty());   /* the one search nobody taps for, if there has been none at all */
    if (!L.after) { if (L.map) lk_say(w, lk_nokind(L.map)); else if (lk_missing(w)) lk_say(w, "Links missing, tap SCAN"); else lk_say(w, " "); }
}
static void lk_scan_run(Plugin *w) {   /* on the scan thread, without the lock */
    port_sync(w); if (w->lk.only_port) return;
    const bool quiet = w->lk.quiet; bool ok = false; std::vector<tl::Target> f;
    f = tl::scan(&w->fx, w->lk.quit, ok);   /* v2.4.0: also when nobody asked: the list keeps itself up to date */
    (void)quiet;
    {   /* v2.1.0: the MPC's own tracks; on the way, the drum pad layout for ours */
        mt::World mw = mt::scan(w->lk.quit); if (w->lk.quit) return;
        mq::doorsFor(mw, &w->fx, w->lk.quit); if (w->lk.quit) return;
        LOG("[steprunner8] tracks: %d objects, list of %d%s, %d not in it%s%s\n", mw.objects, (int)mw.list.size(), mw.vec ? ", watched" : "", (int)mw.stray.size(), mw.why.empty() ? "" : ": ", mw.why.c_str());
        if (!quiet || !w->lk.pads_on) LOG("[steprunner8]  all: %s\n", mw.all.c_str());
        for (int k = 0; k < 2; k++) for (auto &t : k ? mw.stray : mw.t) LOG("[steprunner8]  %s %s '%s' '%s'%s%s%s%s%s\n", k ? "other" : "track", t.kind == mt::Drum ? "drum" : t.kind == mt::Keygroup ? "keygroup" : t.vst ? "VST" : "AIR", t.name.c_str(), t.plugin.c_str(), t.aps ? "" : " no parameters", t.midi ? "" : " no notes", mt::doorOf(t.render) ? "" : " no door", t.cls.empty() ? "" : " in ", t.cls.c_str());
        if (!w->lk.pads_on) { std::string why; auto *own = new mq::Own; const bool on = mq::drumPads(mw, &w->fx, why, *own); if (on) { own->fn = mq::defaultsFn(own->w.exe, w->lk.quit); if (!own->fn) why += ", no colours"; w->lk.own = own; w->lk.pads_on = true; } else delete own; LOG("[steprunner8] pads: %s (MPC %s, %d tracks)\n", why.c_str(), mw.exe.version.c_str(), (int)mw.t.size()); }
        if (mq::Own *o = w->lk.own) { if (!o->trk) if (const mt::Track *me = mq::ownTrack(mw, &w->fx)) if (me->prog == o->t.prog) mq::setTrk(*o, me->obj, mw.progOff); mq::armFind(mw.exe, mt::rd(mw.trackVt - sizeof(mt::U)), w->lk.quit);
            LOG("[steprunner8] REC: %s, track %s, armed at +0x%lx, monitor at +0x%lx, %d callers\n", mq::arm.state == 2 ? "the MPC's clip stays empty" : mq::arm.state == 1 ? "still looking" : "the MPC's clip gets the pads too", o->trk ? "known" : "not known", mq::arm.arm, mq::arm.mon, mq::arm.callers); }
        if (mw.vec || !mw.t.empty()) mq::othersKnow(mw);
        if (mq::all.most) LOG("[steprunner8] REC: kept the pads out of up to %d other armed tracks\n", mq::all.most.load());
        LOG("[steprunner8] SHIFT button: %s\n", mt::shift.why.c_str());
        if (ok) { auto more = mq::targets(mw, w->lk.quit, f); for (auto &t : more) f.push_back(std::move(t)); }
    }
    std::lock_guard<std::mutex> g(w->lock); LinkState &L = w->lk;
    if (!ok) { if (!L.quit && !quiet) lk_say(w, "Scan failed, try again"); return; }
    AEffect *shown = L.cur < (int)L.tg.size() ? L.tg[(size_t)L.cur].fx : nullptr;
    std::vector<AEffect *> was; for (const LinkRef &r : L.ref) was.push_back(r.tgt >= 0 ? L.tg[(size_t)r.tgt].fx : nullptr);
    L.tg.swap(f);
    for (size_t r = 0; r < L.ref.size(); r++) { L.ref[r].tgt = -1; for (size_t k = 0; k < L.tg.size(); k++) if (was[r] && L.tg[k].fx == was[r] && L.tg[k].id.uniqueID == L.ref[r].uid) L.ref[r].tgt = (int)k; }
    L.page_trk = -1; L.cur = LK_NONE; for (size_t k = 0; k < L.tg.size(); k++) if (L.tg[k].fx == shown) L.cur = (int)k;
    if (L.cur >= (int)L.tg.size() || L.page >= (int)L.tg[(size_t)L.cur].banks.size()) L.page = 0;
    lk_resolve(w); L.loose = false; out_connect(w); if (w->lk.out >= 0 && w->lk.door) out_notes(w, false);
    { const int k = L.map ? lk_kind(w, L.map, lk_here(w)) : -1; if (k >= 0) L.cur = k; } out_pick(w); const bool mapped = lk_map(w); if (L.cur >= (int)L.tg.size() || L.page >= (int)L.tg[(size_t)L.cur].banks.size()) L.page = 0;
    char b[40]; const int miss = lk_missing(w);
    if (mapped) std::snprintf(b, sizeof b, "Preset map connected");
    else if (L.map) std::snprintf(b, sizeof b, "%s", lk_nokind(L.map));
    else if (miss) std::snprintf(b, sizeof b, "%d link%s not found", miss, miss == 1 ? "" : "s");
    else if (L.tg.empty()) std::snprintf(b, sizeof b, "Nothing to link");
    else std::snprintf(b, sizeof b, "%d target%s found", (int)L.tg.size(), L.tg.size() == 1 ? "" : "s");
    LOG("[steprunner8] targets: %d%s\n", (int)L.tg.size(), mq::failed ? ", but no thread for locks" : ""); lk_say(w, b); w->scan_now = true;
}
/* v2.5.0: a project with a saved target was loaded: one search, once the MPC is done loading (its memory has stopped growing for 2 s) */
static long lk_pages() { long a = 0, b = 0; if (FILE *f = std::fopen("/proc/self/statm", "r")) { if (std::fscanf(f, "%ld %ld", &a, &b) != 2) b = 0; std::fclose(f); } return b; }
static void lk_wait(Plugin *w) { long was = lk_pages(); int still = 0; for (int k = 0; k < 300 && still < 20 && !w->lk.quit && !w->lk.hurry; k++) { usleep(100000); const long now = lk_pages(); if (std::labs(now - was) > 512) { was = now; still = 0; } else still++; } }
static void *lk_thread(void *p) {
    Plugin *w = (Plugin *)p; const bool loaded = w->lk.waiting; if (loaded) { LOG("[steprunner8] project with a target: one search when it is loaded\n"); lk_wait(w); w->lk.waiting = false; } const bool scan = !w->lk.only_port; const int64_t t0 = mq::ms(); if (scan) { w->lk.busy_at = t0; LOG("[steprunner8] scan starts (%s, %lld blocks so far)\n", loaded ? "project loaded" : w->lk.quiet ? "by itself" : "SCAN", (long long)w->blocks); }
    lk_scan_run(w); if (scan) { w->lk.scans++; LOG("[steprunner8] scan ends%s, %d ms\n", w->lk.quit ? " early" : "", (int)(mq::ms() - t0)); }
    w->lk.busy_at = 0; w->lk.busy = false; return nullptr;
}
static void lk_start(Plugin *w) {   /* from processReplacing, without the lock: an ordinary thread that lives only as long as the scan */
    if (w->lk.busy.exchange(true)) return;
    if (w->lk.started) pthread_join(w->lk.thr, nullptr);
    const int r = tl::spawn(&w->lk.thr, lk_thread, w, 0, false); w->lk.started = r == 0; if (r) LOG("[steprunner8] no thread for a scan: error %d\n", r);
    if (!w->lk.started) w->lk.busy = false;
}
/* v2.4.1: from the MPC's UI thread: a scan also starts when the audio side does not get to it, and one that hangs is reported */
static void lk_kick(Plugin *w) {
    LinkState &L = w->lk; const int64_t now = mq::ms(); if (now < L.kick_at) return; L.kick_at = now + 500; bool go = false;
    { std::lock_guard<std::mutex> g(w->lock); if (!L.want) L.want_at = 0; else if (!L.want_at) L.want_at = now;
      if (!L.busy && L.want && now - L.want_at > 900) { L.quiet = false; L.want = false; L.want_at = 0; L.only_port = false; go = true; } }
    for (;;) {   /* v2.10.1: what the transport did */
        Plugin::TEv e; { std::lock_guard<std::mutex> g(w->lock); if (w->tev_told == w->tev_n) break; w->tev_told = std::max(w->tev_told, w->tev_n - 16); e = w->tev[w->tev_told++ & 15]; if (w->tev_told > 400) continue; }
        static const char *const K[] = {"start", "count-in (no position)", "count-in", "count-in or first bar, waiting", "", "", "count-in over", "count-in over (by time)", "jump, step 1 again"};
        LOG("[steprunner8] %s: position %.4f -> %.4f, sample %.0f, bar %.3f, loop %.3f-%.3f, %.2f bpm%s\n", K[e.kind], e.from, e.to, e.smp, e.bar, e.cs, e.ce, e.tempo, e.rec ? ", recording" : "");
    }
    if (go) { LOG("[steprunner8] scan started by the screen\n"); lk_start(w); }
    const int64_t b = L.busy_at; if (b && now - b > 8000 && now >= L.told_at) { L.told_at = now + 8000; LOG("[steprunner8] still scanning after %d s: %s, at %lx; %lld blocks\n", (int)((now - b) / 1000), tl::stage.load(), (unsigned long)tl::stageAt.load(), (long long)w->blocks); }
}
/* v2.4.0: while notes go to a target, a pad that plays StepRunner-8 plays no armed track as well */
static void only_sync(Plugin *w, bool on) { if (on != w->lk.only) { w->lk.only = on; mt::only += on ? 1 : -1; } }
static void lk_close(Plugin *w) {   /* the plugin goes: stop the scan, give everything back */
    w->lk.quit = true; if (w->lk.started) pthread_join(w->lk.thr, nullptr);
    std::lock_guard<std::mutex> g(w->lock); for (int t = 0; t < NTRACKS; t++) for (int j = 0; j <= NCC; j++) lk_unlink(w, t, j);
    only_sync(w, false); if (mq::Own *o = w->lk.own) { mq::recHold(*o, false); mq::recOthers(o, false, false); if (mt::Door *d = mt::doorOf(o->t.render)) d->own = false; }
}
/* every block; true = start a scan. tick: every ~10 ms */
static bool lk_block(Plugin *w, int frames, bool tick) {
    LinkState &L = w->lk; only_sync(w, L.out >= 0);   /* v2.7.0: also while the target is not there: then the pads play nothing */
    if (L.cur < (int)L.tg.size() && L.tg[(size_t)L.cur].units) {   /* v2.1.0: a drum program shows the pad of the selected track; v2.8.0: DrumSynth Multi its drum. Pages for the whole of it stay */
        const tl::Target &t = L.tg[(size_t)L.cur]; const int u = lk_unit(w, w->track, t), now = w->track * 256 + u; if (L.page_trk != now) { L.page_trk = now; if (L.page < t.units * t.per) { L.page = u * t.per + L.page % t.per; w->src_gen++; } } }
    if (L.test_n > 0 && (L.test_f -= frames) <= 0) {   /* TEST: back and forth, then as it was */
        L.test_f = (int)(0.25f * w->sample_rate); L.test_n--;
        if (L.test_j == NCC) { if (L.test_n & 1) out_pan(w, L.test_t, L.pan[L.test_t] > 0.5f ? 0 : 127); else if (w->seq.ext_pan[L.test_t]) out_pan(w, L.test_t, w->seq.ext_pan[L.test_t] - 1); w->seq.pan_dirty[L.test_t] = (L.test_n & 1) && w->seq.ext_pan[L.test_t]; }
        else if (lk_on(w, L.test_t, L.test_j)) { if (L.test_n & 1) lk_lock(w, L.test_t, L.test_j, w->lk.ln[L.test_t][L.test_j].base > 0.5f ? 0.0f : 1.0f); else lk_let_go(w, L.test_t, L.test_j); }
    }
    if (tick) { L.turn = (L.turn + 1) & 31;
        if (!L.turn) { lk_forget_dead(w); if (L.cur < (int)L.tg.size() && (lk_drum(L.tg[(size_t)L.cur]) || lk_ds(L.tg[(size_t)L.cur]))) mq::readPads(*L.tg[(size_t)L.cur].mpc); if (L.door) out_notes(w, false); }
        out_pan_tick(w, L.turn & 7);
        for (int j = 0; j < NCC; j++) if (lk_on(w, L.turn & 7, j)) lk_read(w, L.turn & 7, j); }
    if (tick && L.busy_at && tl::stage != L.shown) { L.shown = tl::stage; w->src_gen++; } else if (tick && !L.busy_at && L.shown) { L.shown = nullptr; w->src_gen++; }   /* the tab shows how far it is */
    if (!L.busy) L.quiet = L.only_port = false;
    if (tick && L.after && !L.busy) { L.after = false; if (!L.want && (lk_missing(w) || L.map)) { L.waiting = true; L.hurry = false; w->src_gen++; return true; } }   /* v2.5.0: the one search nobody taps for */
    if (L.want && L.waiting) { L.want = false; L.hurry = true; }
    if (L.port && !L.want && !L.busy) { L.port = false; if (w->midi) { L.only_port = true; return true; } }
    if (!L.want || L.busy) return false;
    L.want = false; lk_say(w, "Scanning..."); return true;
}

/* ---- the SETUP tab (LINK until v2.9.0) ---- */
static const tl::Bank *lk_bank(const Plugin *w) { const LinkState &L = w->lk; return L.cur < (int)L.tg.size() && L.page < (int)L.tg[(size_t)L.cur].banks.size() ? &L.tg[(size_t)L.cur].banks[(size_t)L.page] : nullptr; }
/* v2.6.0: a plugin may give several parameters the same name (one per drum, say): then the how-many-eth one it is goes in front */
static std::string lk_nth(const tl::Target &t, int p) {
    if (t.mpc && t.mpc->t.kind != mt::Plugin) return {}; const auto &v = t.mpc ? t.mpc->names : t.names; const int i = t.mpc ? p % mq::K - mt::PluginParam : p; if (i < 0 || i >= (int)v.size() || v[(size_t)i].empty()) return {};
    int at = 0, of = 0; for (int k = 0; k < (int)v.size(); k++) if (v[(size_t)k] == v[(size_t)i]) { of++; at += k <= i; } return of > 1 ? std::to_string(at) + ": " : std::string(); }
static const tl::Target &L_out(const Plugin *w) { return w->lk.tg[(size_t)w->lk.ref[(size_t)w->lk.out].tgt]; }
static int lk_lane_of(const Plugin *w, int q) {   /* the selected track's lane that drives Q-Link q + 1 of the page shown (NCC: PAN), -1: none */
    const tl::Bank *b = lk_bank(w); if (!b || b->q[q] < 0) return -1;
    const int pad = out_pad(w, w->track);
    for (int j = 0; j < NCC + (pad < 0); j++) { const Lane &l = w->lk.ln[w->track][j]; if (l.ref >= 0 && w->lk.ref[(size_t)l.ref].tgt == w->lk.cur && l.param == b->q[q]) return j; }
    return pad >= 0 && out_here(w) && b->q[q] == pad_pan(L_out(w), pad) ? NCC : -1;
}
/* v2.9.0: the lane the next link of the selected track goes to, -1: all eight are linked. The one tapped in the list; else the first
 * with no link after the last one made: rather one with no locks, they were made for something else */
static int lk_next(const Plugin *w) {
    const LinkState &L = w->lk; const int t = w->track; if (L.pick[t] >= 0) return L.pick[t];
    for (int pass = 0; pass < 2; pass++) for (int n = 0; n < NCC; n++) {
        const int k = (L.from[t] + n) % NCC; if (lk_on(w, t, k)) continue;
        bool locks = false; for (int s = 0; s < NSTEPS && !pass; s++) locks |= w->seq.t[t].st[s].cc[k] != 0;
        if (!locks) return k;
    }
    return -1;
}
static void lk_tap(Plugin *w, int q) {
    LinkState &L = w->lk; const tl::Bank *b = lk_bank(w); if (!b || b->q[q] < 0) return; L.map = 0;
    const int ti = w->track, j = lk_next(w); int has = lk_lane_of(w, q); if (has == NCC && out_pad(w, ti) >= 0) { if (L.pick[ti] < 0) { lk_say(w, "Pan is fixed here"); return; } has = -1; }   /* a CC may move it as well, if it is tapped first */
    if (has >= 0) { lk_unlink(w, ti, has); if (L.pick[ti] < 0 || L.pick[ti] == has) { L.pick[ti] = -1; L.from[ti] = has; lk_say(w, "Link removed"); return; } }   /* another lane was tapped: it moves there */
    if (j < 0) { lk_say(w, "All in use: tap a CC"); return; }
    lk_unlink(w, ti, j); L.pick[ti] = -1; L.from[ti] = (j + 1) % NCC;
    const int r = lk_ref(w, L.cur); const tl::Target &t = L.tg[(size_t)L.cur];
    Lane &l = L.ln[w->track][j]; l = Lane(); l.ref = r; l.param = b->q[q]; l.pname = lk_pname(t, l.param); L.test_t = w->track; L.test_j = j; if (j == NCC) { L.pan_pad[ti] = -2; L.from[ti] = 0; lk_say(w, "Linked to Pan"); return; }
    w->seq.link_v[w->track][j] = 0;
    w->seq.cc_dirty[w->track][j] = false; w->raw[st_cc_param(j)] = w->raw[trk_cc_param(j)] = -1.0f; lk_read(w, w->track, j);
    char s[40]; std::snprintf(s, sizeof s, "Linked to CC %d", j + 1); lk_say(w, s);
}
/* v2.8.0: the first pages of the groups there are to jump to: the ones of the pad or drum shown, then those for the whole target. at: the one shown */
static std::vector<int> lk_groups(const Plugin *w, int &at) {
    const LinkState &L = w->lk; const tl::Target &t = L.tg[(size_t)L.cur]; std::vector<int> v; const int tail = t.units * t.per, nb = (int)t.banks.size(); int from = 0; at = 0;
    if (tail) from = (L.page < tail ? L.page / t.per : lk_unit(w, w->track, t)) * t.per;
    for (int k = from; k < nb; k = tail && k == from + t.per - 1 ? tail : k + 1) { if (v.empty() || k == tail || t.banks[(size_t)k].group != t.banks[(size_t)k - 1].group) v.push_back(k); if (k == L.page) at = (int)v.size() - 1; }
    return v;
}
static void lk_press(Plugin *w, int i) {
    LinkState &L = w->lk; const int nt = (int)L.tg.size(), np = L.cur < nt ? (int)L.tg[(size_t)L.cur].banks.size() : 0;
    if (i == P_LK_SCAN) L.want = true;
    else if ((i == P_LK_PREV || i == P_LK_NEXT) && nt) { L.cur = L.cur >= nt ? (i == P_LK_NEXT ? 0 : nt - 1) : (L.cur + (i == P_LK_NEXT ? 1 : nt - 1)) % nt; L.page = 0; L.page_trk = -1; w->src_gen++; out_follow(w, true); }
    else if ((i == P_LK_PPREV || i == P_LK_PNEXT) && np) { L.page = (L.page + (i == P_LK_PNEXT ? 1 : np - 1)) % np; w->src_gen++; }
    else if ((i == P_LK_GPREV || i == P_LK_GNEXT) && np) { int at; const auto v = lk_groups(w, at); const int n = (int)v.size(); L.page = v[(size_t)((at + (i == P_LK_GNEXT ? 1 : n - 1)) % n)]; w->src_gen++; }
    else if (i == P_LK_TEST) { if (lk_on(w, L.test_t, L.test_j) && lk_target(w, L.test_t, L.test_j)) { if (!L.test_n) { L.test_n = 8; L.test_f = 0; } } else lk_say(w, "Link a Q-Link first"); }
    else if (i == P_LK_CLEAR) { L.map = 0; for (int j = 0; j <= NCC; j++) lk_unlink(w, w->track, j); L.pick[w->track] = -1; L.from[w->track] = 0; lk_say(w, "Track links cleared"); }
    else if (i == P_LK_CP && out_pad(w, w->track) >= 0) lk_say(w, "Pan is fixed here");   /* v2.10.0 (owner): a drum program: always the pad's pan */
    else if (i == P_LK_CP) { int &p = L.pick[w->track]; if (p == NCC) { p = -1; lk_say(w, " "); return; } p = NCC; lk_say(w, lk_on(w, w->track, NCC) ? "Next replaces Pan" : "Next link goes to Pan"); }
    else if (i >= P_LK_C0 && i < P_LK_C0 + NCC) {   /* v2.9.0: a lane tapped: the next link goes there. Once more: back to the first free one */
        const int j = i - P_LK_C0; int &p = L.pick[w->track]; if (p == j) { p = -1; lk_say(w, " "); return; }
        p = j; char s[40]; std::snprintf(s, sizeof s, lk_on(w, w->track, j) ? "Next replaces CC %d" : "Next link goes to CC %d", j + 1); lk_say(w, s); }
    else if (i == P_LK_ALL) {   /* COPY TO ALL: the selected track's links on every track */
        for (int t = 0; t < NTRACKS; t++) if (t != w->track) for (int j = 0; j <= NCC; j++) { lk_unlink(w, t, j); if (!lk_on(w, w->track, j)) continue; Lane l = L.ln[w->track][j]; l.held = false; const tl::Target *g = lk_target(w, w->track, j);
            if (g) { const int q = lk_shift(*g, l.param, lk_unit(w, t, *g) - lk_unit(w, w->track, *g)); if (q == -2) continue; if (q >= 0) { l.param = q; l.pname = lk_pname(*g, q); } }   /* v2.1.0: each track gets its own pad */
            L.ln[t][j] = l; if (j == NCC) continue; w->seq.link_v[t][j] = 0; lk_read(w, t, j); }
        for (int t = 0; t < NTRACKS; t++) { L.pick[t] = -1; L.from[t] = L.from[w->track]; }
        lk_say(w, "Copied to all tracks");
    }
    else if (i >= P_LK_Q0 && i < P_LK_Q0 + 16) lk_tap(w, i - P_LK_Q0);
}
static std::string lk_short(const tl::Target &t, int p) { std::string s = lk_pname(t, p); if (t.mpc && t.mpc->t.kind != mt::Plugin && mq::padOf(p) >= 0) { const size_t k = s.find(' '); if (k != std::string::npos) s.erase(0, k + 1); } return s.empty() ? std::string(" ") : lk_nth(t, p) + s; }   /* the page's title already names the pad */
static bool lk_text(const Plugin *w, int i, char *out, size_t n) {   /* the tab's live texts */
    const LinkState &L = w->lk; const bool t = L.cur < (int)L.tg.size(); const tl::Bank *b = lk_bank(w);
    if (i == P_LK_LP) {
        const int pad = out_pad(w, w->track); const Lane &l = L.ln[w->track][NCC];
        if (pad >= 0) std::snprintf(out, n, "%s Pan (fixed)", lk_drum(L_out(w)) ? mq::padName(pad).c_str() : ("Drum " + std::to_string(pad + 1)).c_str());
        else if (l.ref >= 0) std::snprintf(out, n, "%s%s: %s", lk_target(w, w->track, NCC) ? "" : "? ", L.ref[(size_t)l.ref].name.substr(0, 9).c_str(), ((lk_target(w, w->track, NCC) ? lk_nth(*lk_target(w, w->track, NCC), l.param) : std::string()) + l.pname).c_str());
        else if (L.out >= 0 || !w->midi) std::snprintf(out, n, "No link"); else std::snprintf(out, n, "MIDI CC %d", PAN_CC[w->track]);
        return true; }
    if (i == P_LK_TGT) { if (t) std::snprintf(out, n, "%d/%d %s", L.cur + 1, (int)L.tg.size(), L.tg[(size_t)L.cur].name.c_str()); else if (L.out >= 0) std::snprintf(out, n, "? %s", L.ref[(size_t)L.out].name.c_str()); else std::snprintf(out, n, "Tap SCAN"); }
    else if ((i == P_LK_PAGE || i == P_LK_GROUP) && !b) std::snprintf(out, n, "-");
    else if (i == P_LK_GROUP) {
        const tl::Target &g = L.tg[(size_t)L.cur]; if (L.page < g.units * g.per) { const int u = L.page / g.per; std::snprintf(out, n, "%s %s", lk_drum(g) ? mq::padName(u).c_str() : ("DRUM " + std::to_string(u + 1)).c_str(), b->group.c_str()); }
        else { int at; const auto v = lk_groups(w, at); if (g.units) std::snprintf(out, n, "ALL: %s", b->group.c_str()); else std::snprintf(out, n, "%d/%d %s", at + 1, (int)v.size(), b->group.c_str()); } }
    else if (i == P_LK_PAGE) {   /* counted within its group */
        const tl::Target &g = L.tg[(size_t)L.cur]; const int tail = g.units * g.per, lo = L.page < tail ? L.page / g.per * g.per : tail, hi = L.page < tail ? lo + g.per : (int)g.banks.size(); int a = L.page, z = L.page + 1;
        while (a > lo && g.banks[(size_t)a - 1].group == b->group) a--; while (z < hi && g.banks[(size_t)z].group == b->group) z++;
        std::snprintf(out, n, "%d/%d %s", L.page - a + 1, z - a, b->more ? lk_short(g, b->q[0]).c_str() : b->title.c_str()); }
    else if (i == P_LK_STAT && L.waiting) std::snprintf(out, n, "Waiting for the project");
    else if (i == P_LK_STAT && L.busy_at) std::snprintf(out, n, "Scanning: %s", tl::stage.load());
    else if (i == P_LK_STAT && !L.scans && !L.want && !L.busy && (lk_missing(w) || L.map)) std::snprintf(out, n, "Tap SCAN to reconnect");
    else if (i == P_LK_STAT) std::snprintf(out, n, "%s", L.stat[0] ? L.stat : " ");
    else if (i >= P_LK_N0 && i < P_LK_N0 + 16) { const int p = b ? b->q[i - P_LK_N0] : -1; std::snprintf(out, n, "%s", p >= 0 ? (L.page < L.tg[(size_t)L.cur].units * L.tg[(size_t)L.cur].per && !lk_drum(L.tg[(size_t)L.cur]) ? lk_pname(L.tg[(size_t)L.cur], p) : lk_short(L.tg[(size_t)L.cur], p)).c_str() : " "); }
    else if (i >= P_LK_L0 && i < P_LK_L0 + NCC) {
        const int j = i - P_LK_L0; const Lane &l = L.ln[w->track][j];
        if (l.ref >= 0) std::snprintf(out, n, "%s%s: %s", lk_target(w, w->track, j) ? "" : "? ", L.ref[(size_t)l.ref].name.substr(0, 9).c_str(), ((lk_target(w, w->track, j) ? lk_nth(*lk_target(w, w->track, j), l.param) : std::string()) + l.pname).c_str());
        else if (L.out >= 0 || !w->midi) std::snprintf(out, n, "No link");   /* v2.3.0: nothing goes out by MIDI */
        else std::snprintf(out, n, "MIDI CC %d", Seq::cc_num(w->seq.t[w->track], j));
    } else return false;
    return true;
}

/* ---- saved with the project: "J <k> <uid> <values> <name>" a target, "L <track> <lane> <k> <parameter> <held> <base> <name>" a link.
 * Versions before 2.0.0 skip both lines and send MIDI CC on those lanes. ---- */
static std::string lk_save(const Plugin *w) {
    std::string s; const LinkState &L = w->lk; std::vector<int> id(L.ref.size(), -1); int n = 0; if (L.map) s = "F " + std::to_string(L.map) + "\n";   /* v2.20.0: still waiting for its target */
    for (int x = -1; x < NTRACKS * (NCC + 1); x++) { const int r = x < 0 ? L.out : L.ln[x / (NCC + 1)][x % (NCC + 1)].ref; if (r < 0 || id[(size_t)r] >= 0) continue;
        const LinkRef &f = L.ref[(size_t)r]; id[(size_t)r] = n; char b[40]; std::snprintf(b, sizeof b, "J %d %08x ", n++, (unsigned)f.uid);
        s += b + (f.tgt >= 0 && !L.tg[(size_t)f.tgt].mpc ? tl::signature(L.tg[(size_t)f.tgt]) : f.tgt >= 0 ? L.tg[(size_t)f.tgt].sig : f.sig) + " " + f.name + "\n"; }
    for (int t = 0; t < NTRACKS; t++) for (int j = 0; j <= NCC; j++) { Lane l = L.ln[t][j]; if (l.ref < 0) continue; if (j == NCC && L.pan_pad[t] > 255) { l.held = w->seq.pan_dirty[t] && w->seq.ext_pan[t]; l.base = L.pan[t]; }   /* v2.10.0: lane 8 = PAN; older versions skip it */
        char b[80]; std::snprintf(b, sizeof b, "L %d %d %d %d %d %ld ", t, j, id[(size_t)l.ref], l.param, l.held ? 1 : 0, std::lround(l.base * 1e6)); s += b + l.pname + "\n"; }
    if (L.out >= 0) { char b[80]; int n = std::snprintf(b, sizeof b, "O %d", id[(size_t)L.out]); for (int a : L.auton) n += std::snprintf(b + n, sizeof b - (size_t)n, " %d", a); s += std::string(b) + "\n"; }   /* v2.2.0: where the notes go, the notes given to the tracks */
    return s;
}
static void lk_reset(Plugin *w) { for (int t = 0; t < NTRACKS; t++) { w->lk.pick[t] = -1; w->lk.from[t] = 0; } w->lk.out = -1; w->lk.door = nullptr; w->lk.cur = LK_NONE; w->lk.base_v = -1; for (int &a : w->lk.auton) a = -1; for (int t = 0; t < NTRACKS; t++) for (int j = 0; j <= NCC; j++) lk_unlink(w, t, j); w->lk.ref.clear(); w->lk.map = 0; w->lk.wait_n = 0; w->lk.wait = (int)(1.5f * w->sample_rate); w->lk.test_n = 0; }
static bool lk_load(Plugin *w, const std::string &line) {
    LinkState &L = w->lk; int k = -1, t = -1, j = -1, p = -1, h = 0, used = 0; unsigned uid = 0; long base = 0; char sig[80] = {};
    if (line.compare(0, 2, "J ") == 0) {
        if (std::sscanf(line.c_str() + 2, "%d %x %79s%n", &k, &uid, sig, &used) >= 3 && k == (int)L.ref.size() && k < 64) { LinkRef f; f.uid = (int32_t)uid; f.sig = sig; const size_t at = (size_t)used + 3; if (at < line.size()) f.name = line.substr(at, 64); L.ref.push_back(f); }
        return true;
    }
    if (line.compare(0, 2, "F ") == 0) { L.map = clampi(std::atoi(line.c_str() + 2), 0, 2); return true; }   /* v2.20.0 */
    if (line.compare(0, 2, "O ") == 0) { int a[8], r = -1; if (std::sscanf(line.c_str() + 2, "%d %d %d %d %d %d %d %d %d", &r, a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7) == 9 && r >= 0 && r < (int)L.ref.size()) { L.out = r; for (int q = 0; q < 8; q++) L.auton[q] = a[q]; } return true; }
    if (line.compare(0, 2, "L ") != 0) return false;
    if (std::sscanf(line.c_str() + 2, "%d %d %d %d %d %ld%n", &t, &j, &k, &p, &h, &base, &used) >= 6 && t >= 0 && t < NTRACKS && j >= 0 && j <= NCC && k >= 0 && k < (int)L.ref.size() && p >= 0) {
        Lane &l = L.ln[t][j]; l.ref = k; l.param = p; l.held = h != 0; l.base = std::fmin(1.f, std::fmax(0.f, (float)(base / 1e6))); const size_t at = (size_t)used + 3; if (at < line.size()) l.pname = line.substr(at, 64);
    }
    return true;
}
