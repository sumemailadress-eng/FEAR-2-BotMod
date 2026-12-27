// BotMod for F.E.A.R. 2 v1.05 (gameserver.dll 1.0.2490, FEAR2.exe 1.0.2473)
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <vector>
#include <map>
#include <math.h>
#include <deque>
#include <string>
typedef unsigned char u8;typedef unsigned int u32;
// Windows' own tick counter moves in 15 ms steps, which made bots speed up and slow down between messages. This one is exact.
static DWORD Tick(){static LARGE_INTEGER f,s;static DWORD b;LARGE_INTEGER n;QueryPerformanceCounter(&n);if(!f.QuadPart){s=n;b=GetTickCount();QueryPerformanceFrequency(&f);}return b+(DWORD)((n.QuadPart-s.QuadPart)*1000/f.QuadPart);}
#define GetTickCount Tick
static FILE*g_log;static CRITICAL_SECTION g_cs;static DWORD g_t0;static char g_dir[MAX_PATH];static int g_count=0,g_free=0;
static void Log(const char*f,...){if(!g_log)return;EnterCriticalSection(&g_cs);fprintf(g_log,"%8lu ",GetTickCount()-g_t0);va_list a;va_start(a,f);vfprintf(g_log,f,a);va_end(a);fputc('\n',g_log);fflush(g_log);LeaveCriticalSection(&g_cs);}
template<class T>static T VF(void*o,int off){return *(T*)(*(char**)o+off);}
struct V3{float x,y,z;};
// ---------------------------------------------------------------- addresses
static char*g_sv;                                       // gameserver.dll base
static char*S(u32 va){return g_sv+(va-0x10000000);}     // server dll (relocated)
static char*E(u32 va){return (char*)va;}                // FEAR2.exe (fixed at 0x400000)
static void*SrvMgr(){return *(void**)E(0x6f3080);}
static void*LTServer(){return *(void**)S(0x1031cc20);}
static bool GetPosRaw(void*s,void*h,V3*p){__try{return VF<u32(__thiscall*)(void*,void*,V3*)>(s,0x48)(s,h,p)==0;}__except(1){return false;}}
static bool GetPos(void*hObj,V3*p){if(!hObj||((u32)hObj&3))return false;return GetPosRaw(LTServer(),hObj,p);}
static void*ClientData(void*cli){return ((void*(__thiscall*)(void*,void*))S(0x100d6af0))(*(void**)S(0x1030570c),cli);}
// ---------------------------------------------------------------- bit messages
struct Bits{std::vector<u8>b;                            // one entry per bit, LSB first
  void put(u32 v,int n){for(int i=0;i<n;i++)b.push_back((v>>i)&1);}
  void putf(float f){u32 v;memcpy(&v,&f,4);put(v,32);}
  u32 get(size_t p,int n)const{u32 v=0;for(int i=0;i<n&&p+i<b.size();i++)v|=(u32)b[p+i]<<i;return v;}};
struct Msg{u32 id;Bits d;DWORD t;};
static std::string Hex(const Bits&d,int mx){std::string h;char t[4];for(size_t p=0;p<d.b.size()&&(int)h.size()<mx*2;p+=8){sprintf(t,"%02x",d.get(p,8));h+=t;}return h;}
static u32 RBits(void*m,u32 n){return VF<u32(__thiscall*)(void*,u32)>(m,0x3C)(m,n);}
static void RSeek(void*m,u32 p){VF<void(__thiscall*)(void*,u32)>(m,0x2C)(m,p);}
static u32 REnd(void*m){return VF<u32(__thiscall*)(void*)>(m,0x34)(m);}
static Msg Capture(void*m){Msg r;r.t=GetTickCount();RSeek(m,0);u32 e=REnd(m);r.id=RBits(m,8)&255;for(u32 p=8;p<e;){u32 n=e-p<32?e-p:32;r.d.put(RBits(m,n),n);p+=n;}RSeek(m,0);return r;}
typedef void(__thiscall*MsgFn)(void*,void*,void*);typedef void*(__thiscall*EntFn)(void*,void*);typedef void(__thiscall*CliFn)(void*,void*);
static MsgFn o_msg;static EntFn o_enter;static CliFn o_exit,o_add,o_rem;typedef void(__thiscall*FrmFn)(void*);static FrmFn o_upd;static void*g_shell;
static void*Build(const Msg&m,void**wr){                 // make a readable game message; release both when done
  void*w=0;((void(__thiscall*)(void**))S(0x100013a0))(&w);*wr=w;if(!w)return 0;
  auto wb=VF<void(__thiscall*)(void*,u32,u32)>(w,0x24);wb(w,m.id,8);
  for(size_t p=0;p<m.d.b.size();p+=32){int n=(int)(m.d.b.size()-p<32?m.d.b.size()-p:32);wb(w,m.d.get(p,n),n);}
  void*r=VF<void*(__thiscall*)(void*)>(w,0x1C)(w);if(r){VF<void(__thiscall*)(void*)>(r,4)(r);RSeek(r,0);}return r;}
static void Drop(void*r,void*w){if(r)VF<void(__thiscall*)(void*)>(r,8)(r);if(w)VF<void(__thiscall*)(void*)>(w,8)(w);}
static void Send(void*cli,const Msg&m){                  // deliver a message to the server as if this client had sent it
  void*w,*r=Build(m,&w);if(r)o_msg(g_shell,cli,r);Drop(r,w);}
