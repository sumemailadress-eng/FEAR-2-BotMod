// The bot's body: engine queries (ray tests) and the client messages a real player's game would send.
#include <math.h>
struct Q4{float x,y,z,w;};
static V3 operator+(V3 a,V3 b){V3 r={a.x+b.x,a.y+b.y,a.z+b.z};return r;}
static V3 operator-(V3 a,V3 b){V3 r={a.x-b.x,a.y-b.y,a.z-b.z};return r;}
static V3 operator*(V3 a,float s){V3 r={a.x*s,a.y*s,a.z*s};return r;}
static V3 mk(float x,float y,float z){V3 r={x,y,z};return r;}
static float Len(V3 a){return sqrtf(a.x*a.x+a.y*a.y+a.z*a.z);}
static float Len2D(V3 a){return sqrtf(a.x*a.x+a.z*a.z);}
static float Dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V3 Norm(V3 a){float l=Len(a);return l>1e-4f?a*(1/l):mk(0,0,1);}
static V3 DirOf(float yaw,float pitch){return mk(sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch));}
static float AngDiff(float a,float b){float d=fmodf(a-b,6.2831853f);if(d>3.1415927f)d-=6.2831853f;if(d<-3.1415927f)d+=6.2831853f;return d;}
// ---- ray test (ILTServer slot 0x94)
struct RayQ{V3 from,to;u32 flags;void*filter,*poly;void*user1;void*user;void*user2;};
struct RayI{V3 p,n;float d;void*obj;u32 poly,surf;void*block;u32 pad[4];};
struct Person{void*cli;char*pl;};static std::vector<Person>g_people;   // everybody in the match
static bool Movable(void*h);
static bool __cdecl RayFilter(void*obj,void*){return !Movable(obj);}
static int g_rays;
static bool Ray(V3 a,V3 b,RayI*out=0){RayQ q;memset(&q,0,sizeof q);q.from=a;q.to=b;q.flags=7;q.filter=(void*)RayFilter;RayI i;memset(&i,0,sizeof i);i.poly=i.surf=~0u;g_rays++;
  void*s=LTServer();bool h=VF<bool(__thiscall*)(void*,RayQ*,RayI*)>(s,0x94)(s,&q,&i);if(out)*out=i;return h;}
static bool Clear(V3 a,V3 b){return !Ray(a,b);}
static bool Floor(V3 p,float down,float*y,V3*n=0){RayI i;if(!Ray(p,mk(p.x,p.y-down,p.z),&i))return false;if(y)*y=i.p.y;if(n)*n=i.n;return true;}
// ---- message writer
struct Out{void*w;Out(u32 id){w=0;((void(__thiscall*)(void**))S(0x100013a0))(&w);bits(id,8);}
  void bits(u32 v,u32 n){VF<void(__thiscall*)(void*,u32,u32)>(w,0x24)(w,v,n);}
  void f(float x){u32 v;memcpy(&v,&x,4);bits(v,32);}
  void v3(V3 p){f(p.x);f(p.y);f(p.z);}
  void cvec(V3 p){VF<void(__thiscall*)(void*,V3*)>(w,0x40)(w,&p);}
  void crot(Q4 q){VF<void(__thiscall*)(void*,Q4*)>(w,0x48)(w,&q);}
  void cpos(V3 p){VF<void(__thiscall*)(void*,V3*)>(w,0x44)(w,&p);}
  void rec(void*r){VF<void(__thiscall*)(void*,void*,void*)>(w,0x54)(w,Db(),r);}
  void obj(void*h){VF<void(__thiscall*)(void*,void*)>(w,0x4c)(w,h);}
  void send(void*cli){void*r=VF<void*(__thiscall*)(void*)>(w,0x1C)(w);if(r){VF<void(__thiscall*)(void*)>(r,4)(r);RSeek(r,0);o_msg(g_shell,cli,r);VF<void(__thiscall*)(void*)>(r,8)(r);}
    VF<void(__thiscall*)(void*)>(w,8)(w);w=0;}};
