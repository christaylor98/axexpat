/* OOM injection (ours vs C; Nth-failure sweep, MM allocator or LD_PRELOAD shim): custom XML_Memory_Handling_Suite failing the Nth allocation call (malloc or realloc).
   usage: oom file [ns]   -> prints "K=<allocs in a full parse>" then for N=1..K runs the parse in a forked child and prints a one-line classification summary */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <expat.h>
#include <dlfcn.h>
static int (*sh_site)(void**,int); static void (*sh_siteclr)(void);
static void (*sh_arm)(long); static long (*sh_dis)(long*,long*); static int shimmode;
static long cnt, failat; static long live, nalloc, nbadfree, fired;
#define HS (1<<16)
static void *tab[HS];
static void tadd(void*p){ unsigned h=((uintptr_t)p>>4)*2654435761u; h&=HS-1; while(tab[h]&&tab[h]!=(void*)1) h=(h+1)&(HS-1); tab[h]=p; }
static int tdel(void*p){ unsigned h=((uintptr_t)p>>4)*2654435761u; h&=HS-1; for(int i=0;i<HS;i++){ if(tab[h]==p){ tab[h]=(void*)1; return 1;} if(!tab[h]) return 0; h=(h+1)&(HS-1);} return 0; }
static void *m_malloc(size_t n){ cnt++; if(failat && cnt==failat){ fired=1; return NULL; } void*p=malloc(n); if(p){ tadd(p); live++; nalloc++; } return p; }
static void *m_realloc(void*q,size_t n){ cnt++; if(failat && cnt==failat){ fired=1; return NULL; }
  if(q){ if(!tdel(q)) nbadfree++; } void*p=realloc(q,n); if(p){ tadd(p); if(!q){ live++; nalloc++; } } else if(q){ /* realloc failed natively: q still live */ tadd(q);} else {} 
  if(!p&&q==NULL){} return p; }
