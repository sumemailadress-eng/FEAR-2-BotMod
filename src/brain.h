// The bot's mind: senses, aiming, weapons, cover, flanking and getting around.
static float R01(){return rand()/(float)RAND_MAX;}static float R11(){return R01()*2-1;}
static float g_skill=0.6f;                              // 0 easy .. 1 hard (botmod.ini)
enum{A_AIM,A_FIRE,A_RELOAD,A_SELECT,A_THROW,A_MELEE};
struct Brain{std::vector<int>path;size_t pi;V3 goal;DWORD pathT,thinkT,senseT;int goalKind;
  char*foe;V3 foePos,foeVel;DWORD foeSeen,foeFirst;bool foeVis;float foeDist;
  float errY,errP;DWORD errT;DWORD nextShot,pauseT;int burst;DWORD reloadT;void*reloadW,*reloadA;DWORD switchT,busyT;
  int cover;bool lowCover;DWORD coverT,peekT;bool peek;int peekNode;DWORD strafeT;float strafe;DWORD stuckT;V3 stuckPos;int stuckN;DWORD grenT;int grenStep;void*grenW,*grenA;V3 grenDir,grenEnd;int gait,legDir;DWORD gaitT,airT,landT,jumpT,dirT,upT,legT;bool jump;
  float hp;DWORD hurtT;V3 hurtDir;int act;DWORD actT;int lastU,lastL;DWORD animT;bool wantCrouch,sprint;DWORD roamT;float vy;bool armed;DWORD objT;int side;int role;float lookYaw;DWORD lookT;DWORD meleeT;std::string dbg;char*useO;DWORD useT,useNext;int useKind;const char*useAnim;DWORD freeT;V3 freeTo;bool climb;V3 climbTo;DWORD climbT,noOutT,glanceT,bumpT;int bumpN;float weave;DWORD syncT,sideT;V3 srvWas,myWas,sideV;bool sideFlip;DWORD duckT,dirLogT;float dirWas;bool wasFast;int lad,ladSt;bool ladUp,ladR;DWORD ladT,ladT0,ladStep,ladWait,ladHold,ladOff;V3 ladA;const char*ladAnim;};
