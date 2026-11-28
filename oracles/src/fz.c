/* own mutational fuzzer: dlopen N expat libs, run every mutated case in a forked child per lib per feed-mode */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/resource.h>
typedef void* P;
typedef struct { int ok; int code; unsigned long line, col; uint64_t h; } Res;
typedef struct { void *h; char *name; int asan;
  P (*create)(const char*); P (*createns)(const char*, char);
  void (*free)(P); int (*parse)(P,const char*,int,int); int (*err)(P);
  unsigned long (*ln)(P), (*cl)(P);
  void (*uda)(P,void*);
  void (*seh)(P,void*,void*), (*sch)(P,void*), (*scm)(P,void*), (*spi)(P,void*), (*sdt)(P,void*,void*), (*sed)(P,void*),
       (*scd)(P,void*,void*), (*sdef)(P,void*), (*snd)(P,void*), (*sue)(P,void*);
  int (*spe)(P,int);
} Lib;
/* ---- rng ---- */
static uint64_t rs;
static uint64_t rnd(void){ rs^=rs<<13; rs^=rs>>7; rs^=rs<<17; return rs; }
static uint32_t R(uint32_t n){ return n? (uint32_t)(rnd()%n):0; }
/* ---- event hashing ---- */
static uint64_t H; static unsigned char *cd; static size_t cdn, cdcap; static P CP; static Lib *CL;
static void hb(const void*p,size_t n){ const unsigned char*s=p; for(size_t i=0;i<n;i++){ H^=s[i]; H*=1099511628211ULL; } }
static void flush(void){ if(cdn){ hb("T",1); hb(cd,cdn); cdn=0; } }
static void ev(char c,const char*a,const char*b){ flush(); hb(&c,1); if(a) hb(a,strlen(a)); hb("|",1); if(b) hb(b,strlen(b)); hb("\n",1); }
static void h_start(void*u,const char*n,const char**a){ ev('S',n,0); for(;*a;a+=2) ev('a',a[0],a[1]); }
static void h_end(void*u,const char*n){ ev('E',n,0); }
static void h_cd(void*u,const char*s,int l){ if(cdn+l>cdcap){ cdcap=(cdn+l)*2+64; cd=realloc(cd,cdcap);} memcpy(cd+cdn,s,l); cdn+=l; }
static void h_cm(void*u,const char*s){ ev('C',s,0); }
static void h_pi(void*u,const char*t,const char*d){ ev('P',t,d); }
static void h_sdt(void*u,const char*n,const char*s,const char*p,int i){ ev('D',n,s); ev('d',p,0); }
static void h_ent(void*u,const char*n,int pe,const char*v,int vl,const char*b,const char*s,const char*p,const char*nn){ { char*t=0; if(v){ t=malloc(vl+1); memcpy(t,v,vl); t[vl]=0; } ev('N',n,t?t:s); free(t); } }
static void h_cds(void*u){ ev('[',0,0);} static void h_cde(void*u){ ev(']',0,0);} 
static void h_def(void*u,const char*s,int l){ flush(); hb("F",1); hb(s,l); }
static void h_not(void*u,const char*n,const char*b,const char*s,const char*p){ ev('n',n,s); }
static void h_ue(void*u,const char*n,const char*b,const char*s,const char*p,const char*nn){ ev('u',n,nn); }
static void h_e2(void*u,const char*n){}
#define SYM(f,s) L->f=dlsym(L->h,s); if(!L->f){ fprintf(stderr,"missing %s in %s\n",s,L->name); exit(2);} 
static void load(Lib*L,const char*path){
  L->name=strdup(path); L->h=dlopen(path,RTLD_NOW|RTLD_LOCAL); if(!L->h){fprintf(stderr,"dlopen %s: %s\n",path,dlerror());exit(2);}
  SYM(create,"XML_ParserCreate") SYM(createns,"XML_ParserCreateNS") SYM(free,"XML_ParserFree") SYM(parse,"XML_Parse") SYM(err,"XML_GetErrorCode")
  SYM(ln,"XML_GetCurrentLineNumber") SYM(cl,"XML_GetCurrentColumnNumber") SYM(uda,"XML_SetUserData")
  SYM(seh,"XML_SetElementHandler") SYM(sch,"XML_SetCharacterDataHandler") SYM(scm,"XML_SetCommentHandler") SYM(spi,"XML_SetProcessingInstructionHandler")
  SYM(sdt,"XML_SetDoctypeDeclHandler") SYM(sed,"XML_SetEntityDeclHandler") SYM(scd,"XML_SetCdataSectionHandler") SYM(sdef,"XML_SetDefaultHandler")
  SYM(snd,"XML_SetNotationDeclHandler") SYM(sue,"XML_SetUnparsedEntityDeclHandler") SYM(spe,"XML_SetParamEntityParsing")
}
/* ---- seeds ---- */
typedef struct { unsigned char*d; size_t n; } Seed;
static Seed *seeds; static int nseeds, capseeds;
static void addseed(const char*p){ struct stat st; if(stat(p,&st)||!S_ISREG(st.st_mode)||st.st_size>100000) return; FILE*f=fopen(p,"rb"); if(!f) return;
  unsigned char*b=malloc(st.st_size+1); size_t n=fread(b,1,st.st_size,f); fclose(f); if(nseeds==capseeds){capseeds=capseeds?capseeds*2:1024; seeds=realloc(seeds,capseeds*sizeof(Seed));} seeds[nseeds].d=b; seeds[nseeds].n=n; nseeds++; }