#include "world.h"
#include "body.h"
#include "nav.h"
#include "spread.h"
#include "weapons.h"
#include "brain.h"
#include "live.h"
#include "gore.h"
static int g_teamIni=-1;static std::vector<V3>g_seeds;static char g_map[200]="map";
// ---------------------------------------------------------------- bots
struct Bot{std::wstring name;char*conn;char*cli;char*player;size_t next;int n;DWORD tick;bool wantEnter;DWORD born;DWORD ping;int st;Body body;Brain br;DWORD teamT;int lives;DWORD diedT;char*cp;DWORD cpT,boardT,slowT;};
static std::vector<Bot*>g_bots;static std::deque<Msg>g_host;static size_t g_base;static std::wstring g_hostName;static DWORD g_lobbyT,g_hostEnterT;static bool g_inBot;static u32 g_hostTeam=1;
static const wchar_t*NAMES[]={L"Becket",L"Stokes",L"Keegan",L"Griffin",L"Morales",L"Manny",L"Snake Fist",L"Fox",L"Redd",L"Holiday",L"Jankowski",L"Point Man",L"Foxtrot",L"Fettel",L"Vanek"};
static bool IsBot(void*c){for(Bot*b:g_bots)if(b->cli==c)return true;return false;}
static Msg Personalise(const Msg&m,Bot*b){               // swap in the bot's own name and id
  Msg r=m;const Bits&d=m.d;size_t L=g_hostName.size()+1;
  if(L>1)for(size_t p=0;p+L*16<=d.b.size();p+=8){bool ok=true;for(size_t i=0;i<L&&ok;i++)ok=d.get(p+i*16,16)==(i<L-1?(u32)g_hostName[i]:0);
    if(ok){r.d.b.assign(d.b.begin(),d.b.begin()+p);for(wchar_t c:b->name)r.d.put(c,16);r.d.put(0,16);r.d.b.insert(r.d.b.end(),d.b.begin()+p+L*16,d.b.end());
      // team choice: alternate around the host so sides stay even
      size_t q=p+(b->name.size()+1)*16;if(m.id==245&&d.get(0,8)==16)q+=16;else if(m.id==103&&r.d.b.size()>q+18)q=r.d.b.size()-18;else break;u32 t=r.d.get(q,8);if(t<2){g_hostTeam=t;t=(b->n&1)?t:1-t;for(int i=0;i<8;i++)r.d.b[q+i]=(t>>i)&1;}break;}}
  return r;}
static bool Mirrored(const Msg&m){if(m.id==161&&m.d.get(0,32)==0x40)return false; /* host-only world control, like 160, 183 and 185 */
  switch(m.id){case 103:case 161:case 122:case 240:case 163:case 139:case 245:return true;}return false;}
static void AddBot(){Bot*b=new Bot();b->body=Body();b->br=Brain();b->n=(int)g_bots.size();b->name=NAMES[b->n%15];
  char*c=(char*)((void*(__cdecl*)(u32))E(0x41e753))(0x38);
  ((void*(__thiscall*)(void*,void*,u32))E(0x441fc5))(c,0,0);           // connection ctor, no network handle
  u32 n=*(u32*)((char*)SrvMgr()+0x6dc)*8;void*arr=((void*(__cdecl*)(u32))E(0x41e753))(n?n:8);memset(arr,0,n?n:8);*(void**)(c+0x18)=arr;*(u32*)(c+0x1c)=2;
  b->conn=c;b->cli=(char*)((void*(__thiscall*)(void*,void*,u32,u32))E(0x44276c))(SrvMgr(),c,0,0);
  if(!b->cli){Log("bot client creation failed");delete b;return;}
  g_bots.push_back(b);*(u32*)(b->cli+0x24)|=0x80;b->next=0;b->born=GetTickCount();
  Log("bot '%ls' client=%p id=%d",b->name.c_str(),b->cli,b->cli[0x20]);
  o_add(g_shell,b->cli);Log("bot added, clientdata=%p",ClientData(b->cli));}
#include "objective.h"
// The server stops a body at things the bot's own rays miss. Notice that like a player would: stop there, step aside and remember the place.
static void Feel(Bot*bot,char*pl,Body&b,Brain&n,DWORD now){V3 s=PosOf(pl);if(b.crouch)s.y+=DUCK_DROP;if(!n.syncT||now-n.syncT>400||n.climb||n.lad||now<n.freeT){n.syncT=now;n.srvWas=s;n.myWas=b.pos;return;}if(now-n.syncT<110)return;
  float ds=Len2D(s-n.srvWas),dm=Len2D(b.pos-n.myWas),gap=Len2D(b.pos-s);n.syncT=now;n.srvWas=s;n.myWas=b.pos;if(gap>400||!((dm>20&&ds<dm*0.2f&&gap>20)||gap>62))return;
  V3 d=b.pos-s;d.y=0;d=Norm(d);V3 at=s+d*40;bool body=false;for(Person&q:g_people)if(q.pl!=pl&&Alive(q.pl)&&Len2D(PosOf(q.pl)-at)<60&&fabsf(PosOf(q.pl).y-s.y)<120)body=true;
  int k=-1;if(!body){k=Nearest(at-mk(0,HALF,0),1,70);if(g_bump.size()!=g_nav.size())g_bump.resize(g_nav.size(),0);if(k>=0&&g_bump[k]<4)g_bump[k]++;}
  Log("bot%d bumped into %s at %.0f %.0f %.0f, was %.0f ahead, seen there %d times",bot->n,body?"someone":"something",at.x,at.y,at.z,gap,Bump(k));
  b.pos.x=s.x;b.pos.z=s.z;if(b.ground&&fabsf(s.y-b.pos.y)<60)b.pos.y=s.y;b.vel=mk(0,b.vel.y,0);b.rv=mk(0,0,0);n.myWas=b.pos;n.sideFlip=!n.sideFlip;n.sideV=mk(d.z,0,-d.x)*(n.sideFlip?1.f:-1.f);n.sideT=now+350;n.pathT=0;n.path.clear();
  n.bumpN=now-n.bumpT<1500?n.bumpN+1:1;n.bumpT=now;if(n.bumpN>=3){n.sideV=Norm(n.sideV*0.6f-d);n.sideT=now+800;n.goalKind=0;n.cover=-1;if(n.bumpN>=6){n.stuckN=max(n.stuckN,3);n.stuckT=now;n.bumpN=0;}}}   // wedged: back out, then take another way