static int g_teams=-1;                                  // -1 automatic
static bool Foe(void*a,void*b){if(a==b)return false;if(g_teams==0||(g_teams<0&&!TeamGame()))return true;int x=TeamOf(a),y=TeamOf(b);return x>1||y>1||x!=y;}
static V3 PosOf(char*pl){V3 p={0,0,0};GetPos(*(void**)(pl+4),&p);return p;}
static Person*PersonOf(char*pl){for(Person&p:g_people)if(p.pl==pl)return&p;return 0;}
static bool Exists(char*pl){return PersonOf(pl)!=0&&Alive(pl);}
static bool InMech(char*pl){if(pl)for(Ent&e:g_ents)if(e.cls==C_MECH){Mech m={*(char**)(e.o+0x10)};if(m.c&&m.driver()==pl&&m.state()==2)return true;}return false;}   // armour shrugs off bullets: explosives only
// the game lists, per target, which damage types can or cannot hurt it (mechs ignore most of them)
static void*AmmoData(void*am){return am?((void*(__thiscall*)(void*,void*,u32))S(0x1011d810))(WpnMgr(),am,0):0;}
static bool InMask(void*mask,void*type){void*m=*(void**)S(0x10333dcc);return m&&((bool(__thiscall*)(void*,void*,void*))S(0x10125360))(m,mask,type);}
static bool TypeHurts(void*t,char*pl){if(!t)return false;void*no=*(void**)(pl+0x3c),*yes=*(void**)(pl+0x40);return !(no&&InMask(no,t))&&(!yes||InMask(yes,t));}
static bool Hurts(void*am,char*pl){void*d=AmmoData(am);if(!d)return true;void*a=DbLink(d,"InstDamage_Type"),*b=DbLink(d,"AreaDamage_Type");return (!a&&!b)||TypeHurts(a,pl)||TypeHurts(b,pl);}
static float EyeH(const Body&b){return b.mech?b.half*0.8f:b.crouch?10.f:65.3f;}
struct Noise{V3 p;DWORD t;char*who;};static std::vector<Noise>g_noise;       // recent gunfire, heard by everyone nearby
static void Hear(V3 p,char*who){DWORD n=GetTickCount();if(g_noise.size()>64)g_noise.erase(g_noise.begin(),g_noise.begin()+32);for(Noise&q:g_noise)if(q.who==who){q.p=p;q.t=n;return;}Noise q={p,n,who};g_noise.push_back(q);}
static bool Sees(V3 eye,char*pl){V3 p=PosOf(pl);return Clear(eye,p+mk(0,62,0))||Clear(eye,p+mk(0,10,0));}
static int g_sn[5];   // enemies considered: alive+hostile, in range, in view, clear line; last = nearest distance
static void SightLog(V3 eye,char*pl,float l){static DWORD t;DWORD now=GetTickCount();if(now-t<700)return;t=now;V3 p=PosOf(pl)+mk(0,62,0);RayI i;if(!Ray(eye,p,&i))return;int ty=i.obj?*(u8*)((char*)i.obj+0x10):-1;V3 o={0,0,0};if(i.obj)GetPos(i.obj,&o);Log("sight blocked: enemy %.0f away, hit at %.0f, %.0f short of enemy, obj %p type %d at %.0f %.0f %.0f enemy %.0f %.0f %.0f",l,Len(i.p-eye),Len(p-i.p),i.obj,ty,o.x,o.y,o.z,p.x,p.y-62,p.z);}
static void Sense(void*cli,char*pl,Body&b,Brain&n,DWORD now){
  V3 eye=b.pos+mk(0,EyeH(b),0),f=DirOf(b.yaw,0);float best=1e9f;char*pick=0;bool vis=false;
  for(Person&q:g_people){if(q.pl==pl||!Alive(q.pl)||!Foe(cli,q.cli))continue;g_sn[0]++;V3 p=PosOf(q.pl),d=p-b.pos;float l=Len(d);if(l>9000)continue;g_sn[1]++;
    bool cone=Dot(Norm(mk(d.x,0,d.z)),f)>0.25f||l<280||(q.pl==n.foe&&now-n.foeSeen<1500)||now-n.hurtT<900;if(!cone)continue;g_sn[2]++;if(!Sees(eye,q.pl)){if(l<1500)SightLog(eye,q.pl,l);continue;}g_sn[3]++;
    float s=l*(q.pl==n.foe?0.7f:1.f);if(InMech(q.pl))s=s*2.5f+600;if(s<best){best=s;pick=q.pl;}}
  if(pick){if(pick!=n.foe||now-n.foeSeen>2500){n.foeFirst=now;n.burst=0;}n.foe=pick;vis=true;V3 p=PosOf(pick);if(n.foeVis&&now>n.foeSeen){float dt=(now-n.foeSeen)*0.001f;n.foeVel=n.foeVel*0.5f+(p-n.foePos)*(0.5f/dt);if(Len(n.foeVel)>900)n.foeVel=mk(0,0,0);}else n.foeVel=mk(0,0,0);n.foePos=p;n.foeSeen=now;n.foeDist=Len(p-b.pos);}
  n.foeVis=vis;if(!vis){if(n.foe&&(!Exists(n.foe)||now-n.foeSeen>9000))n.foe=0;
    if(!n.foe||now-n.foeSeen>2500)for(Noise&q:g_noise)if(now-q.t<1200&&q.who!=pl&&Exists(q.who)){Person*w=PersonOf(q.who);if(w&&Foe(cli,w->cli)&&Len(q.p-b.pos)<2600){n.foe=q.who;n.foePos=q.p+mk(R11()*150,0,R11()*150);n.foeSeen=now-1500;n.foeDist=Len(q.p-b.pos);break;}}}}