static void walk(const char*d){ DIR*D=opendir(d); if(!D) return; struct dirent*e; while((e=readdir(D))){ if(e->d_name[0]=='.') continue; char p[4096]; snprintf(p,sizeof p,"%s/%s",d,e->d_name); struct stat st; if(stat(p,&st)) continue; if(S_ISDIR(st.st_mode)) walk(p); else addseed(p);} closedir(D); }
/* ---- mutation ---- */
static const char *frag[]={"<",">","&",";","\"","'","=","/","?","!","-","--","[","]","]]>","%","#","<!--","-->","<![CDATA[","<!DOCTYPE a [","<!ENTITY ","<!ENTITY % ","<!ELEMENT ","<!ATTLIST ","<?pi ","<?xml version=\"1.0\"?>","<?xml version='1.1' encoding='UTF-8'?>","xmlns:","xmlns=","xml:","<a>","</a>","&amp;","&lt;","&#0;","&#x0;","&#x10FFFF;","&#xD800;","&#x110000;","&#65;","&#xFFFE;","&e;","&foo;","%pe;","%e;","&#","&#x","SYSTEM \"x\"","PUBLIC \"a\" \"b\"","NDATA n","\xef\xbb\xbf","\xfe\xff","\xff\xfe","\xc0\x80","\xed\xa0\x80","\xf4\x90\x80\x80","\xe2\x80\xa8","\r","\n","\r\n","\n\r","\t"," ","\0","\x0b","\x1f",":","a:b","xmlns:a=\"u\"","xml:lang","encoding=\"UTF-16\"","standalone=\"yes\""};
#define NF (int)(sizeof frag/sizeof *frag)
static const int fl[]={1,1,1,1,1,1,1,1,1,1,1,2,1,1,3,1,1,4,3,9,13,9,11,10,10,6,21,40,5,3,4,4,5,3,5,5,4,6,4,4,6,4,3,4,3,4,2,3,3,1,3,0};
static int fragLen(int i){ /* computed to allow embedded NULs */
  static const char*zero[]={"\0"}; if(frag[i][0]==0) return 1; return (int)strlen(frag[i]); }