static void Live(Bot*b,DWORD now){
  char*pl=b->player;void*h=*(void**)(pl+4);Body&m=b->body;bool al=Alive(pl);g_teams=g_teamIni;
  if(now-b->tick>3000){b->tick=now;V3 p={0,0,0};if(h)GetPos(h,&p);Log("bot%d gs=%d f08=%d 1330=%d 14e0=%d obj=%p pos=%.0f %.0f %.0f spawn#%d",b->n,GameState(),*(u8*)(pl+0xf08),*(int*)(pl+0x1330),*(u8*)(pl+0x14e0),h,p.x,p.y,p.z,ClientData(b->cli)?((u8*)ClientData(b->cli))[0x11d]:-1);
    {Brain&n=b->br;Wpn w=CurWpn(pl);Log("  brain%d hp %.0f goal %d path %u/%u foe %p vis %d dist %.0f cover %d weapon %s clip %d total %d stuck %d reload %d",b->n,n.hp,n.goalKind,(u32)n.pi,(u32)n.path.size(),n.foe,n.foeVis,n.foeDist,n.cover,w.o?RecName(w.rec()):"none",w.o?w.clip():0,w.o?AmmoOf(pl,w.ammo()):0,n.stuckN,n.reloadT!=0);}
    static int once;if(al&&once++==1){std::vector<Wpn>w;ListWpns(pl,w);Log("team %d hp %.0f armor %.0f nav %u/%u rays %d",TeamOf(b->cli),Health(pl),Armor(pl),(u32)g_openAt,(u32)g_nav.size(),g_rays);for(Wpn&x:w){void*d=WpnData(x.rec());Log(" %s weapon %s ammo %s clip %d/%d reserve %d rate %d range %d cur=%d",Owned(x)?"OWN":"   ",RecName(x.rec()),RecName(x.ammo()),x.clip(),DbInt(d,"ShotsPerClip",-1),AmmoOf(pl,x.ammo()),DbInt(d,"FireRate",-1),DbInt(d,"Range",-1),CurWpn(pl).o==x.o);}}}
  int gs=GameState();if(!al){if(m.live){m.live=false;b->diedT=now;if(b->br.lad){Log("bot%d died on a ladder",b->n);LadSay(b->cli,0);b->br.lad=0;m.ladder=false;}float y=0;bool f=Floor(m.pos,3000,&y);Log("bot%d died at %.0f %.0f %.0f, hit %d ms ago, falling %.0f, floor %s%.0f below",b->n,m.pos.x,m.pos.y,m.pos.z,b->br.hurtT?(int)(now-b->br.hurtT):-1,b->br.vy,f?"":"none/",m.pos.y-y);for(Boom&q:g_booms)if(Len(q.p-m.pos)<1200)Log("  %s grenade, thrown %d ms ago, meant to land %.0f away",q.by==b->player?"OWN":"other",(int)(now-q.t),Len(q.p-m.pos));}
    if((gs==6||gs==7||gs==8)&&now-b->diedT>RespawnMs()&&now-m.ask>1500){m.ask=now;Out o(112);o.send(b->cli);Log("bot%d asks to spawn after %u ms (rule %u)",b->n,(u32)(now-b->diedT),(u32)RespawnMs());}return;}
  if(!m.live){m.live=true;V3 p=PosOf(pl);b->br=Brain();Brain&n=b->br;n.cover=-1;n.lastU=n.lastL=-1;n.role=b->n%3;b->lives++;n.hp=Health(pl)+Armor(pl)*0.5f;n.grenT=now+4000+rand()%6000;m=Body();m.live=true;m.pos=p;m.last=now;m.ground=true;n.stuckPos=p;n.stuckT=now;g_seeds.push_back(p);Log("bot%d %ls spawned at %.0f %.0f %.0f team %d",b->n,b->name.c_str(),p.x,p.y,p.z,TeamOf(b->cli));return;}
  if(now-m.last<30)return;float dt=(now-m.last)*0.001f;if(dt>0.1f)dt=0.1f;m.last=now;
  if(!m.mech)Feel(b,pl,m,b->br,now);
  V3 was=m.pos;Act(b,b->cli,pl,m,b->br,now,dt);V3 r=(m.pos-was)*(1/max(dt,0.001f));if(Len(r)>1500)r=mk(0,0,0);r.y=0;m.rv=m.rv+(r-m.rv)*0.8f;   // how fast it really went, walls included
  {Brain&n=b->br;float a=atan2f(m.rv.x,m.rv.z);if(now-n.dirLogT>400){if(Len2D(m.rv)>200&&n.wasFast&&fabsf(AngDiff(a,n.dirWas))>2.4f)Log("bot%d turned about: goal %d sees %d strafe %.0f path %u/%u stuck %d dist %.0f",b->n,n.goalKind,n.foeVis,n.strafe,(u32)n.pi,(u32)n.path.size(),n.stuckN,n.foeDist);n.dirLogT=now;n.dirWas=a;n.wasFast=Len2D(m.rv)>200;}}
  if(!m.mech&&ShareTracks(h)){b->br.lastU=b->br.lastL=-1;}Track t[2];int k=Animate(pl,m,b->br,now,t);SendMove(b->cli,pl,m,t,k);}
