// The shipped library itself (qemu-arm or a device): load, scan, link, lock, save, unload. Usage: arm_smoke steprunner.so target.so
#include "mpc_vst2_abi.h"
#include "params.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <unistd.h>
static VstTimeInfo ti; static VstIntPtr host(AEffect *, VstInt32 op, VstInt32, VstIntPtr, void *, float) { return op == 1 ? 2400 : op == audioMasterGetTime ? (VstIntPtr)&ti : 0; }
static int P(const char *k) { for (int i = 0; i < NPARAMS; i++) if (!strcmp(k, PARAMS[i].key)) return i; _exit(9); }
static void *hs[2]; static AEffect *load(const char *p, void **h) { *h = dlopen(p, RTLD_NOW); if (!*h) { puts(dlerror()); _exit(9); } AEffect *e = ((AEffect * (*)(audioMasterCallback)) dlsym(*h, "VSTPluginMain"))(host); if (!e) _exit(8); e->dispatcher(e, effOpen, 0, 0, 0, 0); e->dispatcher(e, effSetSampleRate, 0, 0, 0, 44100); e->dispatcher(e, effMainsChanged, 0, 1, 0, 0); e->resvd2 = (VstIntPtr)hs; return e; }
static float L[128], *io[2] = {L, L}; static void run(AEffect *e, int n) { while (n--) { e->processReplacing(e, 0, io, 128); if (ti.flags & kVstTransportPlaying) ti.ppqPos += 128 * 2. / 44100; } }
static std::string txt(AEffect *e, const char *k) { char s[256] = {}; e->dispatcher(e, effGetParamDisplay, P(k), 0, s, 0); return s; }
static void press(AEffect *e, const char *k) { e->setParameter(e, P(k), 1); run(e, 1); e->setParameter(e, P(k), 0); run(e, 1); }
int main(int, char **v)
{
    setvbuf(stdout, 0, _IONBF, 0); int bad = 0; auto ok = [&](bool b, const char *s) { printf("%s %s\n", b ? "ok  " : "FAIL", s); bad += !b; }; ti.tempo = 120; ti.sampleRate = 44100;
    for (int round = 0; round < 2; ++round) {
        void *hw, *ht; AEffect *t = load(v[2], &ht), *w = load(v[1], &hw); ok(w->numParams == NPARAMS && w->uniqueID == 0x53522D38, "loads, uid SR-8"); run(w, 10); press(w, "lk_scan");
        for (int k = 0; k < 500 && txt(w, "lk_stat") == "Scanning..."; ++k) { usleep(10000); run(w, 1); } printf("     [%s] [%s] [%s] [%s]\n", txt(w, "lk_stat").c_str(), txt(w, "lk_tgt").c_str(), txt(w, "lk_page").c_str(), txt(w, "lk_n13").c_str());
        press(w, "lk_q13"); run(w, 50); printf("     [%s]\n", txt(w, "lk_l1").c_str()); float was = t->getParameter(t, 0);
        w->setParameter(w, P("pattern_edit"), 1); run(w, 1); w->setParameter(w, P("step0"), 1); run(w, 1); w->setParameter(w, P("step_edit"), 1); run(w, 1); w->setParameter(w, P("step0"), w->getParameter(w, P("step0")) > .5f ? 0.f : 1.f); run(w, 1); w->setParameter(w, P("st_cc1"), 1); run(w, 1);
        ti.ppqPos = 0; ti.flags = kVstTransportPlaying | kVstPpqPosValid | kVstTempoValid; run(w, 10); ok(t->getParameter(t, 0) > .99f, "a lock moves the target"); while (ti.ppqPos < .3) run(w, 1); ok(std::fabs(t->getParameter(t, 0) - was) < 1e-6f, "and back"); 
        void *c = 0; ok(w->dispatcher(w, effGetChunk, 0, 0, &c, 0) > 1000 && strstr((char *)c, "\nL 0 0 "), "saved"); if (round) { t->dispatcher(t, effClose, 0, 0, 0, 0); dlclose(ht); run(w, 2000); } ti.flags = 0; run(w, 2); w->dispatcher(w, effClose, 0, 0, 0, 0); dlclose(hw); if (!round) { t->dispatcher(t, effClose, 0, 0, 0, 0); dlclose(ht); } ok(true, "closed and unloaded");
    }
    puts(bad ? "FAILED" : "PASSED"); return bad;
}