// ---- weapons
static void Say(void*cli,int st,void*rec,V3 p){Out o(131);o.bits(st,8);o.rec(rec);o.bits(0,8);o.cpos(p);o.send(cli);}
static void Pick(void*cli,char*pl,Body&b,Brain&n,const Wpn&w,DWORD now){Wpn c=CurWpn(pl);if(c.o&&c.o!=w.o)Say(cli,5,c.rec(),b.pos);Out o(129);o.rec(w.rec());o.rec(w.ammo());o.send(cli);Say(cli,4,w.rec(),b.pos);n.switchT=now+650;n.act=A_SELECT;n.actT=now+650;n.reloadT=0;n.burst=0;n.dbg=RecName(w.rec());}
static int Total(char*pl,const Wpn&w){return AmmoOf(pl,w.ammo());}
static float Rate(char*pl,const Wpn&w,float d,char*foe){const WpnInfo&i=Info(w.rec());if(Total(pl,w)<=0)return -1;float s=(float)i.rank;if(d<i.best*0.4f)s-=i.splash?8.f:(i.best>1500?4.f:1.f);else if(d>i.far_)s-=5;else if(d>i.best)s-=3*(d-i.best)/(i.far_-i.best);else s+=1.5f;if(foe&&!Hurts(w.ammo(),foe))s-=12;if(w.clip()<=0)s-=2;return s;}
static void Arm(void*cli,char*pl,Body&b,Brain&n,DWORD now){
  if(now<n.switchT||n.reloadT||n.grenStep)return;Wpn c=CurWpn(pl);std::vector<Wpn>v;ListWpns(pl,v);float d=n.foe?n.foeDist:900,bs=-99,cs=-50;Wpn bw={0};
  for(Wpn&w:v){if(!Owned(w)||!IsGun(w.rec())||Total(pl,w)<=0)continue;float s=Rate(pl,w,d,n.foe&&Exists(n.foe)?n.foe:0);if(w.o==c.o)cs=s;if(s>bs){bs=s;bw=w;}}
  if(bw.o&&(!c.o||!n.armed||!IsGun(c.rec())||(bw.o!=c.o&&bs>cs+1.6f))){n.armed=true;Pick(cli,pl,b,n,bw,now);return;}
  if(!c.o||!IsGun(c.rec()))return;int cap=ClipSize(c.rec()),clip=c.clip(),tot=Total(pl,c);bool quiet=!n.foeVis&&now-n.foeSeen>1500;
  if(clip<cap&&tot>clip&&(clip<=0||(quiet&&clip<cap*0.7f))){n.reloadW=c.rec();n.reloadA=c.ammo();n.reloadT=now+(DWORD)(Info(c.rec()).reload*1000);n.act=A_RELOAD;n.actT=n.reloadT;Say(cli,1,c.rec(),b.pos);}}
static void FinishReload(void*cli,Body&b,Brain&n,DWORD now){if(n.reloadT&&now>=n.reloadT){Say(cli,2,n.reloadW,b.pos);Out o(134);o.rec(n.reloadW);o.rec(n.reloadA);o.send(cli);n.reloadT=0;}}
static void Shoot(void*cli,char*pl,Body&b,Brain&n,DWORD now){
  Wpn w=CurWpn(pl);if(!w.o||!IsGun(w.rec())||now<n.nextShot||now<n.pauseT||n.reloadT||now<n.switchT||w.clip()<=0)return;const WpnInfo&i=Info(w.rec());
  V3 eye=b.pos+mk(0,EyeH(b),0),d=DirOf(b.yaw+R11()*i.spread,b.pitch+R11()*i.spread);
  if(i.splash){RayI h;if(Ray(eye,eye+d*320,&h))return;}
  if(b.mech){static DWORD t;static int lc=-1,shots;shots++;if(now-t>2000){t=now;Log("mech fires %s: clip %d (was %d) shots %d dist %.0f reserve %d foe hp %.0f mech %d",RecName(w.rec()),w.clip(),lc,shots,n.foeDist,Total(pl,w),n.foe&&Exists(n.foe)?Health(n.foe):-1.f,n.foe&&InMech(n.foe));lc=w.clip();shots=0;}}
  void*def=DbLink(WpnData(w.rec()),"AmmoName");bool odd=def!=w.ammo();Out o(133);o.bits(0,1);o.bits(odd?1:0,1);if(odd)o.rec(w.ammo());o.v3(eye+d*12);o.v3(d);o.bits(rand()&255,8);o.bits(rand()&255,8);o.bits((u32)(i.spread*800)&255,8);o.bits(Stamp(),32);o.bits(0,1);o.send(cli);
  Hear(b.pos,pl);n.act=A_FIRE;n.actT=now+(DWORD)max(120.f,i.delay*900);n.nextShot=now+(DWORD)(i.delay*1000);if(++n.burst>=i.burst*(n.foeDist<450?3:1)){n.burst=0;n.pauseT=now+(DWORD)((120+R01()*260)*(1.4f-g_skill));}}