static unsigned char *mut(Seed*s,size_t*outn,int*nmut){
  size_t cap=s->n+4096, n=s->n; unsigned char*b=malloc(cap*2+1024); memcpy(b,s->d,n); cap=cap*2+1024;
  int k=1+R(4); if(R(10)==0) k+=R(20); *nmut=k;
  for(int m=0;m<k;m++){
    int t=R(10); if(n+64>cap){ cap=cap*2; b=realloc(b,cap); }
    switch(t){
    case 0: if(n){ size_t p=R(n); b[p]^=1<<R(8);} break;
    case 1: if(n){ b[R(n)]=R(256);} break;
    case 2: case 3: case 4: { int i=R(NF); int l=fragLen(i); size_t p=R(n+1); memmove(b+p+l,b+p,n-p); memcpy(b+p,frag[i],l); n+=l; } break;
    case 5: { /* CR/LF/CRLF insert, maybe several */ int c=1+R(3); for(int j=0;j<c;j++){ const char*e[]={"\r","\n","\r\n"}; int x=R(3); int l=x==2?2:1; size_t p=R(n+1); memmove(b+p+l,b+p,n-p); memcpy(b+p,e[x],l); n+=l; } } break;
    case 6: { /* BOM at start or mid */ const char*bm[]={"\xef\xbb\xbf","\xfe\xff","\xff\xfe"}; int x=R(3); int l=x?2:3; size_t p=R(2)?0:R(n+1); memmove(b+p+l,b+p,n-p); memcpy(b+p,bm[x],l); n+=l; } break;
    case 7: if(n>1){ size_t p=R(n), l=1+R(n-p>32?32:n-p); memmove(b+p,b+p+l,n-p-l); n-=l; } break;
    case 8: if(n>1){ size_t p=R(n), l=1+R(n-p>64?64:n-p); size_t q=R(n+1); if(n+l+8>cap){cap=cap*2;b=realloc(b,cap);} unsigned char tmp[64]; memcpy(tmp,b+p,l); memmove(b+q+l,b+q,n-q); memcpy(b+q,tmp,l); n+=l; } break;
    case 9: if(n>2 && R(3)==0) n=R(n); break; /* truncate */
    }
  }
  *outn=n; return b;
}
/* ---- run one parse in child ---- */
typedef struct { int nsplit; size_t sp[64]; } Plan;
static void run(Lib*L,unsigned char*b,size_t n,Plan*pl,int opts,int fd,int mode){
  alarm(2);
  CL=L; P p= (opts&1)? L->createns(0,'|') : L->create(0); H=1469598103934665603ULL; cdn=0;
  L->seh(p,h_start,h_end); L->sch(p,h_cd); L->scm(p,h_cm); L->spi(p,h_pi); L->sdt(p,h_sdt,h_e2); L->sed(p,h_ent); L->scd(p,h_cds,h_cde); L->snd(p,h_not); L->sue(p,h_ue);
  if(opts&2) L->sdef(p,h_def);
  if(opts&4) L->spe(p,2); /* UNLESS_STANDALONE */
  CP=p; int st=1;
  if(mode==0){ st=L->parse(p,(const char*)b,(int)n,1); }
  else { size_t o=0; for(int i=0;i<pl->nsplit&&st==1;i++){ size_t e=pl->sp[i]; if(e>n)e=n; if(e<o)continue; st=L->parse(p,(const char*)b+o,(int)(e-o),0); o=e; }
         if(st==1) st=L->parse(p,(const char*)b+o,(int)(n-o),1); }
  flush(); Res r; r.ok=st==1; r.code=L->err(p); r.line=L->ln(p); r.col=L->cl(p); r.h=H;
  if(write(fd,&r,sizeof r)!=sizeof r) _exit(3);
  _exit(0);
}
/* result classification: 0 ok-result, 1 crash(signal), 2 timeout */
typedef struct { int kind; int sig; Res r; } Out;
static Out spawn(Lib*L,unsigned char*b,size_t n,Plan*pl,int opts,int mode,long ci,FILE*errf){
  int fd[2]; if(pipe(fd)){perror("pipe");exit(2);} fflush(NULL);
  pid_t pid=fork(); if(pid==0){ close(fd[0]); dup2(fileno(errf),2); fprintf(stderr,"@@CASE %ld %s mode%d\n",ci,L->name,mode); fflush(stderr); run(L,b,n,pl,opts,fd[1],mode); _exit(4);} 
  close(fd[1]); Out o; memset(&o,0,sizeof o); int got=0; char*bp=(char*)&o.r; ssize_t k; while((k=read(fd[0],bp+got,sizeof(Res)-got))>0) got+=k; close(fd[0]);
  int status; waitpid(pid,&status,0);
  if(WIFSIGNALED(status)){ o.sig=WTERMSIG(status); o.kind=o.sig==SIGALRM?2:1; }
  else if(WEXITSTATUS(status)!=0||got!=sizeof(Res)){ o.kind=1; o.sig=100+WEXITSTATUS(status); }
  return o;
}
int main(int argc,char**argv){
  if(argc<7){ fprintf(stderr,"usage: fz seeddir seed secs outprefix asanflags lib1.so lib2.so ...\n"); return 2; }
  walk(argv[1]); uint64_t seed=strtoull(argv[2],0,10); int secs=atoi(argv[3]); const char*pre=argv[4]; const char*asanmask=argv[5];
  int nl=argc-6; Lib*libs=calloc(nl,sizeof(Lib)); for(int i=0;i<nl;i++){ load(&libs[i],argv[6+i]); libs[i].asan=asanmask[i]=='1'; }
  char fn[512]; snprintf(fn,sizeof fn,"%s.log",pre); FILE*lg=fopen(fn,"w"); snprintf(fn,sizeof fn,"%s.err",pre); FILE*ef=fopen(fn,"w"); 
  fprintf(stderr,"seeds=%d libs=%d\n",nseeds,nl); time_t t0=time(0); long ci=0;
  /* log: ci seedidx opts nsplit | per lib: mode0 kind/sig ok code line col hash | mode1 ... ; cases dumped to cases dir when saved */
  while(time(0)-t0<secs){
    rs=(seed*0x9E3779B97F4A7C15ULL)^((uint64_t)(ci+1)*0xD1B3A5C7F3E94B27ULL); if(!rs) rs=1; for(int i=0;i<4;i++) rnd();
    int si=R(nseeds); size_t n; int nm; unsigned char*b=mut(&seeds[si],&n,&nm);
    int opts=0; if(R(4)==0) opts|=1; if(R(5)==0) opts|=2; if(R(2)==0) opts|=4;
    Plan pl; memset(&pl,0,sizeof pl); int c=R(10); if(c<5) pl.nsplit=1+R(6); else if(c<7) pl.nsplit=R(2)?2:3; else if(c<8){ pl.nsplit=n>63?63:(int)n; } else pl.nsplit=1+R(3);
    if(c==7) for(int i=0;i<pl.nsplit;i++) pl.sp[i]=i+1; else { for(int i=0;i<pl.nsplit;i++) pl.sp[i]=n?R(n+1):0; for(int i=1;i<pl.nsplit;i++) for(int j=i;j>0&&pl.sp[j]<pl.sp[j-1];j--){ size_t t=pl.sp[j]; pl.sp[j]=pl.sp[j-1]; pl.sp[j-1]=t; } }
    fprintf(lg,"%ld %d %d %d %zu",ci,si,opts,pl.nsplit,n);
    for(int l=0;l<nl;l++) for(int mode=0;mode<2;mode++){ Out o=spawn(&libs[l],b,n,&pl,opts,mode,ci,ef);
      if(o.kind){ fprintf(lg," |K%d:%d",o.kind,o.sig); char cf[600]; snprintf(cf,sizeof cf,"%s.case%ld.l%d.m%d.k%d",pre,ci,l,mode,o.kind); FILE*cfh=fopen(cf,"wb"); if(cfh){ fwrite(b,1,n,cfh); fclose(cfh);} snprintf(cf,sizeof cf,"%s.case%ld.l%d.m%d.k%d.plan",pre,ci,l,mode,o.kind); cfh=fopen(cf,"w"); if(cfh){ fprintf(cfh,"opts=%d nsplit=%d",opts,pl.nsplit); for(int z=0;z<pl.nsplit;z++) fprintf(cfh," %zu",pl.sp[z]); fprintf(cfh,"\n"); fclose(cfh);} } else fprintf(lg," |%d:%d:%lu:%lu:%016llx",o.r.ok,o.r.code,o.r.line,o.r.col,(unsigned long long)o.r.h); }
    fprintf(lg,"\n");
    /* save every case that crashes/times out anywhere; keep the rest regenerable from (seed,ci) */
    { int anyk=0; const char*q=0; (void)q; /* crash/timeout save */
      /* re-scan: cheap check via log tail */ }
    if(getenv("FZ_DUMPALL")||0){}
    free(b); ci++; if(ci%200==0){ fflush(lg); fflush(ef);} 
  }
  fflush(lg); fprintf(stderr,"done cases=%ld\n",ci); return 0;
}
