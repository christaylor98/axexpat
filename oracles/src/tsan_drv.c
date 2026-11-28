/* Threaded oracle driver: N threads, each with its own parsers, over a corpus subset.
   differential: every (file, mode) result (verdict + event hash) must equal the single-threaded reference pass.
   OOM: per thread, XML_ParserCreate_MM with a thread-local "fail the Nth allocation" allocator for N = 1..K (stepped);
        outcome must be OK or NO_MEMORY, and the allocator's live count must be 0 after ParserFree.
   usage: tsan_drv NTHREADS ROUNDS LISTFILE [MAXFILES=300]      exit 1 on any mismatch (data races are reported by TSAN) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include <expat.h>
typedef struct { char *d; long n; } Buf;
static Buf *files; static int nf; static int nthreads, rounds;
static __thread uint64_t H; static __thread unsigned char *cd; static __thread size_t cdn, cdcap;
static void hb(const void *p, size_t n){ const unsigned char *s = p; for(size_t i=0;i<n;i++){ H^=s[i]; H*=1099511628211ULL; } }
static void flush(void){ if(cdn){ hb("T",1); hb(cd,cdn); cdn=0; } }
static void ev(char c,const char*a,const char*b){ flush(); hb(&c,1); if(a) hb(a,strlen(a)); hb("|",1); if(b) hb(b,strlen(b)); hb("\n",1); }
static void h_start(void*u,const char*n,const char**a){ ev('S',n,0); for(;*a;a+=2) ev('a',a[0],a[1]); }
static void h_end(void*u,const char*n){ ev('E',n,0); }
static void h_cd(void*u,const char*s,int l){ if(cdn+l>cdcap){ cdcap=(cdn+l)*2+64; cd=realloc(cd,cdcap);} memcpy(cd+cdn,s,l); cdn+=l; }
static void h_cm(void*u,const char*s){ ev('C',s,0); }
static void h_pi(void*u,const char*t,const char*d){ ev('P',t,d); }
static void h_def(void*u,const char*s,int l){ flush(); hb("F",1); hb(s,l); }
static __thread long cnt, failat, live;
static void *m_malloc(size_t n){ if(failat && ++cnt==failat) return NULL; else if(!failat) cnt++; void*p=malloc(n); if(p) live++; return p; }
static void *m_realloc(void*q,size_t n){ if(failat && ++cnt==failat) return NULL; else if(!failat) cnt++; void*p=realloc(q,n); if(p&&!q) live++; return p; }
static void m_free(void*p){ if(p){ live--; free(p);} }
typedef struct { int code; uint64_t h; } Res;
static Res parse(const Buf *b, int mode, int ns, int mm){
  XML_Memory_Handling_Suite ms={m_malloc,m_realloc,m_free};
  H=1469598103934665603ULL; cdn=0; Res r={-1,0};
  XML_Parser p = mm ? XML_ParserCreate_MM(NULL,&ms,ns?"|":NULL) : (ns?XML_ParserCreateNS(NULL,'|'):XML_ParserCreate(NULL));
  if(!p) return r;
  XML_SetElementHandler(p,h_start,h_end); XML_SetCharacterDataHandler(p,h_cd); XML_SetCommentHandler(p,h_cm);
  XML_SetProcessingInstructionHandler(p,h_pi); XML_SetDefaultHandler(p,h_def);
  int st;
  if(mode==0) st=XML_Parse(p,b->d,(int)b->n,1);
  else { st=1; for(long o=0;o<b->n&&st==1;o+=7){ long l=b->n-o<7?b->n-o:7; st=XML_Parse(p,b->d+o,(int)l,0);} if(st==1) st=XML_Parse(p,b->d,0,1); }
  flush(); r.code= st==XML_STATUS_OK?0:(int)XML_GetErrorCode(p); r.h=H; XML_ParserFree(p); return r;
}
static Res *ref;  /* [mode*nf + file] */
static long mism[64], oom_runs[64], oom_bad[64], runs[64];
#ifdef RACE_CONTROL
static volatile long race_ctl;   /* deliberate unsynchronised write: proves TSAN is live in this build */
#endif
static void *worker(void *arg){
  long t=(long)arg;
#ifdef RACE_CONTROL
  race_ctl++;
#endif
  for(int rd=0; rd<rounds; rd++) for(int i=(int)t; i<nf; i+=nthreads){
    int f=(i+rd*7)%nf;
    for(int mode=0;mode<2;mode++){ Res r=parse(&files[f],mode,0,0); runs[t]++; Res e=ref[mode*nf+f];
      if(r.code!=e.code||r.h!=e.h){ mism[t]++; fprintf(stderr,"MISMATCH thread=%ld file#%d mode=%d code %d vs ref %d\n",t,f,mode,r.code,e.code); } }
    if(files[f].n<4000 && (f%3)==0){  /* OOM sweep on small files, stepped to bound time */
      failat=0; cnt=0; live=0; parse(&files[f],0,0,1); long K=cnt;
      for(long N=1;N<=K;N+= (N<40?1:5)){ failat=N; cnt=0; live=0; Res r=parse(&files[f],0,0,1); oom_runs[t]++;
        if(r.code!=0 && r.code!=XML_ERROR_NO_MEMORY && r.code!=ref[f].code && r.code!=-1){ oom_bad[t]++; fprintf(stderr,"OOM-BAD thread=%ld file#%d N=%ld code=%d\n",t,f,N,r.code); }
        if(live!=0){ oom_bad[t]++; fprintf(stderr,"OOM-LEAK thread=%ld file#%d N=%ld live=%ld\n",t,f,N,live); } }
      failat=0; }
  }
  return NULL;
}
int main(int argc,char**argv){
  nthreads=atoi(argv[1]); rounds=atoi(argv[2]); int maxf=argc>4?atoi(argv[4]):300;
  FILE*lf=fopen(argv[3],"r"); char line[4096];
  while(nf<maxf && fgets(line,sizeof line,lf)){ line[strcspn(line,"\n")]=0; FILE*f=fopen(line,"rb"); if(!f) continue;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); if(n>150000){ fclose(f); continue; }
    files=realloc(files,(nf+1)*sizeof(Buf)); files[nf].d=malloc(n+1); files[nf].n=fread(files[nf].d,1,n,f); fclose(f); nf++; }
  ref=calloc(2*nf,sizeof(Res)); for(int m=0;m<2;m++) for(int i=0;i<nf;i++) ref[m*nf+i]=parse(&files[i],m,0,0);
  pthread_t th[64]; for(long t=0;t<nthreads;t++) pthread_create(&th[t],0,worker,(void*)t); for(int t=0;t<nthreads;t++) pthread_join(th[t],0);
  long M=0,R=0,O=0,B=0; for(int t=0;t<nthreads;t++){ M+=mism[t]; R+=runs[t]; O+=oom_runs[t]; B+=oom_bad[t]; }
  printf("tsan_drv: threads=%d files=%d parses=%ld mismatches=%ld oom_runs=%ld oom_bad=%ld\n",nthreads,nf,R,M,O,B);
  return (M||B)?1:0;
}