struct Boom{V3 p;DWORD t;char*by;};static std::vector<Boom>g_booms;       // grenades on their way
static bool Danger(V3 p,DWORD now,V3*away){for(size_t i=0;i<g_booms.size();)if(now-g_booms[i].t>8000)g_booms.erase(g_booms.begin()+i);else i++;for(Boom&q:g_booms)if(Len(q.p-p)<520){V3 d=p-q.p;d.y=0;*away=Norm(d);return true;}return false;}
static bool Throwing(void*cli,char*pl,Body&b,Brain&n,DWORD now){
  if(n.grenStep==1&&now>=n.grenT){V3 eye=b.pos+mk(0,EyeH(b),0);Out o(152);o.rec(n.grenW);o.rec(n.grenA);o.v3(mk(0,0,0));o.v3(eye+n.grenDir*30);o.v3(n.grenDir);o.bits(rand()&255,8);o.bits(Stamp(),32);o.send(cli);n.grenStep=2;n.grenT=now+400;Boom q={n.grenEnd,now,pl};Log("grenade away: %s by %p",RecName(n.grenW),pl);g_booms.push_back(q);return true;}
  if(n.grenStep==2&&now>=n.grenT){n.grenStep=0;n.grenT=now+9000+rand()%9000;return false;}
  return n.grenStep!=0;}
// fly the grenade in the head first: where does it come to rest?
static V3 Lob(V3 p,V3 d,float v){V3 u=d*v;int hits=0;for(int i=0;i<60;i++){V3 q=p+u*0.05f;RayI h;if(Ray(p,q,&h)){p=h.p+h.n*4;float k=Dot(u,h.n);u=(u-h.n*(1.4f*k))*0.5f;if(++hits>4||Len(u)<90)break;}else p=q;u.y-=1000*0.05f;}return p;}
static void TryGrenade(char*pl,Body&b,Brain&n,DWORD now){if(b.mech)return;     // lob at an enemy who has gone to ground
  if(n.grenStep||now<n.grenT||n.reloadT||!n.foe||n.foeVis||now-n.foeSeen<700||now-n.foeSeen>5000||n.foeDist<500||n.foeDist>1700)return;n.grenT=now+1500;
  for(Person&q:g_people)if(q.pl!=pl&&Alive(q.pl)&&Len(PosOf(q.pl)-n.foePos)<420){Person*me=PersonOf(pl);if(me&&!Foe(me->cli,q.cli))return;}
  std::vector<Wpn>v;ListWpns(pl,v);for(Wpn&w:v)if(Owned(w)&&IsThrown(w.rec())&&AmmoOf(pl,w.ammo())>0){V3 d=n.foePos-b.pos;float l=Len2D(d);float up=0.18f+l/4200+max(0.f,d.y)/max(l,1.f);V3 g=Norm(mk(d.x/l,up,d.z/l));V3 e=b.pos+mk(0,75,0);if(Ray(e,e+g*600)||Ray(e+g*600,n.foePos+mk(0,90,0)))return;
    float gv=DbFloat(DbLink(AmmoData(w.ammo()),"ProjectileFX"),"Velocity",0);if(gv<=0)gv=(float)DbInt(DbLink(AmmoData(w.ammo()),"ProjectileFX"),"Velocity",1500);V3 end=Lob(e+g*30,g,gv);bool bad=Len(end-b.pos)<560||Len(end-n.foePos)>620;Log("grenade: speed %.0f lands %.0f from me, %.0f from target%s",gv,Len(end-b.pos),Len(end-n.foePos),bad?" - no throw":"");if(bad)return;n.grenEnd=end;
    n.grenW=w.rec();n.grenA=w.ammo();n.grenDir=g;n.grenStep=1;n.grenT=now+550;n.act=A_THROW;n.actT=now+1000;return;}}
