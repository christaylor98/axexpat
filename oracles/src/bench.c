#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <expat.h>
static unsigned long long ne, nt;
static void S(void*u,const char*n,const char**a){ ne++; for(;*a;a+=2) nt+=strlen(a[1]); } static void E(void*u,const char*n){} static void C(void*u,const char*s,int l){ nt+=l; }
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec*1e-9; }
static char*slurp(const char*p,long*n){ FILE*f=fopen(p,"rb"); if(!f) return 0; fseek(f,0,SEEK_END); *n=ftell(f); fseek(f,0,SEEK_SET); char*b=malloc(*n+1); if(fread(b,1,*n,f)!=(size_t)*n){ return 0;} fclose(f); return b; }
int main(int argc,char**argv){
  /* bench big FILE | bench list LISTFILE passes */
  if(!strcmp(argv[1],"big")){ long n; char*b=slurp(argv[2],&n); double t=now(); XML_Parser p=XML_ParserCreate(NULL); XML_SetElementHandler(p,S,E); XML_SetCharacterDataHandler(p,C);
    int st=1; for(long o=0;o<n&&st==1;o+=65536){ long l=n-o<65536?n-o:65536; st=XML_Parse(p,b+o,l,o+l>=n); } double dt=now()-t;
    printf("%.4f %.2f %d %llu %llu\n",dt,n/1e6/dt,st==1?0:(int)XML_GetErrorCode(p),ne,nt); return 0; }
  FILE*lf=fopen(argv[2],"r"); int passes=atoi(argv[3]); char line[4096]; char**bufs=0; long*ns=0; int cnt=0; unsigned long long tot=0;
  while(fgets(line,sizeof line,lf)){ line[strcspn(line,"\n")]=0; long n; char*b=slurp(line,&n); if(!b||n>2000000) continue; bufs=realloc(bufs,(cnt+1)*sizeof(char*)); ns=realloc(ns,(cnt+1)*sizeof(long)); bufs[cnt]=b; ns[cnt]=n; cnt++; tot+=n; }
  double t=now(); int okc=0; for(int ps=0;ps<passes;ps++) for(int i=0;i<cnt;i++){ XML_Parser p=XML_ParserCreate(NULL); XML_SetElementHandler(p,S,E); XML_SetCharacterDataHandler(p,C); if(XML_Parse(p,bufs[i],ns[i],1)==1) okc++; XML_ParserFree(p); }
  double dt=now()-t; printf("%.4f %.2f %d %llu %llu\n",dt,tot*(double)passes/1e6/dt,cnt,ne,nt); return 0; }