static int BotId(Bot*b){return b->n;}
static int JoinState(void*c){char*g=(char*)ClientData(c);char*f=g?*(char**)(g+0xd4):0;return f?*(int*)(f+4):-1;}
static void*LoadoutGroup(){void*m=*(void**)(((char*(__cdecl*)())S(0x1011b030))()+0xefc);return m?((void*(__thiscall*)(void*,void*,u32))S(0x100958b0))(*(void**)S(0x103178d8),m,0):0;}
static void DumpLoadouts(char*cd){static bool done;void*g=LoadoutGroup();if(done||!g)return;done=true;
  Log("loadout group %s mode %s",RecName(g),RecName(*(void**)(((char*(__cdecl*)())S(0x1011b030))()+0xefc)));std::string h;char t[8];for(int i=0;i<12;i++){sprintf(t,"%02x ",*(u8*)(cd+0x84+i));h+=t;}Log("host loadout %s cost %d",h.c_str(),((int(__thiscall*)(void*,void*))S(0x10129cd0))(cd+0x84,g));
  for(int k=0;k<2;k++)for(int i=0;i<64;i++){void*r=DbLink(g,k?"GearItems":"WeaponItems",i);if(!r)break;Log("  %s %d %s cost %d",k?"gear":"item",i,RecName(r),((int(__cdecl*)(void*,u32))S(k?0x10129b20:0x10129aa0))(g,i));}}
// Even sides: alternate bots around the host, using the server's own team assignment. Only between lives, never mid-fight.
// Kits a player could buy for the default 15 points: weapon, weapon, grenades, armour (3rd last model/gear bytes stay at default)
static const u8 KITS[][5]={{1,255,10,255,1},{2,7,10,9,0},{5,7,10,255,1},{6,0,8,255,1},{7,4,9,255,2},{3,4,9,10,1},{3,255,10,255,2},{2,0,10,255,1},{5,4,11,255,1},{1,7,9,8,0}};
static void Kit(Bot*b,u8*k){const u8*q=KITS[(b->n*3+b->lives)%10];u8 r[12]={q[0],q[1],q[2],q[3],255,255,0,0,0,255,255,q[4]};memcpy(k,r,12);}
static void Side(Bot*b,DWORD now){if(now-b->teamT<700||!g_hostCli)return;b->teamT=now;char*h=(char*)ClientData(g_hostCli),*c=(char*)ClientData(b->cli);if(!h||!c)return;DumpLoadouts(h);if(b->player&&Alive(b->player))return;
  if(void*g=LoadoutGroup()){u8 k[12];Kit(b,k);if(memcmp(c+0x84,k,12)){int cost=((int(__thiscall*)(void*,void*))S(0x10129cd0))(k,g);if(cost<=15&&cost>0){memcpy(c+0x84,k,12);((void(__thiscall*)(void*))S(0x100d7f10))(c);}else Log("kit cost %d",cost);}}
  if(!TeamGame())return;u8 ht=*(u8*)(h+0x68);if(ht>1)return;
  u8 want=(b->n&1)?ht:(u8)(1-ht);if(*(u8*)(c+0x68)==want)return;u8 old=*(u8*)(c+0x68);*(u8*)(c+0x78)=want;((void(__thiscall*)(void*))S(0x100d7f10))(c);Log("bot%d team %d -> %d (host %d)",b->n,old,*(u8*)(c+0x68),ht);}
// After a round or map change the engine waits for each client to report that it has loaded; a bot has nothing to load.
static void EnterWorld(Bot*b){if(b->player||*(u32*)((char*)SrvMgr()+0x274))return;b->wantEnter=false;*(u32*)(b->conn+0x1c)=2;*(u8*)(b->conn+0x20)=0;
  u32 r=((u32(__cdecl*)(void*,u32))E(0x4429f7))(b->cli,3);Log("bot %ls enters: %u state=%d player=%p",b->name.c_str(),r,b->cli[0x21],b->player);}
static void Think(Bot*b,DWORD now){
  if(now-b->ping>2000){b->ping=now;Msg k;k.id=245;k.t=now;k.d.put(1,8);Send(b->cli,k);}   // answer the server keepalive
  int st=JoinState(b->cli);if(st!=b->st){Log("bot%d join state %d -> %d (host %d)",b->n,b->st,st,g_hostCli?JoinState(g_hostCli):-1);b->st=st;}
  if(st>=10)Side(b,now);
  if(b->player)b->wantEnter=false;
  if(b->wantEnter&&now-g_hostEnterT>2500u)EnterWorld(b);
  while(b->next<g_host.size()&&now-b->born>=(g_host[b->next].t-g_host[0].t<4000?(g_host[b->next].t-g_host[0].t)*2:0)+b->next*40&&now-g_host[b->next].t>400u+b->n*60){Msg m=g_host[b->next];
    if(m.t>=g_hostEnterT&&g_hostEnterT&&!b->player)break;b->next++;m=Personalise(m,b);Log("  bot%d <- id=%u bits=%u %s",b->n,m.id,(u32)m.d.b.size(),Hex(m.d,60).c_str());
    // 245/4 and 245/8 prove a remote player has unmodified files. A bot lives in the server and has no files, so it just moves on.
    u32 sub=m.d.get(0,8);if(m.id==245&&(sub==4||sub==8)){void*gd=ClientData(b->cli);if(gd)((bool(__thiscall*)(void*,u32))S(0x100d4960))(gd,sub==4?6:9);}else Send(b->cli,m);}
  if(b->player)Live(b,now);}