// ---- cover: a spot the enemy cannot see, from which a step or standing up gives a shot
static bool FindCover(char*pl,Body&b,Brain&n,V3 threat){if(b.mech)return false;
  int s=Nearest(b.pos-mk(0,HALF,0));if(s<0)return false;V3 te=threat+mk(0,70,0);std::vector<int>q(1,s);std::unordered_map<int,int>seen;seen[s]=1;int best=-1;float bs=1e9f;bool low=false;int peek=-1;int rays=0;
  for(size_t i=0;i<q.size()&&i<420&&rays<90;i++){int u=q[i];Node&N=g_nav[u];float walk=Len(N.p-b.pos+mk(0,HALF,0));
    if(N.low||N.high){V3 d=threat-N.p;d.y=0;float dl=Len(d);d=Norm(d);u8 m=0;for(int k=0;k<8;k++)if(Dot(Norm(mk((float)DX[k],0,(float)DZ[k])),d)>0.7f){if(N.low&(1<<k))m|=1;if(N.high&(1<<k))m|=2;}
      if(m&&dl>260&&walk+fabsf(dl-800)*0.15f<bs){rays++;if(!Clear(N.p+mk(0,50,0),te)){bool ok=false,lw=false;int pk=-1;if(m&1){rays++;if(Clear(N.p+mk(0,160,0),te)){ok=lw=true;pk=u;}}
          if(!ok)for(int k=0;k<8&&!ok;k++)if(N.to[k]>=0&&fabsf(g_nav[N.to[k]].p.y-N.p.y)<40){rays++;if(Clear(g_nav[N.to[k]].p+mk(0,150,0),te)){ok=true;pk=N.to[k];}}
          bool taken=false;for(Person&o:g_people)if(o.pl!=pl&&Alive(o.pl)&&Len2D(PosOf(o.pl)-N.p)<90)taken=true;
          if(ok&&!taken){bs=walk+fabsf(dl-800)*0.15f+R01()*60;best=u;low=lw;peek=pk;}}}}
    for(int k=0;k<8;k++){int v=N.to[k];if(v>=0&&!seen[v]){seen[v]=1;q.push_back(v);}}}
  if(best<0)return false;n.cover=best;n.lowCover=low;n.peekNode=peek;return true;}
