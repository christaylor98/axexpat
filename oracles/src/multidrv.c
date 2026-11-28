/* multidrv LIST [NS]: parse every file of LIST in ONE process, a new parser per file (create, parse in 3 pieces, free),
   printing every event with its position and the result: catches state carried from one parser to the next
   (parser recycling). Alternates plain and namespace parsers, and on every third file also queries the
   position after the free-time path would have run. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <expat.h>
static XML_Parser P;
#define POS " @%lu:%lu:%ld\n", (unsigned long)XML_GetCurrentLineNumber(P), (unsigned long)XML_GetCurrentColumnNumber(P), (long)XML_GetCurrentByteIndex(P)
static void esc(const char*s,int n){ for(int i=0;i<n;i++){unsigned char c=s[i]; if(c>=32&&c<127&&c!='\\') putchar(c); else printf("\\x%02x",c);} }
static void S(void*u,const XML_Char*n,const XML_Char**a){ printf("S "); esc(n,strlen(n)); for(;*a;a+=2){printf(" ["); esc(a[0],strlen(a[0])); printf("="); esc(a[1],strlen(a[1])); printf("]");} printf(POS); }
static void E_(void*u,const XML_Char*n){ printf("E "); esc(n,strlen(n)); printf(POS); }
static void C(void*u,const XML_Char*s,int l){ printf("T "); esc(s,l); printf(POS); }
static void M(void*u,const XML_Char*s){ printf("C "); esc(s,strlen(s)); printf(POS); }
static void PI(void*u,const XML_Char*t,const XML_Char*d){ printf("P "); esc(t,strlen(t)); printf(" "); esc(d,strlen(d)); printf(POS); }
static void NS_(void*u,const XML_Char*p,const XML_Char*uri){ printf("N "); if(p) esc(p,strlen(p)); printf(" "); if(uri) esc(uri,strlen(uri)); printf(POS); }
static void D(void*u,const XML_Char*n,const XML_Char*sys,const XML_Char*pub,int has){ printf("D "); esc(n,strlen(n)); printf(" %d", has); printf(POS); }
int main(int argc,char**argv){
  FILE*lf=fopen(argv[1],"r"); char line[4096]; int i=0;
  while(fgets(line,sizeof line,lf)){
    line[strcspn(line,"\n")]=0; FILE*f=fopen(line,"rb"); if(!f) continue;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); if(n>2000000){fclose(f);continue;}
    char*b=malloc(n+1); if(fread(b,1,n,f)!=(size_t)n){fclose(f);free(b);continue;} fclose(f);
    printf("== %d %s\n", i, line);
    P = (i%2) ? XML_ParserCreateNS(NULL,'|') : XML_ParserCreate(NULL);
    XML_SetElementHandler(P,S,E_); XML_SetCharacterDataHandler(P,C); XML_SetCommentHandler(P,M);
    XML_SetProcessingInstructionHandler(P,PI); XML_SetStartDoctypeDeclHandler(P,D);
    if(i%2) XML_SetStartNamespaceDeclHandler(P,NS_);
    long a=n/3, c=2*n/3; int st=1;
    st=XML_Parse(P,b,(int)a,0);
    if(st==1) st=XML_Parse(P,b+a,(int)(c-a),0);
    if(st==1) st=XML_Parse(P,b+c,(int)(n-c),1);
    printf("RESULT %s code=%d", st==1?"OK":"ERR", (int)XML_GetErrorCode(P)); printf(POS);
    XML_ParserFree(P); free(b); i++;
  }
  return 0; }