// ---------------------------------------------------------------- shell hooks
template<class T>static void Slot(char*vt,int off,void*h,T&o){void**p=(void**)(vt+off);if(*p==h)return;DWORD q;VirtualProtect(p,4,PAGE_READWRITE,&q);o=(T)*p;*p=h;VirtualProtect(p,4,q,&q);}
static int Fault(const char*w,EXCEPTION_POINTERS*e){static int n;if(n++<40)Log("FAULT in %s: %08lx at %p (exe/sv+%x) addr %08lx",w,e->ExceptionRecord->ExceptionCode,e->ExceptionRecord->ExceptionAddress,(u32)((char*)e->ExceptionRecord->ExceptionAddress-g_sv),(u32)(e->ExceptionRecord->NumberParameters>1?e->ExceptionRecord->ExceptionInformation[1]:0));return 1;}
static void Decode100(void*m,const Msg&x){u32 fl=x.d.get(32,8);{u32 c=x.d.get(0,32)-GetTickCount();if(!g_haveClock||abs((int)(c-g_clock))>150)g_clock=c;g_haveClock=true;}static int n;
  if((fl&16)&&!g_people.empty()){void*h=0;for(Person&q:g_people)if(q.cli==g_hostCli)h=*(void**)(q.pl+4);if(!h)return;size_t p=40+((fl&4)?1:0);if(fl&8){p+=48;p+=x.d.get(p,1)?33:1;p+=48;}
    int c=x.d.get(p,8);p+=8;std::string o;char t[200];while(c--&&p<x.d.b.size()){u32 id=x.d.get(p,8);p+=8;if(id==255)continue;u32 ws=x.d.get(p,32);p+=32;u32 on=x.d.get(p,1);p++;if(on){u32 a=x.d.get(p,32);p+=32;u32 e=x.d.get(p,1);p++;u32 tm=0;if(e){tm=x.d.get(p,32);p+=32;}u32 lp=x.d.get(p,1);p++;float rate=1;if(x.d.get(p,1)){u32 u=x.d.get(p+1,32);memcpy(&rate,&u,4);p+=32;}p++;char nm[96]="?";if(h)AnimName(h,a,nm,96);sprintf(t," [t%u ws%d %u:%s t=%d loop=%u r=%.2f]",id,(int)ws,a,nm,e?(int)tm:-1,lp,rate);}else sprintf(t," [t%u ws%d off]",id,(int)ws);o+=t;}
    Log("host anim%s main=%u",o.c_str(),x.d.get(p,8));}
  if(g_show&&(fl&8)){RSeek(m,48+((fl&4)?1:0));Q4 q={0,0,0,1};VF<void*(__thiscall*)(void*,Q4*)>(m,0x5C)(m,&q);RSeek(m,0);g_hostYaw=atan2f(2*(q.x*q.z+q.w*q.y),1-2*(q.x*q.x+q.y*q.y));}
  {static u32 lcr=2;u32 cr=(fl&32)?x.d.get(x.d.b.size()-211+8+192+1,1):lcr;bool ch=cr!=lcr;if(fl&32)lcr=cr;if(!(fl&8)||(n++%40&&!ch))return;}RSeek(m,48+((fl&4)?1:0));Q4 q={0,0,0,0};V3 v={0,0,0};VF<void*(__thiscall*)(void*,Q4*)>(m,0x5C)(m,&q);u32 bit=RBits(m,1)&1;if(bit)RBits(m,32);VF<void*(__thiscall*)(void*,V3*)>(m,0x54)(m,&v);RSeek(m,0);
  size_t e=x.d.b.size();V3 p={0,0,0},s={0,0,0};if(fl&32){size_t k=e-211+8;u32 u[6];for(int i=0;i<6;i++)u[i]=x.d.get(k+32*i,32);memcpy(&p,u,12);memcpy(&s,u+3,12);}
  float y=0;bool f=(fl&32)&&Floor(p,300,&y);if(fl&32){static int lc=-1;int cr=x.d.get(e-211+8+192+1,1);if(cr!=lc||n%40==1){lc=cr;V3 v3=v;Log("host stance crouch=%d eye %.1f above origin, origin %.1f above floor",cr,v3.y-p.y,p.y-y);}}Log("host move fl=%02x rot=%.3f %.3f %.3f %.3f bit=%u vec=%.3f %.3f %.3f pos=%.1f %.1f %.1f vel=%.0f %.0f %.0f floor=%d half=%.1f",fl,q.x,q.y,q.z,q.w,bit,v.x,v.y,v.z,p.x,p.y,p.z,s.x,s.y,s.z,f,p.y-y);}
static void OnHost(void*cli,void*m){Msg x=Capture(m);if(x.id==100)Decode100(m,x);if(x.id!=100)Log("host id=%u bits=%u %s",x.id,(u32)x.d.b.size(),Hex(x.d,x.id==245?230:60).c_str());
  if(x.id==103&&g_hostName.empty())for(size_t p=0;p+16<=x.d.b.size();p+=16){u32 c=x.d.get(p,16);if(!c)break;g_hostName+=(wchar_t)c;}
  if(!g_lobbyT&&x.id==245&&x.d.get(0,8)==0x0A)g_lobbyT=GetTickCount();
  if(x.id==183||x.id==185){char t[200];int k=0;for(size_t p=0;p+8<=x.d.b.size()&&k<199;p+=8){t[k]=(char)x.d.get(p,8);if(!t[k])break;k++;}t[k]=0;char*c=strrchr(t,92);c=c?c+1:t;char*e=strrchr(c,46);if(e)*e=0;strcpy(g_map,c);Log("map is %s",g_map);}
  if(Mirrored(x))g_host.push_back(x);}