// ---- routes
// the closest surveyed spot that is not behind a wall
static int NearestSeen(V3 f){int cx=CellOf(f.x),cz=CellOf(f.z),b=-1;float bd=1e9f;for(int x=-3;x<=3;x++)for(int z=-3;z<=3;z++){int k=FindNode(cx+x,cz+z,f.y,100);if(k<0)continue;V3 q=g_nav[k].p,d=q-f;float l=Len2D(d)+fabsf(d.y)*1.5f;if(l<bd&&(l<30||Clear(f+mk(0,70,0),q+mk(0,70,0)))){bd=l;b=k;}}return b>=0?b:Nearest(f);}
static bool Route(Body&b,Brain&n,V3 goal,const Avoid&av,DWORD now){int s=NearestSeen(b.pos-mk(0,HALF,0)),t=NearestGoal(goal-mk(0,HALF,0),7,220);bool same=!n.path.empty()&&Len(n.goal-goal)<500;size_t pi=n.pi;n.pathT=now;n.goal=goal;n.pi=0;if(s<0||t<0){n.path.clear();return false;}MarkLanes(b.pos,same?&n.path:0,pi);return FindPath(s,t,n.path,av);}
static bool Near(V3 a,V3 b,float r){return Len2D(a-b)<r&&fabsf(a.y-b.y)<140;}
// room for the whole body between two spots, not just for its middle
static bool Fits(V3 a,V3 c){V3 d=c-a;d.y=0;if(Len(d)<1)return true;d=Norm(d);V3 s=mk(d.z,0,-d.x)*21;for(int k=-1;k<=1;k+=2)for(float h=60;h<=140;h+=80)if(!Clear(a+s*(float)k+mk(0,h,0),c+s*(float)k+mk(0,h,0)))return false;return true;}
// a point further along the route: where a player would already be looking before their feet turn
static bool Ahead(Body&b,Brain&n,float dist,V3*o){V3 p=b.pos-mk(0,HALF,0);float s=0;for(size_t i=n.pi;i<n.path.size();i++){V3 q=g_nav[n.path[i]].p;s+=Len2D(q-p);p=q;if(s>=dist){*o=p;return true;}}return false;}
static V3 Steer(Body&b,Brain&n){V3 feet=b.pos-mk(0,HALF,0);if(n.path.empty())return mk(0,0,0);
  int la=b.mech?-1:LadAhead(n.path,n.pi);size_t end=la>=0?la+1:n.path.size();    // a route stops at a ladder until the bot has climbed it
  while(n.pi+1<end&&Len2D(g_nav[n.path[n.pi]].p-feet)<34)n.pi++;
  // already past this point: do not walk back to it
  if(n.pi+1<end){V3 c=g_nav[n.path[n.pi]].p,e=g_nav[n.path[n.pi+1]].p;V3 u=e-c,w=feet-c;u.y=w.y=0;if(Dot(u,w)>0&&fabsf(e.y-feet.y)<40&&Fits(feet,e))n.pi++;}
  size_t best=n.pi;if(!n.stuckN){int tries=0;int low[16];low[0]=2;size_t top=min(end-1,n.pi+14);for(size_t k=n.pi+1;k<=top;k++)low[k-n.pi]=min(low[k-n.pi-1],Mid(n.path[k]));   // a short cut may not run closer to a wall than the route does
    for(size_t k=top;k>n.pi&&tries<4;k--){int m=4;if(LineWalk(feet,n.path[k],&m)&&m>=min(low[k-n.pi],Mid(n.path[n.pi]))){tries++;if(b.mech||Fits(feet,g_nav[n.path[k]].p)){best=k;break;}}}}n.pi=best;
  V3 d=g_nav[n.path[n.pi]].p-feet;n.jump=b.ground&&!b.mech&&d.y>JUMP_MIN&&d.y<JUMP_MAX+8&&Len2D(d)<82;d.y=0;float l=Len(d);if(n.pi+1>=end&&l<26)return mk(0,0,0);return l>1?d*(1/l):mk(0,0,0);}
