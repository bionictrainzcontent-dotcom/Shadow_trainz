// Pencatat panggilan OpenGL untuk Trainz 1.3.7 (armeabi-v7a). Belum membuat shadow.
#define _GNU_SOURCE
#include <link.h>
#include <elf.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/mman.h>
#include <android/log.h>

static FILE *f; static int nBind, nDraw;
#define LOG(...) do{ __android_log_print(4,"SHADOWLOG",__VA_ARGS__); \
  if(!f) f=fopen("/sdcard/Download/shadowlog.txt","a"); \
  if(f){fprintf(f,__VA_ARGS__);fputc('\n',f);fflush(f);} }while(0)

static void (*o_src)(unsigned,int,const char*const*,const int*);
static void (*o_bind)(unsigned,unsigned);
static void (*o_draw)(unsigned,int,unsigned,const void*);
static void (*o_link)(unsigned);
static int  (*o_uni)(unsigned,const char*);

static void h_src(unsigned s,int n,const char*const*str,const int*len){
  LOG("=== SHADER %u ===",s);
  for(int i=0;i<n;i++){ int l=(len&&len[i]>=0)?len[i]:(int)strlen(str[i]);
    if(!f) LOG("(file belum bisa dibuka)");
    if(f){fwrite(str[i],1,l,f);fputc('\n',f);fflush(f);} }
  o_src(s,n,str,len);
}
static void h_bind(unsigned t,unsigned fb){ if(nBind<300){nBind++;LOG("FBO %u (draw sejak awal: %d)",fb,nDraw);} o_bind(t,fb); }
static void h_draw(unsigned m,int c,unsigned ty,const void*p){ nDraw++; o_draw(m,c,ty,p); }
static void h_link(unsigned p){ LOG("LINK program %u",p); o_link(p); }
static int  h_uni(unsigned p,const char*n){ int r=o_uni(p,n); LOG("UNIFORM p=%u %s=%d",p,n,r); return r; }

static struct { const char*name; void*hook; void**orig; } H[]={
  {"glShaderSource",(void*)h_src,(void**)&o_src},
  {"glBindFramebuffer",(void*)h_bind,(void**)&o_bind},
  {"glDrawElements",(void*)h_draw,(void**)&o_draw},
  {"glLinkProgram",(void*)h_link,(void**)&o_link},
  {"glGetUniformLocation",(void*)h_uni,(void**)&o_uni},
};

static void patch(uintptr_t base,const ElfW(Rel)*r,size_t size,const ElfW(Sym)*sym,const char*str){
  if(!r) return;
  for(size_t i=0;i<size/sizeof(*r);i++){
    unsigned s=ELF32_R_SYM(r[i].r_info); if(!s) continue;
    for(unsigned h=0;h<sizeof(H)/sizeof(H[0]);h++){
      if(strcmp(str+sym[s].st_name,H[h].name)) continue;
      void**slot=(void**)(base+r[i].r_offset);
      uintptr_t pg=sysconf(_SC_PAGESIZE);
      if(mprotect((void*)((uintptr_t)slot&~(pg-1)),pg,PROT_READ|PROT_WRITE)) continue;
      if(*slot!=H[h].hook){ *H[h].orig=*slot; *slot=H[h].hook; LOG("hook %s",H[h].name); }
    }
  }
}
static int cb(struct dl_phdr_info*in,size_t sz,void*u){
  if(!in->dlpi_name||!strstr(in->dlpi_name,"libtrainz_")) return 0;
  uintptr_t base=in->dlpi_addr; const ElfW(Dyn)*d=0;
  for(int i=0;i<in->dlpi_phnum;i++) if(in->dlpi_phdr[i].p_type==PT_DYNAMIC) d=(const void*)(base+in->dlpi_phdr[i].p_vaddr);
  const ElfW(Sym)*sym=0; const char*str=0; const ElfW(Rel)*rel=0,*plt=0; size_t rs=0,ps=0;
  for(;d&&d->d_tag!=DT_NULL;d++){ uintptr_t v=base+d->d_un.d_ptr;
    switch(d->d_tag){ case DT_SYMTAB:sym=(const void*)v;break; case DT_STRTAB:str=(const void*)v;break;
      case DT_REL:rel=(const void*)v;break; case DT_RELSZ:rs=d->d_un.d_val;break;
      case DT_JMPREL:plt=(const void*)v;break; case DT_PLTRELSZ:ps=d->d_un.d_val;break; } }
  if(sym&&str){ LOG("engine: %s",in->dlpi_name); patch(base,rel,rs,sym,str); patch(base,plt,ps,sym,str); }
  return 0;
}
__attribute__((constructor)) static void start(void){ LOG("--- mulai ---"); dl_iterate_phdr(cb,0); }