static void __fastcall h_msg(void*s,void*,void*cli,void*m){g_shell=s;if(cli==g_hostCli)__try{OnHost(cli,m);}__except(Fault("capture",GetExceptionInformation())){}o_msg(s,cli,m);}
static void __fastcall h_add(void*s,void*,void*c){g_shell=s;if(!g_hostCli){g_hostCli=c;Log("host client %p",c);}o_add(s,c);}
static void __fastcall h_rem(void*s,void*,void*c){Log("remove %p",c);for(size_t i=0;i<g_bots.size();i++)if(g_bots[i]->cli==c){delete g_bots[i];g_bots.erase(g_bots.begin()+i);break;}if(c==g_hostCli){g_hostCli=0;g_hostEnterT=0;g_host.clear();g_hostName.clear();g_lobbyT=0;}o_rem(s,c);}
// the server can replace a player object while the client stays, so the live object is looked up from the client every frame
static std::vector<void*>g_clis;
static char*PlayerOf(void*cli){__try{char*s=(char*)LTServer();void*h=VF<void*(__thiscall*)(void*,void*)>(s,0x1CC)(s,cli);return h?(*(char*(__cdecl**)(void*))(s+0x5C))(h):0;}__except(1){return 0;}}
static void Refresh(){g_people.clear();for(void*c:g_clis){char*p=PlayerOf(c);if(p&&*(void**)(p+4)){Person q={c,p};g_people.push_back(q);}for(Bot*b:g_bots)if(b->cli==c&&b->player!=p){Log("bot%d player object %p -> %p",b->n,b->player,p);b->player=p;if(p){b->body.live=false;b->br=Brain();b->br.cover=-1;}}}}
static void*__fastcall h_enter(void*s,void*,void*c){void*r=o_enter(s,c);Log("enter cli=%p player=%p",c,r);if(c==g_hostCli){g_serverGen++;g_hostEnterT=GetTickCount();for(size_t i=0;i<g_bots.size();i++){Bot*b=g_bots[i];b->wantEnter=true;if(b->cli[0x21]==2)EnterWorld(b);}}else for(Bot*b:g_bots)if(b->cli==c)b->player=(char*)r;if(r){Person p={c,(char*)r};g_people.push_back(p);g_clis.push_back(c);}return r;}
static void __fastcall h_exit(void*s,void*,void*c){Log("exit cli=%p",c);for(size_t i=0;i<g_clis.size();i++)if(g_clis[i]==c){g_clis.erase(g_clis.begin()+i);break;}for(size_t i=0;i<g_people.size();i++)if(g_people[i].cli==c){g_people.erase(g_people.begin()+i);break;}for(Bot*b:g_bots)if(b->cli==c)b->player=0;o_exit(s,c);}
// Entering a match, the server compares a remote player's file checksum with its own. Bots run inside the server and use its files,
// so their answer is the server's own value. Everyone else is still checked as usual.
typedef u32(__thiscall*SumFn)(void*,void*,void*,char*);static SumFn o_sum;
static u32 __fastcall h_sum(void*t,void*,void*msg,void*tmp,char*cd){u32 v=o_sum(t,msg,tmp,cd);if(cd&&IsBot(*(void**)(cd+0x1c)))VF<u32(__thiscall*)(void*,u32*)>(LTServer(),0x198)(LTServer(),&v);return v;}
static volatile long g_frames,g_msgs;
static void WorldFrame(DWORD now){static DWORD te;static int gs=-9;int g=GameState();if(g!=gs){Log("game state %d -> %d mode=%d %s ents=%u",gs,g,ModeType(),RecName(*(void**)(((char*(__cdecl*)())S(0x1011b030))()+0xefc)),(u32)g_ents.size());gs=g;if(g==6){int c[C_COUNT]={0};for(Ent&e:g_ents)c[e.cls]++;for(int i=0;i<C_COUNT;i++)if(c[i])Log("  %d x %s",c[i],CLS[i].name);for(Ent&e:g_ents)if(e.cls==C_TURRET){V3 p={0,0,0};EntPos(e,&p);Log("  turret %p at %.0f %.0f %.0f",e.o,p.x,p.y,p.z);}}}
  if(g_clis.empty()){g_seeds.clear();g_nav.clear();g_cell.clear();g_open.clear();g_openAt=0;g_navFile.clear();return;}
  if(g_navFile.empty())NavLoad(g_map);for(V3 p:g_seeds)Seed(p);g_seeds.clear();static bool st;if(g_nav.empty())st=false;if(!st&&!g_nav.empty()){st=true;V3 p;for(Ent&e:g_ents)if((e.cls==C_CP||e.cls==C_BASE||e.cls==C_WEAPON||e.cls==C_REFILL||e.cls==C_START)&&EntPos(e,&p))Seed(p+mk(0,40,0));LadCollect();for(LadBox&l:g_box){V3 a=l.p-l.f*85,c=l.p+l.f*39;Seed(mk(a.x,l.hi-60,a.z));Seed(mk(c.x,l.lo+170,c.z));}}
  static DWORD ts;if(now-ts>5000){ts=now;Log("sense: hostile %d range %d view %d clear %d people %u",g_sn[0],g_sn[1],g_sn[2],g_sn[3],(u32)g_people.size());}
  if(!g_navDone)g_marked=false;NavWork(4);if(g_navDone&&!g_marked)MarkReach();if(now-te>250){te=now;TraceEnts();for(Person&q:g_people)DumpAnims(*(void**)(q.pl+4));}}
