/* LD_PRELOAD malloc-failure shim: counts allocations while armed; fails the Nth; tracks live armed allocations.
   When it injects a failure it records the call stack in a MAP_SHARED page (survives the child aborting), so the
   parent (oom.c) can report WHICH allocation site aborted. Single-threaded use. */
#define _GNU_SOURCE
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <execinfo.h>
#include <sys/mman.h>
extern void *__libc_malloc(size_t); extern void *__libc_calloc(size_t,size_t); extern void *__libc_realloc(void*,size_t); extern void __libc_free(void*); extern void *__libc_memalign(size_t,size_t);
static volatile int armed; static long cnt, failat, live, fired, badfree; 
#define HS (1<<17)
static void *tab[HS];
static void tadd(void*p){ unsigned h=((uintptr_t)p>>4)*2654435761u; h&=HS-1; while(tab[h]&&tab[h]!=(void*)1) h=(h+1)&(HS-1); tab[h]=p; live++; }
static int tdel(void*p){ unsigned h=((uintptr_t)p>>4)*2654435761u; h&=HS-1; for(int i=0;i<HS;i++){ if(tab[h]==p){ tab[h]=(void*)1; live--; return 1;} if(!tab[h]) return 0; h=(h+1)&(HS-1);} return 0; }
void shim_arm(long n){ memset(tab,0,sizeof tab); cnt=0; failat=n; live=0; fired=0; armed=1; }
long shim_disarm(long*lv,long*fi){ armed=0; if(lv)*lv=live; if(fi)*fi=fired; return cnt; }
typedef struct { int nf; void *fr[48]; } SiteRec;
static SiteRec *site;
__attribute__((constructor)) static void shim_init(void){
  site=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0); void *w[4]; backtrace(w,4); /* warm the unwinder */ }
int shim_site(void **out,int max){ if(!site) return 0; int n=site->nf<max?site->nf:max; for(int i=0;i<n;i++) out[i]=site->fr[i]; return n; }
void shim_site_clear(void){ if(site) site->nf=0; }
static int gate(void){ if(!armed) return 1; cnt++;
  if(failat&&cnt==failat){ fired=1; if(site){ armed=0; site->nf=backtrace(site->fr,48); armed=1; } errno=ENOMEM; return 0;} return 1; }
void *malloc(size_t n){ if(!gate()) return 0; void*p=__libc_malloc(n); if(p&&armed) tadd(p); return p; }
void *calloc(size_t a,size_t b){ if(!gate()) return 0; void*p=__libc_calloc(a,b); if(p&&armed) tadd(p); return p; }
void *realloc(void*q,size_t n){ if(!gate()) return 0; int was=q&&armed&&tdel(q); void*p=__libc_realloc(q,n); if(p&&armed) tadd(p); else if(q&&was) tadd(q); return p; }
void free(void*p){ if(!p) return; if(armed) tdel(p); __libc_free(p); }
int posix_memalign(void**r,size_t al,size_t n){ if(!gate()) return ENOMEM; void*p=__libc_memalign(al,n); if(!p) return ENOMEM; if(armed) tadd(p); *r=p; return 0; }
void *aligned_alloc(size_t al,size_t n){ if(!gate()) return 0; void*p=__libc_memalign(al,n); if(p&&armed) tadd(p); return p; }
void *memalign(size_t al,size_t n){ return aligned_alloc(al,n); }