static u32 g_clock;static bool g_haveClock;              // host's message clock minus our tick count
static u32 Stamp(){return GetTickCount()+g_clock;}
static int GameState(){char*g=*(char**)S(0x10331a08);return g?*(int*)(g+0x5c):-1;}
static bool Alive(char*pl){return pl&&*(u8*)(pl+0xf08)==1;}
struct Body{bool mech=false;float half=95.1f;V3 rv={0,0,0};V3 safe;bool hasSafe=false;V3 pos,vel,spawn;float syaw;float yaw=0,pitch=0,yv=0,pv=0;bool ground,crouch,live,ladder;DWORD last,ask;u8 surf;};
struct Track{int id,ws,anim;bool loop;float rate;bool restart;};       // one playing animation: 27 upper body, 23 legs
static const float DUCK_DROP=34;                         // a crouching player is a shorter box, so its centre sits this much lower
// Each respawn the server makes the arm and leg tracks anew as "local only": players never receive them and see a bot sliding around in one pose. Share them again.
static bool ShareTracks(void*h){bool c=false;char*root=(char*)h+0xcc,*t=*(char**)root;for(int g=0;g<8&&t&&t!=root;g++,t=*(char**)t){u8 id=*(u8*)(t+0x18);if((id==23||id==27)&&*(void**)(t+0x20)==*(void**)((char*)h+0xec)&&(*(u8*)(t+0x19)&0x40)){*(u8*)(t+0x19)&=~0x40;c=true;}}return c;}
static void SendMove(void*cli,char*pl,Body&b,const Track*tr,int nt){
  char*cd=(char*)ClientData(cli);if(!cd)return;Out o(100);o.bits(Stamp(),32);o.bits(4|8|0x20|(nt?0x10:0),8);o.bits(1,1);
  float cy=cosf(b.yaw/2),sy=sinf(b.yaw/2),cp=cosf(-b.pitch/2),sp=sinf(-b.pitch/2);Q4 q={cy*sp,sy*cp,-sy*sp,cy*cp};o.crot(q);o.bits(0,1);o.cvec(b.pos+mk(0,b.mech?b.half*0.8f:b.crouch?10.f:65.3f,0));
  if(nt){o.bits(nt,8);for(int i=0;i<nt;i++){o.bits(tr[i].id,8);o.bits(tr[i].ws,32);o.bits(1,1);o.bits(tr[i].anim,32);o.bits(tr[i].restart?1:0,1);if(tr[i].restart)o.bits(0,32);o.bits(tr[i].loop,1);o.bits(1,1);o.f(tr[i].rate);}o.bits(23,8);}
  o.bits(*(u8*)(cd+0x11d),8);o.v3(b.pos-mk(0,!b.mech&&b.crouch?DUCK_DROP:0.f,0));o.v3(b.mech||b.ladder?b.vel:mk(b.rv.x,b.vel.y,b.rv.z));o.bits(b.ground?1:0,1);o.bits(b.crouch?1:0,1);o.bits(!b.ground&&!b.ladder&&b.vel.y>0?1:0,1);o.bits(b.ground?27:0,8);o.send(cli);}
// people, their weapons, and things lying around are not walls
static bool Movable(void*h){for(Person&q:g_people)if(*(void**)(q.pl+4)==h)return true;bool model=*(u8*)((char*)h+0x10)==1;
  V3 p;GetPos(h,&p);for(Person&q:g_people){V3 a;void*x=*(void**)(q.pl+4);if(!x)continue;GetPos(x,&a);V3 d=p-a;if(model?Len2D(d)<130&&fabsf(d.y)<200:Len2D(d)<20&&fabsf(d.y)<110)return true;}
  if(!model)return false;
  for(Ent&e:g_ents)if((e.cls==C_WEAPON||e.cls==C_AMMO||e.cls==C_GEAR||e.cls==C_FLAG)&&ObjOf(e.o)==h)return true;return false;}
