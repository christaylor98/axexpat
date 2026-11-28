#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libgen.h>
#include <expat.h>
/* usage: atk file pemode(0 never,1 unless_standalone,2 always) [extmode: 0 none, 1 handler loading local files relative to file dir] */
static unsigned long long bytes, nev, H=1469598103934665603ULL; static void hh(const char*p,size_t n){ for(size_t i=0;i<n;i++){ H^=(unsigned char)p[i]; H*=1099511628211ULL; } } static char basedir[4096]; static int nhandler; static char argv0path[4096];
static void C(void*u,const char*s,int l){ bytes+=l; hh("T",1); hh(s,l); }
static void S(void*u,const char*n,const char**a){ nev++; hh("S",1); hh(n,strlen(n)); for(;*a;a+=2){ bytes+=strlen(a[1]); hh(a[0],strlen(a[0])); hh("=",1); hh(a[1],strlen(a[1])); } }
static void D(void*u,const char*s,int l){ bytes+=l; }
static int ext(XML_Parser p,const char*ctx,const char*base,const char*sys,const char*pub){
  nhandler++; if(!sys) return XML_STATUS_ERROR; char path[8192]; if(strncmp(sys,"file://",7)==0) snprintf(path,sizeof path,"%s",sys+7); else if(sys[0]=='/') snprintf(path,sizeof path,"%s",sys); else { char bt[4096]; snprintf(bt,sizeof bt,"%s",base?base:argv0path); char*sl=strrchr(bt,'/'); if(sl)*sl=0; else strcpy(bt,"."); snprintf(path,sizeof path,"%s/%s",bt,sys);} 
  FILE*f=fopen(path,"rb"); if(!f){ fprintf(stderr,"EXT-OPEN-FAIL %s\n",path); return XML_STATUS_OK; /* treat as empty, like xmlwf-style resolvers that skip */ }
  fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); char*b=malloc(n+1); if(fread(b,1,n,f)!=(size_t)n) return XML_STATUS_ERROR; fclose(f);
  XML_Parser q=XML_ExternalEntityParserCreate(p,ctx,NULL); XML_SetBase(q,path); int st=XML_Parse(q,b,(int)n,1); if(st!=XML_STATUS_OK) fprintf(stderr,"EXT-PARSE-ERR %s code=%d line=%lu\n",path,XML_GetErrorCode(q),(unsigned long)XML_GetCurrentLineNumber(q)); XML_ParserFree(q); free(b); return st==XML_STATUS_OK; }
int main(int argc,char**argv){
  FILE*f=fopen(argv[1],"rb"); if(!f){puts("NOFILE");return 2;} fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); char*b=malloc(n+1); if(fread(b,1,n,f)!=(size_t)n) return 2; fclose(f);
  char tmp[4096]; strncpy(tmp,argv[1],sizeof tmp-1); tmp[sizeof tmp-1]=0; snprintf(basedir,sizeof basedir,"%s",dirname(tmp)); snprintf(argv0path,sizeof argv0path,"%s",argv[1]);
  int pe=argc>2?atoi(argv[2]):0; int em=argc>3?atoi(argv[3]):0;
  XML_Parser p=XML_ParserCreate(NULL); XML_SetBase(p,argv[1]); XML_SetElementHandler(p,S,NULL); XML_SetCharacterDataHandler(p,C);
  if(pe) XML_SetParamEntityParsing(p,pe==1?XML_PARAM_ENTITY_PARSING_UNLESS_STANDALONE:XML_PARAM_ENTITY_PARSING_ALWAYS);
  if(em){ XML_SetExternalEntityRefHandler(p,ext); XML_SetUserData(p,p); }
  int st=XML_Parse(p,b,(int)n,1);
  printf("%s code=%d (%s) line=%lu col=%lu textbytes=%llu elems=%llu exthandler_calls=%d hash=%016llx\n",st==XML_STATUS_OK?"OK":"ERR",(int)XML_GetErrorCode(p),XML_ErrorString(XML_GetErrorCode(p)),(unsigned long)XML_GetCurrentLineNumber(p),(unsigned long)XML_GetCurrentColumnNumber(p),bytes,nev,nhandler,H);
  return 0; }
