// v2.20.0: every factory preset goes into a running StepRunner-8: preset_test <folder with .chunk files>
#define STEPRUNNER_TEST 1
#include "../src/steprunner8.cpp"
#include <dirent.h>
#include <fstream>
#include <sstream>
static VstTimeInfo ti; static VstIntPtr host(AEffect *, VstInt32 op, VstInt32, VstIntPtr, void *, float) { return op == audioMasterVersion ? 2400 : op == audioMasterGetTime ? (VstIntPtr)&ti : 0; }
static int bad = 0; static void ok(bool b, const std::string &s) { if (!b) { printf("FAIL %s\n", s.c_str()); bad++; } }
int main(int, char **v) {
    AEffect *e = VSTPluginMain(host); Plugin *w = (Plugin *)e->object; std::vector<std::string> f; if (DIR *d = opendir(v[1])) while (dirent *x = readdir(d)) if (strstr(x->d_name, ".chunk")) f.push_back(x->d_name); std::sort(f.begin(), f.end()); static float L[256], *io[2] = {L, L}; ti.sampleRate = 44100; ti.tempo = 120;
    for (int k = 0; k < 2; k++) e->processReplacing(e, 0, io, 128);
    for (auto &n : f) {
        std::ifstream in(std::string(v[1]) + "/" + n); std::stringstream b; b << in.rdbuf(); std::string s = b.str(); w->made_at -= 10000; w->blocks = 1000; const uint64_t id = w->inst_id; w->seq.t[3].pcut = 50; mode_set(w, 3);
        ok(e->dispatcher(e, effSetChunk, 0, (VstIntPtr)s.size(), (void *)s.data(), 0) == 1, n + ": loads"); ok(w->inst_id == id && w->euclid_edit && !w->seq.t[3].pcut, n + ": keeps the instance and the screen"); ok(w->lk.map == s[7] - '0', n + ": asks for its map");
        void *p = nullptr; e->dispatcher(e, effGetChunk, 0, 0, &p, 0); const std::string a = (char *)p; e->dispatcher(e, effSetChunk, 0, (VstIntPtr)a.size() + 1, (void *)a.c_str(), 0); e->dispatcher(e, effGetChunk, 0, 0, &p, 0); ok(a == (char *)p, n + ": saved and loaded again it is the same");
        printf("%-40s", n.c_str()); int pats = 0; for (int q = 0; q < NPATS; q++) { if (!w->pat[q].full) continue; pats++; Seq x = w->seq; if (q != w->pat_cur) for (int i = 0; i < NTRACKS; i++) x.t[i] = w->pat[q].snap.t[i], x.t[i].tix = (uint8_t)i;
            for (int i = 0; i < NTRACKS; i++) for (int j = 0; j < NCC; j++) x.link_v[i][j] = 65; x.reseed(7); pr_plain(x, 0); std::vector<PrNote> nn; std::vector<PrPoint> pp; const int bars = 8; pr_render(x, bars * 3840, nn, pp); int c[8] = {}, lanes = 0, locks = 0; for (auto &y : nn) c[y.ti]++; std::set<int> sl; for (auto &y : pp) if (y.lock && y.j < NCC) { locks++; sl.insert(y.ti * 16 + y.j); } lanes = (int)sl.size();
            printf(" | %5.1f/bar, %d moved %4.1f/bar", nn.size() / (float)bars, lanes, locks / (float)bars); if (n.find("Init") == std::string::npos && n.find("Default") == std::string::npos) ok(nn.size() > 40, n + ": plays"); else ok(nn.empty(), n + ": is empty"); }
        printf("\n"); (void)pats;
    }
    if (v[2]) {   // build 3: the same presets as VST2 programs, as on MPC OS 3.10.1
        ok(e->numPrograms == 0, "no programs here"); setenv("SR8_PROGRAMS", v[2], 1); AEffect *g = VSTPluginMain(host); Plugin *u = (Plugin *)g->object; char nm[64] = {}; auto D = [&](int op, int i, int val, void *p) { return g->dispatcher(g, op, i, val, p, 0); }; auto now = [&] { void *p = nullptr; D(effGetChunk, 0, 0, &p); return std::string((char *)p); };
        ok(g->numPrograms == (int)f.size() && !f.empty(), "every preset is a program"); for (int k = 0; k < g->numPrograms; k++) { ok(D(effGetProgramNameIndexed, k, 0, nm) == 1 && nm[0] && strlen(nm) < 32 && f[k].find(strrchr(nm, ':') ? strrchr(nm, ':') + 2 : nm) != std::string::npos, std::string("name ") + nm); if (k < 5 || k > 32) printf("     %s\n", nm); } ok(!D(effGetProgramNameIndexed, g->numPrograms, 0, nm) && !D(effGetProgramNameIndexed, -1, 0, nm), "none behind the last");
        for (int k = 0; k < 3; k++) g->processReplacing(g, 0, io, 128); const std::string fresh = now(); D(effSetProgram, 0, 7, nullptr); ok(D(effGetProgram, 0, 0, nullptr) == 7 && now() == fresh, "a new instance: only the number"); u->made_at -= 10000; u->blocks = 1000;
        for (int k = 0; k < g->numPrograms; k++) { std::ifstream in(std::string(v[1]) + "/" + f[k]); std::stringstream b; b << in.rdbuf(); std::string s = b.str(); u->chunk_ms = -100000; D(effSetProgram, 0, k, nullptr); const std::string x = now(); D(effSetChunk, 0, (int)s.size(), (void *)s.data()); const std::string y = now(); ok(x == y, f[k] + ": the program is the preset"); }
        std::string mine = now(); D(effSetProgram, 0, 3, nullptr); ok(now() == mine && D(effGetProgram, 0, 0, nullptr) == 3, "right after a project's state: only the number"); u->chunk_ms = mq::ms() - 5000; D(effSetProgram, 0, 3, nullptr); ok(now() == mine, "the same one a little later too"); D(effSetProgram, 0, 4, nullptr); const std::string four = now(); ok(four != mine, "another one is loaded"); D(effSetProgram, 0, 5, nullptr); ok(now() != four, "and quickly the next"); D(effSetProgram, 0, 999, nullptr); D(effSetProgram, 0, -1, nullptr); ok(D(effGetProgram, 0, 0, nullptr) == 5, "no such program"); D(effClose, 0, 0, nullptr);
    }
    e->dispatcher(e, effClose, 0, 0, 0, 0); printf("PRESETS: %d files, %d failed\n", (int)f.size(), bad); return bad != 0;
}
