// Stage 1: trace server-shell callbacks so real client traffic can be decoded.
#include <windows.h>
#include <intrin.h>
#include <stdio.h>
#include <stdarg.h>
static FILE*g_log;static CRITICAL_SECTION g_cs;static DWORD g_t0;
static void Log(const char*f,...){EnterCriticalSection(&g_cs);if(g_log){fprintf(g_log,"%8lu ",GetTickCount()-g_t0);va_list a;va_start(a,f);vfprintf(g_log,f,a);va_end(a);fputc('\n',g_log);fflush(g_log);}LeaveCriticalSection(&g_cs);}
template<class T>static T VF(void*o,int off){return *(T*)(*(char**)o+off);}
// ILTMessage_Read slots seen in gameserver.dll: 2C SeekTo(u32)  3C ReadBits(n)  30/34/38 position queries
static const DWORD SHELL_VT=0x102A9D20;          // image base 0x10000000 (relocation handled below)
typedef void(__thiscall*MsgFn)(void*,void*,void*);typedef void*(__thiscall*EntFn)(void*,void*);typedef void(__thiscall*CliFn)(void*,void*);
static MsgFn o_msg;static EntFn o_enter;static CliFn o_exit,o_add,o_rem;
static unsigned g_seen[256];
static void __fastcall h_msg(void*s,void*,void*cli,void*m){
  __try{VF<void(__thiscall*)(void*,unsigned)>(m,0x2C)(m,0);
    unsigned end=VF<unsigned(__thiscall*)(void*)>(m,0x34)(m);
    unsigned id=VF<unsigned(__thiscall*)(void*,unsigned)>(m,0x3C)(m,8)&255;
    unsigned c=g_seen[id]++;
    if(c<400||c%50==0){char h[600];int k=0;unsigned bits=end>8&&end<20000?end-8:0;
      for(unsigned b=0;b<bits&&k<560;){unsigned n=bits-b<8?bits-b:8;k+=sprintf(h+k,"%02x",VF<unsigned(__thiscall*)(void*,unsigned)>(m,0x3C)(m,n)&255);b+=n;}
      h[k]=0;Log("MSG cli=%p id=%u end=%u #%u %s",cli,id,end,c,h);}
    VF<void(__thiscall*)(void*,unsigned)>(m,0x2C)(m,0);
  }__except(1){Log("MSG trace fault %08lx",GetExceptionCode());}
  o_msg(s,cli,m);}
static void Hex(const char*n,void*p,int len){char h[700];int k=0;__try{for(int i=0;i<len;i+=4)k+=sprintf(h+k,"%x ",*(unsigned*)((char*)p+i));}__except(1){}h[k]=0;Log("%s %p: %s",n,p,h);}
static void*__fastcall h_enter(void*s,void*,void*c){void*r=o_enter(s,c);Log("OnClientEnterWorld cli=%p -> player=%p",c,r);Hex(" client",c,0x48);if(c)Hex(" conn",*(void**)((char*)c+0x38),0x38);return r;}
static void __fastcall h_exit(void*s,void*,void*c){Log("OnClientExitWorld %p",c);o_exit(s,c);}
static void __fastcall h_add(void*s,void*,void*c){Log("OnAddClient %p ret=%p",c,_ReturnAddress());Hex(" client",c,0x48);o_add(s,c);}
static void __fastcall h_rem(void*s,void*,void*c){Log("OnRemoveClient %p",c);o_rem(s,c);}
template<class T>static void Slot(char*vt,int off,void*h,T&o){void**p=(void**)(vt+off);if(*p==h)return;DWORD q;VirtualProtect(p,4,PAGE_READWRITE,&q);o=(T)*p;*p=h;VirtualProtect(p,4,q,&q);}
static DWORD WINAPI Main(void*){HMODULE last=0;
  for(;;Sleep(5)){HMODULE m=GetModuleHandleA("gameserver.dll");if(m==last)continue;last=m;Log("gameserver.dll %s at %p",m?"loaded":"unloaded",m);if(!m)continue;
    char*vt=(char*)m+(SHELL_VT-0x10000000);
    Slot(vt,0xF4,(void*)h_msg,o_msg);Slot(vt,0xDC,(void*)h_enter,o_enter);Slot(vt,0xE0,(void*)h_exit,o_exit);Slot(vt,0xC8,(void*)h_add,o_add);Slot(vt,0xCC,(void*)h_rem,o_rem);Log("shell hooks installed");}}
BOOL WINAPI DllMain(HINSTANCE h,DWORD r,void*){if(r==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(h);InitializeCriticalSection(&g_cs);g_t0=GetTickCount();
  char p[MAX_PATH];GetModuleFileNameA(h,p,MAX_PATH);char*e=strrchr(p,'\\');*e=0;e=strrchr(p,'\\');strcpy(e,"\\logs\\trace.log");g_log=fopen(p,"w");Log("attached");CloseHandle(CreateThread(0,0,Main,0,0,0));}return TRUE;}