// a boot is wider than a ray: look at the centre first, then around it, so a crack between two planks is not a hole
static bool Foot(V3 p,float down,float*y,V3*n=0){if(Floor(p,down,y,n))return true;static const float O[4][2]={{16,0},{-16,0},{0,16},{0,-16}};for(auto&o:O)if(Floor(p+mk(o[0],0,o[1]),down,y,n))return true;return false;}
// On stairs a body rests on the highest step under it, not the one under its middle.
static bool Stand(V3 p,float down,float feet,float*y,V3*n){if(!Foot(p,down,y,n))return false;static const float O[4][2]={{22,0},{-22,0},{0,22},{0,-22}};for(auto&o:O){float q;V3 m;V3 c=p+mk(o[0],0,o[1]);if(Clear(p,c)&&Floor(c,down,&q,&m)&&q>*y&&q<=feet+30&&q<=*y+30&&m.y>0.6f)*y=q;}return true;}
// ---- body: move with walls, steps and gravity
static void Move(Body&b,Brain&n,V3 dir,float speed,float dt){DWORD now=GetTickCount();
  bool hop=now-n.jumpT<800;if(n.jump&&b.ground&&!b.crouch&&!hop){b.ground=false;n.vy=600;n.jumpT=now;hop=true;}n.jump=false;if(b.ground&&now-n.jumpT>150)hop=false;
  V3 want=dir*speed,v=mk(b.vel.x,0,b.vel.z);float a=min(1.f,dt*(b.ground||hop?9.f:1.5f)),low=hop?6.f:48.f;v=v+(want-v)*a;V3 feet=b.pos-mk(0,HALF,0),step=v*dt;float l=Len(step);
  // shoulders: a corner that only one side would hit pushes the body round it, and a wall right beside keeps its distance
  V3 shove=mk(0,0,0);if(!b.mech&&!n.stuckN&&!hop&&Len(v)>40){V3 u=Norm(v),s=mk(u.z,0,-u.x);bool hit[2]={false,false};float gap[2]={22,22};
    for(int k=0;k<2;k++){V3 q=s*(k?-1.f:1.f);for(float h=low;h<=140;h+=140-low){if(h>100&&b.crouch)break;RayI r;V3 o=feet+mk(0,h,0);if(Ray(o,o+q*22,&r)){gap[k]=min(gap[k],Len2D(r.p-o));continue;}if(Ray(o+q*21,o+q*21+u*(l+26)))hit[k]=true;}}
    if(hit[0]!=hit[1]){V3 q=s*(hit[0]?-1.f:1.f);if(gap[hit[0]?1:0]>21.5f){float sp=Len(v);v=(u*0.6f+q*0.8f)*sp;step=v*dt;l=Len(step);}}
    float m=(gap[1]<22?22-gap[1]:0)-(gap[0]<22?22-gap[0]:0);if((gap[0]<22)!=(gap[1]<22))shove=s*max(-140*dt,min(140*dt,m));}
  if(l>0.5f){V3 u=step*(1/l);float pad=n.stuckN?3.f:b.mech?36.f:24.f,reach=l+pad;RayI h;for(int t=0;t<2;t++){bool hit=Ray(feet+mk(0,low,0),feet+mk(0,low,0)+u*reach,&h)||(!b.crouch&&Ray(feet+mk(0,140,0),feet+mk(0,140,0)+u*reach,&h));if(!hit)break;
      V3 nn=mk(h.n.x,0,h.n.z);nn=Norm(nn);float k=Dot(v,nn);if(t==0&&k<0){v=v-nn*k;step=v*dt;l=Len(step);if(l<0.3f)break;u=step*(1/l);reach=l+pad;}else{v=mk(0,0,0);step=v;break;}}}
  V3 nf=feet+step+shove;for(Person&q:g_people){V3 p=PosOf(q.pl);V3 d=mk(b.pos.x-p.x,0,b.pos.z-p.z);float r=Len(d);if(Alive(q.pl)&&r>1&&r<46&&fabsf(b.pos.y-p.y)<120)nf=nf+d*((46-r)/r*0.3f);}
  // ledges: only step down where the survey knows the ground below; in the air never drift out over a pit
  float deep;if(Len2D(nf-feet)>0.02f){bool any=Foot(nf+mk(0,50,0),b.ground?520.f:900.f,&deep);
    if(!any||(b.ground&&deep<feet.y-60&&Nearest(mk(nf.x,deep,nf.z),1,60)<0)){nf=mk(feet.x,nf.y,feet.z);v=mk(0,0,0);n.pathT=0;n.strafe=-n.strafe;}}
  float y;V3 fn;bool fl=b.mech?Foot(nf+mk(0,52,0),52+(b.ground?46.f:max(4.f,-n.vy*dt+4)),&y,&fn):Stand(nf+mk(0,52,0),52+(b.ground?46.f:max(4.f,-n.vy*dt+4)),feet.y,&y,&fn);
  if(fl&&n.vy<=0){nf.y=b.ground?feet.y+max(-600*dt,min(600*dt,y-feet.y)):y;if(fabsf(nf.y-y)<1)nf.y=y;b.ground=true;n.vy=0;b.safe=nf;b.hasSafe=true;}
  else if(!Foot(nf+mk(0,50,0),900,&deep)&&b.hasSafe&&Len2D(b.safe-nf)<250){Log("no ground at %.0f %.0f %.0f, back to %.0f %.0f %.0f",nf.x,nf.y,nf.z,b.safe.x,b.safe.y,b.safe.z);nf=b.safe;v=mk(0,0,0);b.ground=true;n.vy=0;n.pathT=0;}
  else{n.vy-=1800*dt;if(n.vy<-2200)n.vy=-2200;nf.y=feet.y+n.vy*dt;b.ground=false;float yy;if(n.vy<0&&Floor(feet+mk(0,30,0),30-n.vy*dt+6,&yy)&&nf.y<yy){nf.y=yy;b.ground=true;n.vy=0;}}
  V3 np=nf+mk(0,HALF,0);b.vel=mk(v.x,b.ground?0:n.vy,v.z);b.pos=np;}