// The lobby's Max Players is the limit for people and bots together. Bots fill the empty places and leave again when people join or the limit drops.
static int MaxPlayers(){int v=*(int*)(((char*(__cdecl*)())S(0x1011b030))()+0x20c);return v<1||v>16?16:v;}
static void Fill(DWORD now){static DWORD t;if(!g_hostCli||!g_lobbyT||now-g_lobbyT<=1500||now-t<150)return;t=now;int all=*(int*)((char*)SrvMgr()+0x488),bots=(int)g_bots.size(),people=max(1,all-bots),cap=MaxPlayers();
  int want=max(0,cap-people-g_free);if(g_count>0)want=min(want,g_count);want=min(want,15);
  static int lw=-1,lc,lp;if(want!=lw||cap!=lc||people!=lp){lw=want;lc=cap;lp=people;Log("lobby size %d, people %d: %d bots wanted, %d here",cap,people,want,bots);}
  if(bots<want)AddBot();
  else if(bots>want&&!*(u32*)((char*)SrvMgr()+0x274)){Bot*b=g_bots.back();Log("bot '%ls' leaves to make room",b->name.c_str());((void(__thiscall*)(void*,void*))E(0x442a8a))(SrvMgr(),b->cli);}}   // the engine's own "client left"
static void Frame(){DWORD now=GetTickCount();g_frames++;Fill(now);Refresh();WorldFrame(now);void*sm=*(void**)S(0x103319a0);if(sm)Slot(*(char**)sm,0x44,(void*)h_sum,o_sum);for(size_t i=0;i<g_bots.size();i++)Think(g_bots[i],now);}
static void __fastcall h_upd(void*s,void*){g_shell=s;o_upd(s);if(!g_bots.empty())GoreFrame();__try{Frame();}__except(Fault("frame",GetExceptionInformation())){}}
// ILTServer::GetClientAddr reads the network handle unguarded; bots have none, so give them 127.0.0.x
typedef u32(__thiscall*AddrFn)(void*,void*,u8*,unsigned short*);static AddrFn o_caddr;
static u32 __fastcall h_caddr(void*t,void*,void*c,u8*ip,unsigned short*port){
  if(c&&ip&&port&&!*(void**)(*(char**)((char*)c+0x38)+0x24)){ip[0]=127;ip[1]=0;ip[2]=0;ip[3]=(u8)(2+((u8*)c)[0x20]);*port=(unsigned short)(28000+((u8*)c)[0x20]);return 0;}
  return o_caddr(t,c,ip,port);}
// Server -> client traffic (trace)
static bool IsBotFrameSpam(void*m){RSeek(m,0);u32 id=RBits(m,8)&255;RSeek(m,0);static int seen[256];return !(id>=240||seen[id]++<(id==109?200:6));}
static void TraceOut(void*m,void*c){Msg x=Capture(m);char h[260];int k=0;for(size_t p=0;p<x.d.b.size()&&k<240;p+=8)k+=sprintf(h+k,"%02x",x.d.get(p,8));h[k]=0;Log("   srv->%s id=%u bits=%u %s",!c?"all":c==g_hostCli?"host":"bot",x.id,(u32)x.d.b.size(),h);}
typedef u32(__thiscall*StcFn)(void*,void*,void*,u32);static StcFn o_stc;static int g_trace=1;
static void SpawnMsg(void*m,void*c){RSeek(m,0);if((RBits(m,8)&255)==248){RBits(m,8);V3 p={0,0,0};VF<void*(__thiscall*)(void*,V3*)>(m,0x58)(m,&p);u32 u[4];for(int i=0;i<4;i++)u[i]=RBits(m,32);Q4 q;memcpy(&q,u,16);
    Log("spawn point for %p: %.1f %.1f %.1f rot %.2f %.2f",c,p.x,p.y,p.z,q.y,q.w);g_seeds.push_back(p);for(Bot*b:g_bots)if(b->cli==c){b->body.spawn=p;b->body.syaw=2*atan2f(q.y,q.w);}}RSeek(m,0);}
static bool FixJoin(void*t,void*m,void*c,u32 fl,u32*res){
  // "player joined" for a bot carries the network address it copied from the host; clear its type so the host accepts it as someone else
  RSeek(m,0);u32 id=RBits(m,8)&255;RSeek(m,0);
    if(id==109){Msg x=Capture(m);const u32 tail=928+512+33;size_t L=x.d.b.size();
      if(L>tail){size_t p=0;while(p+16<=L&&x.d.get(p,16))p+=16;p+=16;while(p+8<=L&&x.d.get(p,8))p+=8;p+=8;u32 who=x.d.get(p,8);bool bot=false;for(Bot*k:g_bots)if(k->cli&&(u8)k->cli[0x20]==who)bot=true;
        size_t q=L-tail+28*32;Log("join notice for client %u bot=%d type=%08x",who,bot,x.d.get(q,32));
        if(bot){for(int i=0;i<32;i++)x.d.b[q+i]=0;void*w,*r=Build(x,&w);*res=r?o_stc(t,r,c,fl):0;Drop(r,w);return true;}}}
  return false;}
static u32 __fastcall h_stc(void*t,void*,void*m,void*c,u32 fl){
  if(g_trace&&m&&!IsBotFrameSpam(m))__try{TraceOut(m,c);}__except(1){}
  if(m&&c)__try{SpawnMsg(m,c);}__except(1){}
  u32 res;if(m&&c&&c==g_hostCli&&!g_bots.empty()&&FixJoin(t,m,c,fl,&res))return res;
  return o_stc(t,m,c,fl);}
