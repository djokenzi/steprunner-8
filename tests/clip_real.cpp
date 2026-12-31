// Compiled with the SDK's compiler, like the plugin (2.11.0 crashed the MPC because this test was not).
// mpc_clip.h against the real MPC 3.10.1.12 program, parts of which are RUN: its sorting of events and its command that changes many at once.
#include "mpc_clip.h"
#include <cstdarg>
#include <elf.h>
#include <random>
#include <sys/mman.h>
using mt::U; static int bad = 0; static void ok(bool b, const char *s) { printf("%s %s\n", b ? "ok  " : "FAIL", s); bad += !b; } static void say(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
static void none() { puts("a library function that is not here was called"); abort(); }
/* bytes 12..15 are never filled in by the MPC */ static bool same56(const mc::Event &a, const mc::Event &b) { return !memcmp(&a, &b, 12) && !memcmp((const char *)&a + 16, (const char *)&b + 16, 40); }
/* where the MPC would carry a command out: what is in it */
static const mc::Events *wantTake, *wantAdd; static const char *wantName; static int caught = 0, wrong = 0; static bool named;
static bool sound(U h) { struct R { static int go(U n, U up, bool red) { if (!n) return 1; const U c = mt::rd(n) & 255; if (mt::rd(n + 4) != up || (red && !c)) return -1; const int l = go(mt::rd(n + 8), n, !c), r = go(mt::rd(n + 12), n, !c); return l < 0 || l != r ? -1 : l + (int)c; } }; const U root = mt::rd(h + 4); return !root || ((mt::rd(root) & 255) == 1 && R::go(root, h, false) > 0); }   // red and black as they have to be
static int carryOut(void *, mc::Ptr *cmd) { caught++; int sets = 0; for (U o = 0; o < 0x88; o += 4) { const U h = cmd->p + o; named |= mt::rd(h) && !strcmp(mt::cstr(mt::rd(h), 96).c_str(), wantName); }
    for (const mc::Events *w : {wantTake, wantAdd}) { bool hit = false; for (U o = 0; o + 20 <= 0x88 && !hit; o += 4) { const U h = cmd->p + o, root = mt::rd(h + 4); if (mt::rd(h + 16) != w->size() || (w->size() ? root < 4096 || mt::rd(root + 4) != h : root != 0 || mt::rd(h + 8) != h)) continue; mc::Events y; if (!mc::readList(h - 0x34, y) || y.size() != w->size()) continue; hit = sound(h); auto a = y.begin(); for (auto b = w->begin(); hit && b != w->end(); ++a, ++b) hit = same56(*a, *b); } sets += hit; }
    wrong += sets != 2; return 0; }
static int marks = 0, starts = 0, markRow = -1; static U markTrack = 0, markSched = 0; static bool gotMark(U s, U t, int r) { marks++; markSched = s; markTrack = t; markRow = r; return true; } static void gotStart(U) { starts++; } static int stopped(U) { return 0; } static int noManage(int, U *, U *) { return 0; }
int main(int, char **v)
{
    setvbuf(stdout, 0, _IONBF, 0); dlopen("libstdc++.so.6", RTLD_NOW | RTLD_GLOBAL);   // the MPC's own library
    int fd = open(v[1], O_RDONLY); Elf32_Ehdr eh; Elf32_Phdr ph[16]; if (pread(fd, &eh, sizeof eh, 0) < 0 || pread(fd, ph, sizeof ph, eh.e_phoff) < 0) return 9;
    U size = 0; for (int i = 0; i < eh.e_phnum; i++) if (ph[i].p_type == PT_LOAD) size = std::max<U>(size, ph[i].p_vaddr + ph[i].p_memsz);
    char *B = (char *)mmap(0, size + 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); mt::Exe e; e.base = (U)B; U dyn = 0;
    for (int i = 0; i < eh.e_phnum; i++) { auto &p = ph[i]; if (p.p_type == PT_DYNAMIC) dyn = (U)B + p.p_vaddr; if (p.p_type != PT_LOAD) continue; const U s = p.p_vaddr & ~4095u;
        mmap(B + s, p.p_vaddr + p.p_memsz - s, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0); if (pread(fd, B + p.p_vaddr, p.p_filesz, p.p_offset) < 0) return 9; e.seg.push_back({(U)B + p.p_vaddr, (U)B + p.p_vaddr + p.p_memsz, (p.p_flags & PF_X) != 0}); }
    U rel = 0, relsz = 0, plt = 0, pltsz = 0, sym = 0, str = 0; for (Elf32_Dyn *d = (Elf32_Dyn *)dyn; d->d_tag; ++d) switch (d->d_tag) { case DT_REL: rel = d->d_un.d_ptr; break; case DT_RELSZ: relsz = d->d_un.d_val; break; case DT_JMPREL: plt = d->d_un.d_ptr; break; case DT_PLTRELSZ: pltsz = d->d_un.d_val; break; case DT_SYMTAB: sym = d->d_un.d_ptr; break; case DT_STRTAB: str = d->d_un.d_ptr; break; }
    int have = 0, miss = 0; auto fix = [&](U a, U n) { for (U i = 0; i < n; i += 8) { Elf32_Rel *r = (Elf32_Rel *)(B + a + i); U *w = (U *)(B + r->r_offset); const int t = r->r_info & 255; if (t == 23) *w += (U)B; else if (t == 21 || t == 22 || t == 2) { Elf32_Sym *y = (Elf32_Sym *)(B + sym) + (r->r_info >> 8); void *p = y->st_shndx ? (void *)(B + y->st_value) : dlsym(RTLD_DEFAULT, B + str + y->st_name); have += p != 0; miss += !p; *w = (t == 2 ? *w : 0) + (p ? (U)p : t == 22 ? (U)&none : 0); } } };
    fix(rel, relsz); fix(plt, pltsz); printf("library functions: %d linked, %d not\n", have, miss);
    mprotect(B, size, PROT_READ | PROT_WRITE | PROT_EXEC); *(uint32_t *)(B + 0x1606ea4) = 0xe51ff004; *(uint32_t *)(B + 0x1606ea8) = (uint32_t)&carryOut; __builtin___clear_cache(B + 0x1606ea4, B + 0x1606eac);   // the dispatcher: carryOut() above
    e.ok = true; e.version = "3.10.1.12 test"; std::atomic<bool> quit{false}; mt::World w; w.exe = e; w.trackVt = mt::findVtable(e, "5Track", quit);
    mc::Clips c = mc::find(w, quit, say); printf("%s\n", c.why.c_str()); ok((U)c.f.modify - e.base == 0x1ac7a64 && c.f.lenBars == 0x100, "the bulk command and the length of a sequence");
    // launching and arming, by the MPC's code: its task goes through its own queue; what the task would do is caught
    ok(c.f.launch && c.f.remove && (U)c.f.mark - e.base == 0x1fdb520, "launch, delete and mark"); {
        alignas(8) static U ln[256], own[256], sq[512], sc[64], node[64], tv[4], trk[1], prop[64], pvt[8]; static U ring[8 * 40]; ln[0x34 / 4] = 1; ln[0x48 / 4] = 8; tv[1] = (U)trk; tv[2] = (U)(trk + 1); trk[0] = 0x12340; ln[0x1bc / 4] = (U)tv; ln[0x154 / 4] = (U)own; ln[0x1a8 / 4] = (U)sq; sq[0x3f4 / 4] = (U)sc; sc[0xa0 / 4] = (U)node; node[0] = (U)&sc[0xa0 / 4]; node[0x88 / 4] = trk[0]; node[0x58 / 4] = 7;
        U *q = &own[0x100 / 4]; q[0] = 8; q[7] = (U)ring; for (int i = 0; i < 8; i++) { ring[i * 40] = 0; ring[i * 40 + 1] = (U)&noManage; } static pthread_mutexattr_t ma; pthread_mutexattr_init(&ma); pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init((pthread_mutex_t *)&own[0x128 / 4], &ma);
        auto hook = [&](U at, U to) { *(uint32_t *)(B + at) = 0xe51ff004; *(uint32_t *)(B + at + 4) = to; __builtin___clear_cache(B + at, B + at + 8); }; hook(0x1fdb520, (U)&gotMark); hook(0x200b86c, (U)&gotStart); sq[0x400 / 4] = (U)prop; prop[0] = (U)pvt; pvt[3] = (U)&stopped; const mc::Watch see = mc::watch(c.f, (U)ln, trk[0]); ok(see.row() == 7, "the row a track plays now");
        auto pop = [&](int i) { mc::Task *t = (mc::Task *)&ring[i * 40]; printf("   place %d: state %x, belongs to %d\n", i, ring[i * 40 + 38] & 3, (ring[i * 40 + 38] & ~3u) == (((U)ln + 0x154) & ~3u)); t->run(t->st); t->manage(1, t->st, nullptr); };
        c.f.launch((U)ln, 0, 3); ok(ln[0x158 / 4] == 1 && !marks, "launch only leaves a task"); pop(0); ok(marks == 1 && markRow == 3 && markTrack == trk[0] && markSched == (U)sc && starts == 1 && !ln[0x158 / 4], "which marks the row and starts the MPC");
        ok(mc::arm(c.f, (U)ln, trk[0], 5) && ln[0x158 / 4] == 1 && marks == 1, "arm leaves a task in the same queue"); pop(1); ok(marks == 2 && markRow == 5 && markTrack == trk[0] && markSched == (U)sc && starts == 1 && !ln[0x158 / 4], "which marks the row and does not start the MPC"); ok(!pthread_mutex_trylock((pthread_mutex_t *)&own[0x128 / 4]), "the queue is not left locked"); }
    // the MPC sorts, we sort
    std::mt19937 g(5); std::vector<mc::Event> in; for (int i = 0; i < 1500; i++) { const int64_t at = (int64_t)(g() % 40) * 240; if (g() % 3) in.push_back(mc::noteEvent(at, (int)(g() % 90), .1f + (g() % 9) * .1f, 120 + g() % 5)); else in.push_back(mc::autoEvent(at, (int)(g() % 128), 500 + (int)(g() % 3), (g() % 11) * .1f)); }
    mc::Events mine, theirs; typedef void (*Ins)(void *, const mc::Event *); alignas(8) uint32_t list[24] = {}; list[15] = list[16] = (uint32_t)&list[13]; for (auto &x : in) { mine.insert(x); ((Ins)(e.base + 0x117e6dc))(&list[12], &x); }   // an empty list of the MPC's, filled by the MPC
    ok(mc::readList((U)list, theirs) && theirs.size() == in.size() && sound((U)&list[13]), "a list the MPC has filled is read"); int diff = 0; for (auto a = mine.begin(), b = theirs.begin(); a != mine.end() && b != theirs.end(); ++a, ++b) diff += !same56(*a, *b); printf("   %d events, %d in another place\n", (int)mine.size(), diff); ok(!diff, "1500 events: our order is the MPC's"); list[17]++; ok(!mc::readList((U)list, theirs), "a list that does not add up is refused");
    // the command, run by the MPC's code, for lists of many sizes
    U helper[64] = {}, man[64] = {}; static U current[64] = {}; helper[5] = (U)current; /* + 0x5c: no program */ helper[12] = (U)man; wantName = "Print StepRunner-8"; int runs = 0;
    for (int n = 0; n < 330; n++) { const int size = n < 300 ? n : n * 37; mc::Events take, add; for (int i = 0; i < size; i++) add.insert(i % 3 ? mc::noteEvent(i / 3 * 60, 36 + i % 7, .7f, 50) : mc::autoEvent(i * 20, 36, 517 + i % 4, .3f)); for (int i = 0; i < (n * 7) % 90; i++) take.insert(mc::noteEvent(i * 240, 36, .5f, 100)); if (take.empty() && add.empty()) continue; wantTake = &take; wantAdd = &add; const int was = caught; const bool r = mc::change(c.f, (U)helper, (U)list, take, add, wantName); if (!r || caught != was + 1) wrong++; runs++; }
    printf("   %d commands, %d wrong\n", runs, wrong); ok(runs > 320 && !wrong, "each holds what to take away and what to add, event by event, in a sound tree"); ok(named, "and the name for UNDO");
    puts(bad ? "FAILED" : "PASSED"); return bad;
}
