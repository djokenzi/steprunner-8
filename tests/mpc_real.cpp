// The class lookup of mpc_tracks.h on the real MPC program (mapped, never run), with objects made of its real function tables.
#include "mpc_targets.h"
#include <elf.h>
#include <sys/mman.h>
using mt::U; static int bad = 0; static void ok(bool b, const char *s) { printf("%s %s\n", b ? "ok  " : "FAIL", s); bad += !b; }
int main(int, char **v)
{
    int fd = open(v[1], O_RDONLY); Elf32_Ehdr eh; Elf32_Phdr ph[16]; if (pread(fd, &eh, sizeof eh, 0) < 0 || pread(fd, ph, sizeof ph, eh.e_phoff) < 0) return 9;
    U size = 0; for (int i = 0; i < eh.e_phnum; i++) if (ph[i].p_type == PT_LOAD) size = std::max<U>(size, ph[i].p_vaddr + ph[i].p_memsz);
    char *B = (char *)mmap(0, size + 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); mt::Exe e; e.base = (U)B; U dyn = 0;
    for (int i = 0; i < eh.e_phnum; i++) { auto &p = ph[i]; if (p.p_type == PT_DYNAMIC) dyn = (U)B + p.p_vaddr; if (p.p_type != PT_LOAD) continue; const U s = p.p_vaddr & ~4095u;
        mmap(B + s, p.p_vaddr + p.p_memsz - s, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0); if (pread(fd, B + p.p_vaddr, p.p_filesz, p.p_offset) < 0) return 9; e.seg.push_back({(U)B + p.p_vaddr, (U)B + p.p_vaddr + p.p_memsz, (p.p_flags & PF_X) != 0}); }
    U rel = 0, relsz = 0; for (Elf32_Dyn *d = (Elf32_Dyn *)dyn; d->d_tag; ++d) { if (d->d_tag == DT_REL) rel = d->d_un.d_ptr; if (d->d_tag == DT_RELSZ) relsz = d->d_un.d_val; }
    for (U i = 0; i < relsz; i += 8) { Elf32_Rel *r = (Elf32_Rel *)(B + rel + i); if ((r->r_info & 255) == 23) *(U *)(B + r->r_offset) += (U)B; }
    mprotect(B, size, PROT_READ); e.ok = true; e.version = "3.10.1.12 test"; std::atomic<bool> quit{false};
    timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
    const U T = mt::findVtable(e, "5Track", quit), D = mt::findVtable(e, "11DrumProgram", quit), K = mt::findVtable(e, "15KeygroupProgram", quit), P = mt::findVtable(e, "13PluginProgram", quit), M = mt::findVtable(e, "19MasterOutputProgram", quit);
    clock_gettime(CLOCK_MONOTONIC, &b); printf("tables %x %x %x %x %x, %ld ms\n", T - e.base, D - e.base, K - e.base, P - e.base, M - e.base, (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000);
    ok(T - e.base == 0x6ea28c8 && D - e.base == 0x6e9e648 && K - e.base == 0x6e9eea0 && P - e.base == 0x6ea0488 && M, "function tables as read by hand");
    auto off = [&](U vt, const char *n) { return mt::baseOff(e, mt::rd(vt - 4), n); };
    for (U x : {D, K, P}) ok(off(x, "27AutomationParameterSettable") == 3808 && off(x, "12MidiPlayable") == 3832 && off(x, "10Renderable") == 60, "base classes at 3808, 3832, 60");
    ok(off(T, "8Muteable") == 276 && off(T, "5Named") == 1088 && off(T, "12MidiPlayable") == -1, "Track: Muteable 276, Named 1088, not MidiPlayable");
    // secondary tables: found by their offset-to-top
    auto sub = [&](U vt, long o) -> U { const U ti = mt::rd(vt - 4); for (auto &s : e.seg) if (!s.x) for (U p = s.a; p + 12 < s.b; p += 4) if (*(U *)(p + 4) == ti && *(int *)p == -o) return p + 8; return 0; };
    static char *keep[8]; U *list = (U *)malloc(5 * 4); int n = 0; const U vt[5] = {D, P, K, D, M};
    for (U x : vt) { char *t = (char *)calloc(1, 4096), *p = (char *)calloc(1, 16384); keep[n] = p; *(U *)t = T; *(U *)(t + 276) = sub(T, 276); *(U *)(t + 1608) = (U)p; *(const char **)(t + 1128) = n == 0 ? "Kit" : "Other"; *(U *)p = x; for (long o : {60, 3808, 3832}) if (x != M) *(U *)(p + o) = sub(x, o); list[n++] = (U)t; }
    mt::World w = mt::scan(quit, &e); printf("%s; %d objects, program at %ld, %d tracks\n", w.why.c_str(), w.objects, w.progOff, (int)w.t.size());
    ok(w.objects == 5 && w.progOff == 1608 && w.t.size() == 4, "all tracks found, in order, without the main output");
    if (w.t.size() == 4) { ok(w.t[0].kind == mt::Drum && w.t[1].kind == mt::Plugin && w.t[2].kind == mt::Keygroup && w.t[0].name == "Kit", "their kinds and names");
        ok(mt::slot(e, w.t[0].aps, 2) - e.base == 0x290a3d8 && mt::slot(e, w.t[0].aps, 4) - e.base == 0x2909ee0, "drum set / get"); ok(mt::slot(e, w.t[0].midi, 2) - e.base == 0x28a7f94 && mt::slot(e, w.t[0].midi, 3) - e.base == 0x28a2d0c, "drum note on / off");
        ok(mt::slot(e, w.t[1].midi, 2) - e.base == 0x28fbda4 && mt::slot(e, w.t[1].midi, 3) - e.base == 0x28fbcbc, "plugin note on / off"); for (auto &t : w.t) { const U r = mt::slot(e, t.render, 6); printf("   render %x\n", r - e.base); ok(r != 0, "render is real code"); } }
    if (w.t.size() == 4) { printf("   pad flag +0x%lx (plugin), %ld (drum)\n", mq::flagAt(w, w.t[1].prog), mq::flagAt(w, w.t[0].prog)); ok(mq::flagAt(w, w.t[1].prog) == 0x1c9c && mq::flagAt(w, w.t[0].prog) == -1, "the pad flag, read out of the real program"); }
    { const U f = mq::defaultsFn(e, quit); printf("   colour function %x\n", f - e.base); ok(f - e.base == 0x2896cf0, "the pad colour function, by its code"); }
    { mq::armFind(e, mt::rd(T - 4), quit); printf("   armed +0x%lx, monitor +0x%lx, %d callers, state %d\n", mq::arm.arm, mq::arm.mon, mq::arm.callers, (int)mq::arm.state); ok(mq::arm.state == 2 && mq::arm.arm == 0x494 && mq::arm.mon == 0x414 && mq::arm.callers == 5, "record arming of a track, out of the sequencer's code"); }
    { ok(w.shiftVt - e.base == 0x6deb62c, "the class that knows SHIFT"); uint32_t *o = (uint32_t *)calloc(1, 128), *s = (uint32_t *)calloc(1, 128); o[0] = w.shiftVt; s[0] = s[1] = s[3] = (uint32_t)o; o[7] = (uint32_t)s + 48; mt::World w2 = mt::scan(quit, &e); printf("   %s\n", mt::shift.why.c_str()); ok(mt::shift.at == (U)s + 48 && !mt::shiftDown(), "and SHIFT itself"); ((char *)s)[0x3f] = 1; ok(mt::shiftDown(), "held"); }
    puts(bad ? "FAILED" : "PASSED"); return bad;
}