// Host client: a joining player is listed only after a direct network link to them is up. Bots have none, so report theirs as ready.
struct Blob{u32 d[29];};
typedef void(__thiscall*JoinFn)(void*,u32,Blob,u32,u32,void*,u8*);static JoinFn o_join;
typedef void(__thiscall*PartFn)(void*,u32,Blob,void*);static PartFn o_part;
static void __fastcall h_join(void*t,void*,u32 lu,Blob b,u32 id,u32 x,void*cb,u8*ctx){
  bool bot=false;for(Bot*k:g_bots)if(k->cli&&(u8)k->cli[0x20]==ctx[0])bot=true;
  char*gc=(char*)GetModuleHandleA("gameclient.dll");
  if(bot&&gc&&cb){char*want=gc+0x90af0;void**vt=*(void***)cb;for(int i=0;i<48;i++)if(vt[i]==want){
    b.d[28]=0xB0700000|ctx[0];memcpy(ctx+0x130,&b,sizeof b);Log("bot client %d confirmed on host",ctx[0]);
    ((void(__thiscall*)(void*,Blob,u8*))want)(cb,b,ctx);return;}Log("join callback not found");}
  o_join(t,lu,b,id,x,cb,ctx);}
static void __fastcall h_part(void*t,void*,u32 u,Blob b,void*cb){if((b.d[28]&0xFFFFFF00)==0xB0700000)return;o_part(t,u,b,cb);}
// Removing a player who has no network record on the host crashes the game; skip it for bots.
static PartFn o_drop;
static void __fastcall h_drop(void*t,void*,u32 u,Blob b,void*cb){if(!((void*(__thiscall*)(void*,Blob))E(0x474812))(t,b)){Log("no network record to remove");return;}o_drop(t,u,b,cb);}
static bool Supported(){static const u8 a[]={0x56,0x57};return !memcmp(E(0x4426c9),a,2)&&*(u8*)S(0x100013a0)==0x51&&*(u8*)S(0x10068830)==0x53;}
static void NewServer(){g_serverGen++;for(Bot*b:g_bots)delete b;g_bots.clear();g_people.clear();g_clis.clear();g_ents.clear();g_noise.clear();g_booms.clear();g_host.clear();g_hostName.clear();g_seeds.clear();g_nav.clear();g_cell.clear();g_open.clear();g_openAt=0;g_navFile.clear();g_clr.clear();g_seen.clear();g_peers.clear();g_hostCli=0;g_shell=0;g_lobbyT=0;g_hostEnterT=0;}
static DWORD WINAPI Main(void*){HMODULE last=0;for(int k=0;;Sleep(5)){if(g_sv&&++k%1000==0)Log("hb frames=%ld lobbyT=%lu bots=%u queue=%u slot=%p",g_frames,g_lobbyT,(u32)g_bots.size(),(u32)g_host.size(),*(void**)S(0x102A9E10));HMODULE m=GetModuleHandleA("gameserver.dll");if(m==last)continue;last=m;NewServer();g_sv=(char*)m;Log("gameserver.dll at %p",m);if(!m)continue;
  if(!Supported()){Log("unsupported game version - BotMod disabled");continue;}
  char*vt=S(0x102A9D20);Slot(vt,0xF4,(void*)h_msg,o_msg);Slot(vt,0xDC,(void*)h_enter,o_enter);Slot(vt,0xE0,(void*)h_exit,o_exit);Slot(vt,0xC8,(void*)h_add,o_add);Slot(vt,0xCC,(void*)h_rem,o_rem);Hook<C_COUNT-1>::set();Slot(vt,0xF0,(void*)h_upd,o_upd);Slot(E(0x675838),0,(void*)h_caddr,o_caddr);Slot(E(0x67580C),0,(void*)h_stc,o_stc);Slot(E(0x678A58),0,(void*)h_join,o_join);Slot(E(0x678A60),0,(void*)h_part,o_part);Slot(E(0x678C78),0,(void*)h_drop,o_drop);GoreHook();Log("hooks installed");}}
BOOL WINAPI DllMain(HINSTANCE h,DWORD r,void*){if(r==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(h);InitializeCriticalSection(&g_cs);g_t0=GetTickCount();
  GetModuleFileNameA(h,g_dir,MAX_PATH);*strrchr(g_dir,'\\')=0;*strrchr(g_dir,'\\')=0;std::string d=g_dir,ini=d+"\\botmod.ini";
  g_count=GetPrivateProfileIntA("Bots","Count",0,ini.c_str());g_free=max(0,(int)GetPrivateProfileIntA("Bots","KeepFree",0,ini.c_str()));g_skill=max(0,min(100,(int)GetPrivateProfileIntA("Bots","Skill",60,ini.c_str())))/100.f;g_gore=GetPrivateProfileIntA("Game","Gore",1,ini.c_str());srand(GetTickCount());{char e[8]={0};g_show=GetEnvironmentVariableA("BOTMOD_DEMO",e,8)&&e[0]==49;if(g_show)Log("DEMO MODE: bots do not play");}g_ladTest=GetPrivateProfileIntA("Debug","Ladders",0,ini.c_str())!=0;if(GetPrivateProfileIntA("Debug","Log",1,ini.c_str()))g_log=fopen((d+"\\logs\\botmod.log").c_str(),"w");
  Log("BotMod attached, bots=%d (0 fills the lobby), keep free %d",g_count,g_free);CloseHandle(CreateThread(0,0,Main,0,0,0));}return TRUE;}
