// Live game objects, model animations and database helpers.
struct Ent{int cls;char*o;std::vector<u32>snap;};
static std::vector<Ent>g_ents;
enum{C_CP,C_FLAG,C_BASE,C_BOMB,C_REFILL,C_WEAPON,C_AMMO,C_GEAR,C_LADDER,C_SPECIAL,C_TURRET,C_START,C_DBOMB,C_MECH,C_COUNT};
static const struct{u32 def;const char*name;int dwords;}CLS[C_COUNT]={{0x102f6ae8,"ControlPoint",0x19},{0x102f6b50,"CTFFlag",0xe},{0x102f6bcc,"CTFFlagBase",0x1c},{0x102f565c,"BombLogic",7},{0x102fa90c,"RefillStation",0x22},{0x102fc774,"WeaponItem",0x52},{0x102f54b4,"AmmoBox",0},{0x102f78c8,"GearItem",0},{0x102f7fb4,"Ladder",4},{0x102fb674,"SpecialMove",0x11},{0x102fc1bc,"Turret",0},{0x102f77cc,"GameStartPoint",7},{0x102f6de0,"DemolitionBomb",0x15},{0x102f6024,"CharacterProxy",0}};
typedef void(__cdecl*ObjFn)(void*);static ObjFn o_ctor[C_COUNT],o_dtor[C_COUNT];
static void Forget(void*o){for(size_t i=0;i<g_ents.size();i++)if(g_ents[i].o==o){g_ents.erase(g_ents.begin()+i);break;}}
template<int N>struct Hook{static void __cdecl ctor(void*o){*(void**)((char*)o+4)=0;o_ctor[N](o);Forget(o);Ent e;e.cls=N;e.o=(char*)o;g_ents.push_back(e);}static void __cdecl dtor(void*o){Forget(o);o_dtor[N](o);}
  static void set(){u32*d=(u32*)S(CLS[N].def);DWORD q;VirtualProtect(d,0x14,PAGE_READWRITE,&q);if(d[3]!=(u32)ctor){o_ctor[N]=(ObjFn)d[3];o_dtor[N]=(ObjFn)d[4];d[3]=(u32)ctor;d[4]=(u32)dtor;}VirtualProtect(d,0x14,q,&q);Hook<N-1>::set();}};
