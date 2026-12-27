// How bots handle each weapon. Ammo, damage and clip sizes come from the game itself.
struct WpnInfo{const char*name,*anim;float delay,reload,best,far_,spread;int burst;bool splash;int rank;};
static const WpnInfo WINFO[]={                          // first match wins, most specific first
 {"PoweredArmorMG","mpPA",0.07f,3.0f,1100,4500,0.014f,22,false,8},{"PoweredArmorML","mpPA",0.7f,3.5f,1700,5000,0.006f,3,true,3},
 {"Semi","mpsemi",0.45f,2.6f,1800,6000,0.002f,1,false,7},{"Sniper Rifle LS","mpSniper",1.4f,3.0f,2400,9000,0.001f,1,false,6},{"Sniper","mpSniper",1.4f,3.0f,2400,9000,0.001f,1,false,6},
 {"Submachinegun","mpSMG",0.075f,2.2f,600,1800,0.022f,9,false,6},{"SMG","mpSMG",0.075f,2.2f,600,1800,0.022f,9,false,6},
 {"Shotgun_Clip","mpShotgunClip",0.35f,2.6f,350,900,0.01f,2,false,7},{"Shotgun","mpShotgun",0.85f,3.0f,350,900,0.01f,1,false,7},
 {"Nail","mpNailgun",0.25f,2.4f,1000,3000,0.006f,3,false,7},{"Penetrator","mpNailgun",0.25f,2.4f,1000,3000,0.006f,3,false,7},{"Hammerhead","mpNailgun",0.25f,2.4f,1000,3000,0.006f,3,false,7},
 {"Laser","mpLaser",0.07f,2.6f,800,2200,0.004f,14,false,8},{"Flame","mpflame",0.08f,2.8f,250,600,0.03f,18,false,6},{"Missile","mpML",1.2f,3.2f,1100,4000,0.004f,1,true,9},{"Rocket","mpML",1.2f,3.2f,1100,4000,0.004f,1,true,9},{"Launcher","mpML",1.2f,3.2f,1100,4000,0.004f,1,true,9},{"Energy","MP_Plasma",0.9f,3.0f,1000,3500,0.005f,1,true,9},{"Pulse","MP_Plasma",1.6f,3.2f,1100,4000,0.004f,1,true,9},
 {"Pistol","mpPistol",0.22f,1.8f,500,1600,0.012f,3,false,3},{"Assault","mpAssaultRifle",0.095f,2.4f,900,2600,0.012f,5,false,7},{0,"mpAssaultRifle",0.15f,2.4f,700,2000,0.015f,4,false,4}};
static const WpnInfo&Info(void*rec){const char*n=RecName(rec);const WpnInfo*i=WINFO;for(;i->name;i++)if(n&&strstr(n,i->name))break;return*i;}
static bool IsThrown(void*rec){const char*n=RecName(rec);return n&&(strstr(n,"Grenade")||strstr(n,"Proximity"));}
static bool IsGun(void*rec){const char*n=RecName(rec);if(n&&(strstr(n,"PoweredArmorMG")||strstr(n,"PoweredArmorML")))return true;return n&&!IsThrown(rec)&&!strstr(n,"Unarmed")&&!strstr(n,"Melee")&&!strstr(n,"Turret")&&!strstr(n,"Powered")&&!strstr(n,"Ghost")&&!strstr(n,"Remnant");}
static bool Owned(const Wpn&w){return *(u8*)(w.o+0x40)!=0;}
static int ClipSize(void*rec){return DbInt(WpnData(rec),"ShotsPerClip",30);}
// ---- animation names, looked up per player model
#include <map>
static u32 g_serverGen;   // counts servers loaded; cached pointers die with their server
static int Anim(void*h,const std::string&want){if(ObjType(h)!=1)return -1;void*model=*(void**)((char*)h+0xec);static std::map<void*,std::map<std::string,int>>all;static u32 gen;if(gen!=g_serverGen){gen=g_serverGen;all.clear();}auto it=all.find(model);
  if(it==all.end()){std::map<std::string,int>m;char b[128];for(u32 i=0;i<4000&&AnimName(h,i,b,128);i++){for(char*c=b;*c;c++)*c=(char)tolower(*c);m[b]=(int)i;}it=all.insert(std::make_pair(model,m)).first;}
  std::string k=want;for(char&c:k)c=(char)tolower(c);auto j=it->second.find(k);return j==it->second.end()?-1:j->second;}
