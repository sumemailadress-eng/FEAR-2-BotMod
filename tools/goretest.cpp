// Runs the game's real limb-loss code with and without the gore hook, on a stand-in database. Does not start the game.
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char u8;typedef unsigned int u32;static char*g_sv;static char*S(u32 v){return g_sv+(v-0x10000000);}
#define Log(...) (printf("   "),printf(__VA_ARGS__),puts(""))
template<class T>static T VF(void*o,int off){return *(T*)(*(char**)o+off);}
static void*Db(){return *(void**)S(0x103329b8);}
static const char*RecName(void*r){return r?VF<const char*(__thiscall*)(void*,void*)>(Db(),0x58)(Db(),r):"-";}
static void*DbLink(void*r,const char*a,int i=0){return r?VF<void*(__thiscall*)(void*,void*,const char*,u32,void*)>(Db(),0xF8)(Db(),r,a,i,0):0;}
#include "../src/gore.h"
struct Rec{const char*name;Rec*type;float v[4];Rec**list;int n;};
static Rec EX={"Explode"},SH={"Shotgun"},EPA={"Bullet_EPA"},TU={"TurretBullet"},SN={"Bullet_Sniper"};
static Rec E0={"",&EX,{.2f,.5f,50,100}},E1={"",&SH,{.2f,.5f,60,180}},E2={"",&EPA,{.5f,1,40,100}},E3={"",&TU,{.5f,1,25,100}},E4={"",&SN,{1,1,25,100}};
static Rec*L[]={&E0,&E1,&E2,&E3,&E4};static Rec PART={"Default",0,{0},L,5},TORSO={"Torso",0,{0},L,4};
struct Att{Rec*r;const char*a;};
static int fld(const char*a){return !strcmp(a,"SeverMinChance")?0:!strcmp(a,"SeverMaxChance")?1:!strcmp(a,"SeverMinDamage")?2:!strcmp(a,"SeverMaxDamage")?3:-1;}
static Rec*lnk(Rec*r,const char*a,u32 i){if(!strcmp(a,"DamageTypes"))return i<(u32)r->n?r->list[i]:0;if(!strcmp(a,"DamageType"))return r->type;return 0;}
static const char*__fastcall f58(void*,void*,Rec*r){return r->name;}
static Att*__fastcall f70(void*,void*,Att*o,Rec*r,const char*a){o->r=r;o->a=a;return o;}
static u32 __fastcall f84(void*,void*,Att*o){return o->r->n;}
static float __fastcall fA8(void*,void*,Att*o,u32,float d){int k=o->r?fld(o->a):-1;return k<0?d:o->r->v[k];}
static void*__fastcall fF8(void*,void*,Rec*r,const char*a,u32 i,void*){return lnk(r,a,i);}
static void*__fastcall fFC(void*,void*,Att*o,u32 i,void*){return lnk(o->r,o->a,i);}
static void die(){puts("FAIL: unexpected database call");exit(1);}
int main(){g_sv=(char*)LoadLibraryExA("..\\..\\Game\\gameserver.dll",0,DONT_RESOLVE_DLL_REFERENCES);if(!g_sv){puts("cannot load gameserver.dll");return 1;}
  static void*vt[100];for(auto&p:vt)p=(void*)die;vt[0x58/4]=(void*)f58;vt[0x70/4]=(void*)f70;vt[0x84/4]=(void*)f84;vt[0xA8/4]=(void*)fA8;vt[0xF8/4]=(void*)fF8;vt[0xFC/4]=(void*)fFC;
  static void*db=vt;*(void**)S(0x103329b8)=&db;SevFn g=(SevFn)S(0x10116660);
  static Rec T[]={{"MP_Shotgun"},{"MP_Explode"},{"MP_Sniper"},{"MP_TurretBullet"},{"MP_Bullet"},{"MP_Melee"}};
  struct C{Rec*p,*t;float d,before,after;}c[]={{&PART,T,120,0,.35f},{&PART,T,30,0,0},{&PART,T,500,0,.5f},{&PART,T+1,75,0,.35f},{&PART,T+2,90,0,1},{&TORSO,T+2,90,0,0},{&PART,T+3,100,0,1},{&PART,T+4,500,0,0},{&PART,T+5,500,0,0},{&PART,&SH,120,.35f,.35f},{&PART,&EPA,100,1,1}};
  int bad=0;for(int k=0;k<2;k++){puts(k?"-- with gore":"-- as shipped");if(k)GoreHook();for(auto&x:c){float r=g(0,x.p,x.t,x.d),w=k?x.after:x.before;bool ok=r>w-.001f&&r<w+.001f;bad+=!ok;printf("%s %-16s %-8s dmg %3.0f -> %.2f (want %.2f)\n",ok?"ok  ":"FAIL",x.t->name,x.p->name,x.d,r,w);}}
  // stack and x87 stay clean over many calls
  float s=0;freopen("NUL","w",stdout);for(int i=0;i<200000;i++)s+=g(0,&PART,T,120);freopen("CON","w",stdout);
  bool ok=s>69000&&s<71000;fprintf(stderr,"%s 200000 calls, sum %.0f (want ~70000)\n%s\n",ok?"ok  ":"FAIL",s,bad||!ok?"FAILED":"ALL PASS");return bad||!ok;}
