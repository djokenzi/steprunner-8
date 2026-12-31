// The MPC program's own pad colour function (mapped from a copy of 3.10.1.12), called the way StepRunner-8 calls it.
#include "mpc_targets.h"
#include <elf.h>
#include <signal.h>
#include <sys/mman.h>
#include <pthread.h>
using mt::U; static char *B;
extern "C" { static int nop(void*){return 0;} static int runNow(U *q, U *task, U key){ printf("  queued\n"); U fn=task[0], mgr=task[1]; printf("  task fn %x mgr %x args %x %x %x\n",fn-(U)B,mgr-(U)B,task[2],task[3],task[4]); // object: run it as the audio side would
   ((void(*)(U*))fn)(task+2); return 1; } static void fail(){ puts("stack check"); _exit(3);} }
static void jump(U at, void *to) { uint32_t *p=(uint32_t*)(B+at); p[0]=0xe51ff004; p[1]=(uint32_t)to; }
int main(int, char **v)
{
    setvbuf(stdout,0,_IONBF,0); int fd = open(v[1], O_RDONLY); Elf32_Ehdr eh; Elf32_Phdr ph[16]; if (pread(fd, &eh, sizeof eh, 0) < 0 || pread(fd, ph, sizeof ph, eh.e_phoff) < 0) return 9;
    U size = 0; for (int i = 0; i < eh.e_phnum; i++) if (ph[i].p_type == PT_LOAD) size = std::max<U>(size, ph[i].p_vaddr + ph[i].p_memsz);
    B = (char *)mmap(0, size + 4096, PROT_READ|PROT_WRITE|PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); U dyn=0;
    for (int i = 0; i < eh.e_phnum; i++) { auto &p = ph[i]; if (p.p_type == PT_DYNAMIC) dyn = (U)B + p.p_vaddr; if (p.p_type == PT_LOAD && pread(fd, B + p.p_vaddr, p.p_filesz, p.p_offset) < 0) return 9; }
    U rel=0,relsz=0,sym=0; for (Elf32_Dyn *d=(Elf32_Dyn*)dyn; d->d_tag; ++d) { if (d->d_tag==DT_REL) rel=d->d_un.d_ptr; if (d->d_tag==DT_RELSZ) relsz=d->d_un.d_val; if (d->d_tag==DT_SYMTAB) sym=d->d_un.d_ptr; }
    static U dummy[64]; for (U i=0;i<relsz;i+=8) { Elf32_Rel *r=(Elf32_Rel*)(B+rel+i); int t=r->r_info&255; U *w=(U*)(B+r->r_offset); if (t==23) *w+=(U)B; else if (t==21||t==2) { Elf32_Sym *s=(Elf32_Sym*)(B+sym)+(r->r_info>>8); *w = s->st_value ? s->st_value+(U)B : (U)dummy; } }
    jump(0x97bb58,(void*)nop); jump(0x97bb7c,(void*)nop); jump(0x2d71ba4,(void*)runNow); jump(0x2c323d4,(void*)fail); jump(0x2744bdc,(void*)nop); jump(0x28407b8,(void*)memcpy); jump(0x273fc20,(void*)nop); jump(0x273fe40,(void*)nop); jump(0x966464,(void*)nop); jump(0xe59940,(void*)+[](U*p,int v){printf("  universal=%d\n",v);}); jump(0x160ab6c,(void*)+[](U*p,int v){printf("  type=%d\n",v);}); signal(11,+[](int){puts("SEGV");_exit(1);});
    __builtin___clear_cache(B, B+size); // a plugin program
    // (the function itself is the MPC's; its locks, queue and listeners are stood in for)
    static char prog[0x4000]; static char q[0x400]; static U vt[16]; *(U*)prog=(U)vt; vt[6]=0; static auto mel=+[](char *p)->int{ return p[0x1c9c]^1; }; vt[6]=(U)mel; *(int*)(prog+0x1140)=3; prog[0x1c9c]=1; *(U*)(prog+0x40)=(U)q; *(int*)(prog+0x44)=5;
    static int src[128]; for(int i=0;i<128;i++) src[i]=(i+92)&127; ((void(*)(char*,int*))(B+0x273f3c0))(prog+0x115c,src); puts("made");
    int *nfp=(int*)(prog+0x1370), *pfn=(int*)(prog+0x1170), *col=(int*)(prog+0x1570+0x10c); printf("notes before:"); for(int i=0;i<12;i++) printf(" %d",nfp[i]); puts("");
    mt::Exe e; e.base=(U)B; for (int i=0;i<eh.e_phnum;i++) if (ph[i].p_type==PT_LOAD) e.seg.push_back({(U)B+ph[i].p_vaddr,(U)B+ph[i].p_vaddr+ph[i].p_memsz,(ph[i].p_flags&PF_X)!=0}); std::atomic<bool> quit{false};
    static U obj[600]; mq::Own o; o.fn=mq::defaultsFn(e,quit); o.w.trackVt=obj[0]=0x1234; o.w.progOff=1608; obj[402]=(U)prog; o.t.obj=(U)obj; o.t.prog=(U)prog; o.t.progVt=*(U*)prog;
    printf("map at %lx, fn %x\n", mq::noteMapAt((U)prog), o.fn-(U)B); int r=mq::drumLook(o); printf("first look %d, second %d\n", r, mq::drumLook(o));
    printf("notes after:"); for(int i=0;i<12;i++) printf(" %d",nfp[i]); bool inv=true; for(int i=0;i<128;i++) inv&=pfn[nfp[i]]==i; printf("  inverse %d\ncolours:",inv); for(int i=0;i<10;i++) printf(" %06x",col[i]); printf("\nrefs %d\n",*(int*)(prog+0x44));
}