template<>struct Hook<-1>{static void set(){}};
static void*ObjOf(char*o){return *(void**)(o+4);}
static bool EntPos(const Ent&e,V3*p){void*h=ObjOf(e.o);if(!h)return false;GetPos(h,p);return true;}
static int ObjType(void*h){return h?*(u8*)((char*)h+0x10):0;}          // 1 = model
static void*Mdl(){return *(void**)S(0x10332ae0);}
static int AnimIndex(void*h,const char*n){u32 a=~0u;VF<u32(__thiscall*)(void*,void*,const char*,u32*)>(Mdl(),0xA4)(Mdl(),h,n,&a);return (int)a;}
static bool AnimName(void*h,u32 i,char*b,int n){b[0]=0;return VF<u32(__thiscall*)(void*,void*,u32,char*,u32)>(Mdl(),0xA8)(Mdl(),h,i,b,n)==0;}
static void*Db(){return *(void**)S(0x103329b8);}
static const char*RecName(void*r){return r?VF<const char*(__thiscall*)(void*,void*)>(Db(),0x58)(Db(),r):"-";}
static int DbInt(void*r,const char*a,int d){return r?VF<int(__thiscall*)(void*,void*,const char*,u32,int)>(Db(),0x98)(Db(),r,a,0,d):d;}
static float DbFloat(void*r,const char*a,float d){return r?VF<float(__thiscall*)(void*,void*,const char*,u32,float)>(Db(),0xA4)(Db(),r,a,0,d):d;}
static void*DbLink(void*r,const char*a,int i=0){return r?VF<void*(__thiscall*)(void*,void*,const char*,u32,void*)>(Db(),0xF8)(Db(),r,a,i,0):0;}
static void*WpnMgr(){return *(void**)S(0x10333d1c);}
static void*WpnData(void*rec){return ((void*(__thiscall*)(void*,void*,u32))S(0x1011d6f0))(WpnMgr(),rec,0);}
static int WpnCount(){return *(unsigned short*)((char*)WpnMgr()+0x144);}
struct Wpn{char*o;void*rec()const{return *(void**)(o+0x50);}void*ammo()const{return *(void**)(o+0x54);}int clip()const{return *(int*)(o+0x44);}};
static Wpn CurWpn(char*pl){Wpn w={(char*)((void*(__thiscall*)(void*))S(0x1000b220))(pl+0xc4)};return w;}
static int AmmoOf(char*pl,void*ammo){return ((int(__thiscall*)(void*,void*))S(0x1000a5f0))(pl+0xc4,ammo);}
static void ListWpns(char*pl,std::vector<Wpn>&v){v.clear();char**a=*(char***)(pl+0xc4+0x2c);int n=WpnCount();if(a)for(int i=0;i<n;i++)if(a[i]&&*(void**)(a[i]+0x50)){Wpn w={a[i]};v.push_back(w);}}
static float Health(char*pl){return *(float*)(pl+0x38);}static float Armor(char*pl){return *(float*)(pl+0x78);}
static int ModeType(){return *(int*)(((char*(__cdecl*)())S(0x1011b030))()+0xef8);}
static int TeamOf(void*cli){char*c=(char*)ClientData(cli);return c?*(u8*)(c+0x68):255;}
// the mode rule RespawnWaitTime, in seconds: a human waits this long too
static DWORD RespawnMs(){u32 v=*(u32*)(((char*(__cdecl*)())S(0x1011b030))()+0x248);if(v>60)v=8;return v*1000+300;}
static bool TeamGame(){return *(u8*)(((char*(__cdecl*)())S(0x1011b030))()+0x220)!=0;}
static void DumpAnims(void*h){static bool done;if(done||ObjType(h)!=1)return;done=true;FILE*f=fopen((std::string(g_dir)+"\\logs\\anims.txt").c_str(),"w");char b[128];if(f){for(u32 i=0;i<4000&&AnimName(h,i,b,128);i++)fprintf(f,"%u %s\n",i,b);fclose(f);}}
// the mechs: +0x10 of the game object is the part that knows state (0 free, 1 boarding, 2 driven, 3 leaving, 4 wrecked), owner team and driver
struct Mech{char*c;int state()const{return *(int*)(c+4);}int team()const{return *(u8*)(c+0x27c);}char*driver()const{return *(char**)(c+0xdc);}void*obj()const{return *(void**)(c+0xd8);}void*rec()const{return *(void**)(c+0xc4);}};
static void TraceMechs(){static std::map<char*,int>was;for(Ent&e:g_ents)if(e.cls==C_MECH){Mech m={*(char**)(e.o+0x10)};if(!m.c)continue;int k=m.state()*1000+m.team();auto it=was.find(m.c);if(it!=was.end()&&it->second==k)continue;was[m.c]=k;V3 p={0,0,0};EntPos(e,&p);Log("mech %p %s state %d team %d driver %p at %.0f %.0f %.0f",m.c,RecName(m.rec()),m.state(),m.team(),m.driver(),p.x,p.y,p.z);}}
static void TraceEnts(){TraceMechs();for(Ent&e:g_ents){if(!CLS[e.cls].dwords||(e.cls>C_REFILL&&e.cls!=C_SPECIAL&&e.cls!=C_DBOMB))continue;std::vector<u32>n(CLS[e.cls].dwords);memcpy(&n[0],e.o,n.size()*4);V3 p={0,0,0};EntPos(e,&p);
  if(e.cls==C_CP){char*c=*(char**)(e.o+0x10);static std::map<char*,float>last;if(c){float f=*(float*)(c+0xa8);if(!last.count(e.o)||fabs(last[e.o]-f)>0.2f){last[e.o]=f;std::string s;char t[24];for(int i=0x90;i<0xd0;i+=4){sprintf(t,"%x ",*(u32*)(c+i));s+=t;}Log("cp %p progress %.2f [90..] %s",e.o,f,s.c_str());}}}
  if(e.snap.empty()){std::string s;char t[16];for(u32 x:n){sprintf(t,"%x ",x);s+=t;}Log("obj %s %p at %.0f %.0f %.0f : %s",CLS[e.cls].name,e.o,p.x,p.y,p.z,s.c_str());}
  else for(size_t i=0;i<n.size();i++)if(n[i]!=e.snap[i])Log("obj %s %p +%02x: %x -> %x at %.0f %.0f %.0f",CLS[e.cls].name,e.o,(u32)i*4,e.snap[i],n[i],p.x,p.y,p.z);e.snap=n;}}
