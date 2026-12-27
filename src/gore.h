// ---------------------------------------------------------------- gore
// Every body part lists its chance of coming off per damage type, but the lists only name the campaign's types. Multiplayer weapons
// have their own ("MP_Shotgun"), so their chance is always zero. When the game asks about one of those, answer for its campaign twin.
static int g_gore=1;static bool g_goreOn;
typedef float(__thiscall*SevFn)(void*,void*,void*,float);static SevFn o_sev;
static const char*GoreTwin(const char*n){
  static const char*T[][2]={{"MP_Shotgun","Shotgun"},{"MP_Explode","Explode"},{"MP_Sniper","Bullet_Sniper"},{"MP_TurretBullet","TurretBullet"}};
  if(n)for(auto&t:T)if(!strcmp(n,t[0]))return t[1];return 0;}
static float __fastcall h_sev(void*t,void*,void*part,void*type,float dmg){
  const char*mp=RecName(type),*sp=GoreTwin(mp);if(!sp||!part)return o_sev(t,part,type,dmg);
  for(int i=0;i<16;i++){void*e=DbLink(part,"DamageTypes",i);if(!e)break;void*d=DbLink(e,"DamageType");const char*n=RecName(d);
    if(d&&n&&!strcmp(n,sp)){float c=o_sev(t,part,d,dmg);Log("gore: %s for %.0f on %s, chance %.2f",mp,dmg,RecName(part),c);return c;}}
  return o_sev(t,part,type,dmg);}
// put a jump over the first 6 bytes of the game's function; the copy of those bytes leads back into the rest of it
static void GoreHook(){g_goreOn=false;if(!g_gore)return;u8*f=(u8*)S(0x10116660);static const u8 want[6]={0x55,0x8B,0xEC,0x83,0xE4,0xF8};
  if(memcmp(f,want,6)){Log("gore: game code differs, left alone");return;}
  static u8*tr;if(!tr)tr=(u8*)VirtualAlloc(0,16,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);if(!tr)return;
  memcpy(tr,f,6);tr[6]=0xE9;*(int*)(tr+7)=(int)((f+6)-(tr+11));o_sev=(SevFn)tr;
  DWORD q;if(!VirtualProtect(f,6,PAGE_EXECUTE_READWRITE,&q))return;f[0]=0xE9;*(int*)(f+1)=(int)((u8*)h_sev-(f+5));f[5]=0x90;VirtualProtect(f,6,q,&q);
  FlushInstructionCache(GetCurrentProcess(),0,0);g_goreOn=true;Log("gore: on");}
// After a body loses a part the game keeps the next 4 whole. Forget that count, in multiplayer only.
static void GoreFrame(){if(!g_goreOn)return;u32*c=(u32*)S(0x10305824);if(*c){Log("gore: a body came apart");*c=0;}}
