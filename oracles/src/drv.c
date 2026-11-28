/* auditor's own driver: whole-buffer parse, prints every event with position */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <expat.h>
static XML_Parser P;
#define POS " @%lu:%lu:%ld", (unsigned long)XML_GetCurrentLineNumber(P), (unsigned long)XML_GetCurrentColumnNumber(P), (long)XML_GetCurrentByteIndex(P)
static void esc(const char*s,int n){ for(int i=0;i<n;i++){unsigned char c=s[i]; if(c>=32&&c<127&&c!='\\') putchar(c); else printf("\\x%02x",c);} }
static void S(void*u,const XML_Char*n,const XML_Char**a){ printf("S "); esc(n,strlen(n)); for(;*a;a+=2){printf(" ["); esc(a[0],strlen(a[0])); printf("="); esc(a[1],strlen(a[1])); printf("]");} printf(POS); putchar('\n'); }
static void E_(void*u,const XML_Char*n){ printf("E "); esc(n,strlen(n)); printf(POS); putchar('\n'); }
static void C(void*u,const XML_Char*s,int l){ printf("T "); esc(s,l); printf(POS); putchar('\n'); }
static void M(void*u,const XML_Char*s){ printf("C "); esc(s,strlen(s)); printf(POS); putchar('\n'); }
int main(int argc,char**argv){
  FILE*f=fopen(argv[1],"rb"); if(!f){puts("NOFILE");return 2;}
  fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
  char*b=malloc(n+1); if(fread(b,1,n,f)!=(size_t)n){puts("READERR");return 2;} fclose(f);
  P=XML_ParserCreate(NULL);
  XML_SetElementHandler(P,S,E_); XML_SetCharacterDataHandler(P,C); XML_SetCommentHandler(P,M);
  int st=XML_Parse(P,b,(int)n,1);
  enum XML_Error e=XML_GetErrorCode(P);
  printf("RESULT %s code=%d line=%lu col=%lu byte=%ld\n", st==XML_STATUS_OK?"OK":"ERR", (int)e,
    (unsigned long)XML_GetCurrentLineNumber(P),(unsigned long)XML_GetCurrentColumnNumber(P),(long)XML_GetCurrentByteIndex(P));
  return 0; }