static void m_free(void*p){ if(!p) return; if(!tdel(p)){ nbadfree++; return; } live--; free(p); }
static void S(void*u,const char*n,const char**a){} static void E(void*u,const char*n){} static void C(void*u,const char*s,int l){}
static void SD(void*u,const char*n,const char*s,const char*p,int i){} static void DD(void*u,const char*s,int l){}
static void ED(void*u,const char*n,int pe,const char*v,int vl,const char*b,const char*s,const char*p,const char*nn){}
static void AD(void*u,const char*e,const char*a,const char*t,const char*d,int r){}
static void EL(void*u,const char*n,XML_Content*m){ XML_FreeContentModel((XML_Parser)u,m); }
static XML_Parser PP; static void EDD(void*u){}
/* returns: 0 ok, else error code ; -1 parser create failed; -2 free path done */
static int doparse(const char*b,long n,int ns,int chunked){
  XML_Memory_Handling_Suite ms={m_malloc,m_realloc,m_free};
  XML_Parser p= shimmode? (ns?XML_ParserCreateNS(NULL,'|'):XML_ParserCreate(NULL)) : XML_ParserCreate_MM(NULL,&ms, ns?"|":NULL); if(!p) return -1; PP=p;
  XML_SetElementHandler(p,S,E); XML_SetCharacterDataHandler(p,C); XML_SetDoctypeDeclHandler(p,SD,EDD); XML_SetEntityDeclHandler(p,ED); XML_SetAttlistDeclHandler(p,AD);
  XML_SetDefaultHandler(p,DD); XML_SetParamEntityParsing(p,XML_PARAM_ENTITY_PARSING_UNLESS_STANDALONE);
  int st; if(!chunked) st=XML_Parse(p,b,n,1); else { st=1; for(long o=0;o<n&&st==1;o+=7){ long l=n-o<7?n-o:7; st=XML_Parse(p,b+o,l,0);} if(st==1) st=XML_Parse(p,b,0,1); }
  int code= st==XML_STATUS_OK?0:(int)XML_GetErrorCode(p);
  XML_ParserFree(p); return code;
}
int main(int argc,char**argv){
  FILE*f=fopen(argv[1],"rb"); fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); char*b=malloc(n+1); if(fread(b,1,n,f)!=(size_t)n) return 2; fclose(f);
  int ns=argc>2&&atoi(argv[2]); int chunked=argc>3&&atoi(argv[3]); long maxk= argc>4?atol(argv[4]):100000;
  sh_arm=dlsym(RTLD_DEFAULT,"shim_arm"); sh_dis=dlsym(RTLD_DEFAULT,"shim_disarm"); sh_site=dlsym(RTLD_DEFAULT,"shim_site"); sh_siteclr=dlsym(RTLD_DEFAULT,"shim_site_clear"); shimmode=getenv("OOM_SHIM")&&sh_arm;
  long K,base; if(shimmode){ doparse(b,n,ns,chunked); long lv0=0,fi0; sh_arm(0); base=doparse(b,n,ns,chunked); K=sh_dis(&lv0,&fi0); live=lv0; }
  else { cnt=0; failat=0; base=doparse(b,n,ns,chunked); K=cnt; }
  printf("file=%s base_code=%d K=%ld base_live_after_free=%ld badfree=%ld\n",argv[1],base,K,live,nbadfree); fflush(stdout);
  if(K>maxk) K=maxk;
  long c_nomem=0,c_other=0,c_okdesp=0,c_crash=0,c_leak=0,c_badfree=0,c_hang=0,c_nullparser=0,c_notfired=0; long ex_crash=0,ex_leak=0;
  for(long N=1;N<=K;N++){
    int fd[2]; if(pipe(fd)) return 3; if(sh_siteclr) sh_siteclr(); pid_t pid=fork();
    if(pid==0){ close(fd[0]); alarm(10); cnt=0; failat=N; live=0; nbadfree=0; fired=0; memset(tab,0,sizeof tab); int code; long slv=0,sfi=0; if(shimmode){ doparse(b,n,ns,chunked); sh_arm(N); code=doparse(b,n,ns,chunked); sh_dis(&slv,&sfi); live=slv; fired=sfi; } else code=doparse(b,n,ns,chunked);
      long r[5]={code,live,nbadfree,fired,0}; if(write(fd[1],r,sizeof r)!=sizeof r) _exit(3); _exit(0); }
    close(fd[1]); long r[5]; int got=0; ssize_t k; while((k=read(fd[0],((char*)r)+got,sizeof r-got))>0) got+=k; close(fd[0]); int status; waitpid(pid,&status,0);
    if(WIFSIGNALED(status)||WEXITSTATUS(status)||got!=sizeof r){ if(WIFSIGNALED(status)&&WTERMSIG(status)==SIGALRM) c_hang++; else { c_crash++; if(shimmode&&sh_site){ void*fr[48]; int nf=sh_site(fr,48); printf("CRASHSITE N=%ld",N); for(int i=0;i<nf;i++){ Dl_info di; if(dladdr(fr[i],&di)&&di.dli_fname&&strstr(strrchr(di.dli_fname,'/')?strrchr(di.dli_fname,'/'):di.dli_fname,"libexpat")) printf(" %s+0x%lx",di.dli_fname,(unsigned long)((char*)fr[i]-(char*)di.dli_fbase)-1); } printf("\n"); } if(ex_crash<3){ ex_crash++; printf("  CRASH N=%ld sig=%d exit=%d\n",N,WIFSIGNALED(status)?WTERMSIG(status):0,WEXITSTATUS(status)); } } continue; }
    int code=(int)r[0]; long lv=r[1], bf=r[2], fi=r[3];
    if(!fi){ c_notfired++; continue; }
    if(code==-1) c_nullparser++; else if(code==XML_ERROR_NO_MEMORY) c_nomem++; else if(code==0) c_okdesp++; else c_other++;
    if(lv!=0){ c_leak++; if(ex_leak<3){ ex_leak++; printf("  LEAK N=%ld live_after_free=%ld code=%d\n",N,lv,code);} }
    if(bf) c_badfree++;
  }
  printf("SUMMARY file=%s K=%ld tested=%ld clean_nomem=%ld null_parser=%ld other_err=%ld ok_despite_fail=%ld crash=%ld hang=%ld leak=%ld badfree=%ld not_fired=%ld\n",argv[1],K,K,c_nomem,c_nullparser,c_other,c_okdesp,c_crash,c_hang,c_leak,c_badfree,c_notfired);
  return 0; }
