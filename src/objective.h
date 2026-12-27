// What to do in each game mode. The objects present in the match tell which rules apply.
static void*ModeObj(){return ((void*(__cdecl*)())S(0x1011b030))();}
static int ArmTeam(){return ((int(__thiscall*)(void*))S(0x1011c340))(ModeObj());}      // Failsafe: who plants this round
static int DisarmTeam(){return ((int(__thiscall*)(void*))S(0x1011c370))(ModeObj());}
static int Collect(int cls,std::vector<Ent*>&v){v.clear();for(Ent&e:g_ents){V3 p;if(e.cls==cls&&EntPos(e,&p))v.push_back(&e);}return (int)v.size();}
static bool HasEnt(char*o){for(Ent&e:g_ents)if(e.o==o)return true;return false;}
static V3 PosE(const Ent*e){V3 p={0,0,0};EntPos(*e,&p);return p;}
// How many living team mates are closer to a place than I am
static int Rank(char*pl,void*cli,V3 p){float d=Len(PosOf(pl)-p);int k=0;for(Person&q:g_people)if(q.pl!=pl&&Alive(q.pl)&&!Foe(cli,q.cli)&&Len(PosOf(q.pl)-p)<d)k++;return k;}
// ---- using a bomb site or a planted bomb: the same steps a player's hold-to-use goes through (6 start, 7 done, 9 give up)
static const DWORD ARM_MS=4200,DISARM_MS=5200;
static void UseCall(char*o,int slot,void*h){VF<void(__thiscall*)(void*,void*)>(o,slot)(o,h);}
static void StartUse(Brain&n,char*o,int kind,void*h,DWORD now){n.useO=o;n.useT=now;n.useKind=kind;UseCall(o,0x80,h);n.useAnim=kind==1?"mpBomb_Arm":"mpBomb_Disarm";if(Anim(h,n.useAnim)<0)n.useAnim=kind==1?"mpBomb_Plant":"mpBomb_Arm";}
static bool Using(Bot*b,char*pl,Body&m,Brain&n,DWORD now){
  if(!n.useO)return false;void*h=*(void**)(pl+4);if(!HasEnt(n.useO)){n.useO=0;return false;}
  if(now-n.hurtT<250&&now-n.useT<(n.useKind==1?ARM_MS:DISARM_MS)*0.7f){UseCall(n.useO,0x8c,h);Log("bot%d gives up %s",b->n,n.useKind==1?"planting":"disarming");n.useO=0;n.useNext=now+1600;return false;}
  if(n.useKind==1){std::vector<Ent*>v;if(Collect(C_DBOMB,v)){UseCall(n.useO,0x8c,h);n.useO=0;return false;}}   // a team mate was quicker
  if(now-n.useT<(n.useKind==1?ARM_MS:DISARM_MS))return true;
  char*o=n.useO;n.useO=0;Log("bot%d %s",b->n,n.useKind==1?"planted the bomb":"disarmed the bomb");for(int i=0;i<2;i++)VF<void(__thiscall*)(void*,void*,int)>(o,0x4c)(o,h,i);if(HasEnt(o))UseCall(o,0x84,h);n.useNext=now+3000;return false;}
static bool Bomb(Bot*b,V3*goal,float*radius,int*urgent){
  std::vector<Ent*>site,bomb;Collect(C_SPECIAL,site);Collect(C_DBOMB,bomb);if(site.empty()&&bomb.empty())return false;Brain&n=b->br;DWORD now=GetTickCount();int me=TeamOf(b->cli);bool att=me==ArmTeam();V3 my=b->body.pos;void*h=*(void**)(b->player+4);
  if(!bomb.empty()){V3 p=PosE(bomb[0]);*goal=p;
    if(!att&&Rank(b->player,b->cli,p)<2){*radius=70;*urgent=2;if(Near(my,p,75)&&!n.useO&&now>n.useNext&&bomb[0]->o[0x41]&&!(n.foeVis&&n.foeDist<900)){bool other=false;for(Bot*q:g_bots)if(q!=b&&q->br.useO==bomb[0]->o)other=true;if(!other)StartUse(n,bomb[0]->o,2,h,now);}}
    else{*radius=att?800.f:520.f;*urgent=1;}return true;}
  std::vector<Ent*>v;for(Ent*e:site)if(e->o[0x41])v.push_back(e);if(v.empty())return false;std::sort(v.begin(),v.end(),[](Ent*a,Ent*c){return PosE(a).x<PosE(c).x;});
  if(att){static int pick,gen=-1;static DWORD pickT;                       // the team settles on one site; it only changes its mind when nobody got close in a minute
    if(gen!=(int)g_serverGen){gen=(int)g_serverGen;pick=rand()&255;pickT=now;}
    if(now-pickT>60000){float d=1e9f;V3 s=PosE(v[pick%v.size()]);for(Person&q:g_people)if(Alive(q.pl)&&!Foe(b->cli,q.cli)&&q.cli!=g_hostCli)d=min(d,Len(PosOf(q.pl)-s));pickT=now;if(d>3500)pick++;}
    int k=(pick+(b->n%4==3?1:0))%v.size();V3 p=PosE(v[k]);*goal=p;int r=Rank(b->player,b->cli,p);
    if(r==0){*radius=60;*urgent=2;if(Near(my,p,65)&&!n.useO&&now>n.useNext&&!(n.foeVis&&n.foeDist<900)&&now-n.hurtT>700){bool other=false;for(Bot*q:g_bots)if(q!=b&&q->br.useO==v[k]->o)other=true;if(!other)StartUse(n,v[k]->o,1,h,now);}}else{*radius=380;*urgent=1;}}
  else{*goal=PosE(v[(b->n/2)%v.size()]);*radius=480;*urgent=1;}
  return true;}
// ---- Blitz: attackers carry the enemy canisters to their own base; defenders guard, chase the thief and touch dropped ones back home
struct FlagI{Ent*e;V3 p,home;int team;bool active;char*carrier;};
static bool Flags(Bot*b,V3*goal,float*radius,int*urgent){
  std::vector<Ent*>F,B;Collect(C_FLAG,F);Collect(C_BASE,B);if(F.empty()||B.empty())return false;int me=TeamOf(b->cli);V3 my=b->body.pos,home=my;bool haveHome=false;char*meH=*(char**)(b->player+4);
  for(Ent*e:B)if(e->o[0x6c]==me){V3 p=PosE(e);if(!haveHome||Len(p-my)<Len(home-my))home=p;haveHome=true;}
  std::vector<FlagI>en,own;for(Ent*f:F){FlagI i;i.e=f;i.p=PosE(f);char*bh=*(char**)(f->o+0x20);Ent*base=0;for(Ent*e:B)if(ObjOf(e->o)==(void*)bh)base=e;if(!base)continue;i.home=PosE(base);i.team=base->o[0x6c];i.active=*(u32*)(base->o+0x48)!=0;i.carrier=0;
    char*ch=*(char**)(f->o+0x30);if(ch)for(Person&q:g_people)if(*(char**)(q.pl+4)==ch)i.carrier=q.pl;
    if(!i.active)continue;(i.team==me?own:en).push_back(i);}
  for(FlagI&f:en)if(f.carrier==b->player&&haveHome){*goal=home;*radius=18;*urgent=2;return true;}
  // a thief on the run, or our canister lying around: the closest three go
  for(FlagI&f:own)if(Len(f.p-f.home)>120&&Rank(b->player,b->cli,f.p)<3){*goal=f.p;*radius=f.carrier?200.f:18.f;*urgent=f.carrier?1:2;return true;}
  if(!en.empty()){std::vector<FlagI*>open;for(FlagI&f:en)if(!f.carrier)open.push_back(&f);
    for(FlagI&f:en)if(f.carrier&&(open.empty()||b->n%4==2)){*goal=PosOf(f.carrier);*radius=240;*urgent=1;return true;}   // escort
    if(!open.empty()&&(own.empty()||b->n%4<2||b->n%4==3)){FlagI*t=open[(b->n/2)%open.size()];*goal=t->p;*radius=18;*urgent=Len(t->p-my)<700?2:1;return true;}}
  if(!own.empty()){FlagI&f=own[(b->n/2)%own.size()];*goal=f.home;*radius=420;*urgent=1;return true;}
  return false;}
// ---- Control / Armored Front: progress runs from -1 (team 0 owns it) to +1 (team 1 owns it)
static float CpProg(Ent*e,int me){char*c=*(char**)(e->o+0x10);float f=c?*(float*)(c+0xa8):0;return me==1?f:-f;}
// Armored Front points open in order: each names the point its team must already hold
static bool CpOpen(Ent*e,int team){char*c=*(char**)(e->o+0x10);if(!c||!*(u8*)(c+0xbd))return true;
  int prev=((int(__thiscall*)(void*,void*,u32))S(team?0x10044dd0:0x10044d80))(*(void**)S(0x103176d8),*(void**)(e->o+0x24),0);
  return prev<=0||prev>7||(*(u8*)S(team?0x1031765a:0x10317659)>>prev&1);}
static void CpAssign(int team,std::vector<Ent*>&v,DWORD now){
  std::vector<Bot*>t;for(Bot*q:g_bots)if(q->player&&Alive(q->player)&&TeamOf(q->cli)==team)t.push_back(q);
  // state: 0 enemy or neutral, 1 being taken by us, 2 ours with enemies near, 3 ours and quiet, -1 nothing to do there
  std::vector<int>st,left;for(Ent*e:v){float f=CpProg(e,team);bool foe=false;for(Person&q:g_people)if(Alive(q.pl)&&TeamOf(q.cli)!=team&&Len(PosOf(q.pl)-PosE(e))<1100)foe=true;
    int s=f<0.98f?(!CpOpen(e,team)?-1:f>0?1:0):!CpOpen(e,1-team)?-1:foe?2:3;st.push_back(s);left.push_back(0);}
  int open=0;for(int s:st)if(s==0||s==1||s==2)open++;int n=(int)t.size();
  static const int order[]={2,1,0,1,0,3,2,0,1,2,0,1,0,2,3};int k=0;for(int r=0;k<n&&r<60;r++){int w=order[r%15];for(size_t i=0;i<v.size()&&k<n;i++)if(st[i]==w){left[i]++;k++;}}
  std::vector<bool>used(t.size(),false);
  for(size_t b=0;b<t.size();b++)for(size_t i=0;i<v.size();i++)if(t[b]->cp==v[i]->o&&left[i]>0&&(now-t[b]->cpT<25000||Len(t[b]->body.pos-PosE(v[i]))<1200)){left[i]--;used[b]=true;}   // keep going where you were going
  for(;;){int bb=-1,bi=-1;float bd=1e9f;for(size_t b=0;b<t.size();b++)if(!used[b])for(size_t i=0;i<v.size();i++)if(left[i]>0){float d=Len(t[b]->body.pos-PosE(v[i]));if(d<bd){bd=d;bb=(int)b;bi=(int)i;}}
    if(bb<0)break;used[bb]=true;left[bi]--;t[bb]->cp=v[bi]->o;t[bb]->cpT=now;}
}
// ---- mechs
static void DumpArmour(char*pl,const char*who);
static V3 DimsOf(void*h){V3 d={0,0,0};void*ph=*(void**)S(0x10332ae4);VF<u32(__thiscall*)(void*,void*,V3*)>(ph,0x14)(ph,h,&d);return d;}
// true while boarding or leaving: the game moves the body then
static bool Driving(Bot*bot,char*pl,Body&b,Brain&n,DWORD now){
  Mech mine={0};for(Ent&e:g_ents)if(e.cls==C_MECH){Mech m={*(char**)(e.o+0x10)};if(m.c&&m.driver()==pl&&m.state()>=1&&m.state()<=3)mine=m;}
  void*h=*(void**)(pl+4);
  if(mine.c){int st=mine.state();if(st!=2){GetPos(h,&b.pos);b.mech=true;return true;}
    if(!b.mech||b.half<95){b.mech=true;V3 d=DimsOf(h);b.half=max(60.f,d.y);GetPos(h,&b.pos);n.path.clear();n.pathT=0;n.cover=-1;n.armed=false;n.foe=0;b.hasSafe=false;std::vector<Wpn>w;ListWpns(pl,w);
      Log("bot%d drives %s: size %.0f %.0f %.0f hp %.0f armor %.0f at %.0f %.0f %.0f",bot->n,RecName(mine.rec()),d.x,d.y,d.z,Health(pl),Armor(pl),b.pos.x,b.pos.y,b.pos.z);
      DumpArmour(pl,"in mech");for(Wpn&x:w)if(Owned(x))Log("  mech weapon %s ammo %s clip %d/%d reserve %d cur=%d",RecName(x.rec()),RecName(x.ammo()),x.clip(),ClipSize(x.rec()),AmmoOf(pl,x.ammo()),CurWpn(pl).o==x.o);
      static bool dumped;if(!dumped&&ObjType(h)==1){dumped=true;FILE*f=fopen((std::string(g_dir)+"\\logs\\mech_anims.txt").c_str(),"w");char t[128];if(f){for(u32 i=0;i<4000&&AnimName(h,i,t,128);i++)fprintf(f,"%u %s\n",i,t);fclose(f);}}}
    return false;}
  if(b.mech){DumpArmour(pl,"on foot");b.mech=false;b.half=MAN;GetPos(h,&b.pos);n.path.clear();n.pathT=0;n.armed=false;b.hasSafe=false;Log("bot%d left the mech at %.0f %.0f %.0f",bot->n,b.pos.x,b.pos.y,b.pos.z);}
  return false;}
static void DumpArmour(char*pl,const char*who){Log("damage %s: hp %.0f cannot %s can %s flags %02x",who,Health(pl),RecName(*(void**)(pl+0x3c)),RecName(*(void**)(pl+0x40)),*(u8*)(pl+0x50));
  std::vector<Wpn>w;ListWpns(pl,w);for(Wpn&x:w){void*d=AmmoData(x.ammo());if(d)Log("  %s ammo %s type %d inst %s area %s hurts %d",RecName(x.rec()),RecName(x.ammo()),DbInt(d,"Type",-1),RecName(DbLink(d,"InstDamage_Type")),RecName(DbLink(d,"AreaDamage_Type")),Hurts(x.ammo(),pl));}}
static bool WantMech(Bot*b,V3*goal,float*radius,int*urgent){
  if(b->body.mech)return false;int me=TeamOf(b->cli);V3 my=b->body.pos;Mech best={0};V3 bp=my;
  for(Ent&e:g_ents)if(e.cls==C_MECH){Mech m={*(char**)(e.o+0x10)};V3 p;if(!m.c||m.state()!=0||m.driver()||(m.team()!=me&&m.team()!=255)||!EntPos(e,&p))continue;const char*nm=RecName(m.rec());if(!nm||strncmp(nm,"EPA",3))continue;if(!best.c||Len(p-my)<Len(bp-my)){best=m;bp=p;}}
  if(!best.c||Len(bp-my)>7000)return false;for(Bot*q:g_bots)if(q!=b&&q->player&&Alive(q->player)&&TeamOf(q->cli)==me&&!q->body.mech&&Len(q->body.pos-bp)<Len(my-bp))return false;
  *goal=bp;*radius=60;*urgent=1;DWORD now=GetTickCount();
  if(Len2D(my-bp)<190&&fabsf(my.y-bp.y)<260&&now-b->boardT>2500){b->boardT=now;struct{int a,b;char*pl;int c[5];}ev={0,0,b->player,{0}};bool r=((bool(__thiscall*)(void*,void*))S(0x1002cb20))(best.c,&ev);Log("bot%d boards %s -> %d state %d driver %p",b->n,RecName(best.rec()),r,best.state(),best.driver());}
  return true;}
static bool Points(Bot*b,std::vector<Ent*>&v,V3*goal,float*radius,int*urgent){
  static DWORD last[2];int me=TeamOf(b->cli);if(me!=0&&me!=1)return false;DWORD now=GetTickCount();if(now-last[me]>2000){last[me]=now;CpAssign(me,v,now);
    static DWORD lt[2];if(now-lt[me]>8000){lt[me]=now;std::string s;char z[80];for(Ent*e:v){sprintf(z," id%d f%.2f open%d/%d",*(u8*)(e->o+0x34),CpProg(e,me),CpOpen(e,me),CpOpen(e,1-me));s+=z;}for(Bot*q:g_bots)if(q->player&&TeamOf(q->cli)==me){sprintf(z," | bot%d->id%d %.0f",q->n,q->cp?*(u8*)(q->cp+0x34):0,Len(q->body.pos-q->br.goal));s+=z;}Log("points team %d:%s",me,s.c_str());}}
  if(WantMech(b,goal,radius,urgent))return true;
  Ent*t=0;for(Ent*e:v)if(e->o==b->cp)t=e;if(!t)t=v[b->n%v.size()];
  *goal=PosE(t);bool own=CpProg(t,me)>=0.98f;*radius=own?380.f:130.f;*urgent=1;return true;}
// ---- slow-mo deathmatch: whoever carries the battery scores over time and can slow the world down
static bool HasSlow(char*pl){return *(u8*)(pl+0xf86)!=0;}
static float SlowLeft(char*pl){return *(float*)(pl+0x1060);}
static bool SlowOn(){char*m=*(char**)S(0x1031c908);return m&&*(void**)(m+0x12d30)!=0;}
static bool SlowMo(Bot*b,V3*goal,float*radius,int*urgent){DWORD now=GetTickCount();Brain&n=b->br;
  if(HasSlow(b->player)){n.role=1;if(n.foeVis&&n.foeDist<2200&&!SlowOn()&&SlowLeft(b->player)>1.5f&&now-b->slowT>2500){b->slowT=now;Log("bot%d starts slow-mo, %.1f s left",b->n,SlowLeft(b->player));Out o(193);o.bits(1,8);o.send(b->cli);}return false;}
  for(Person&q:g_people)if(q.pl!=b->player&&Alive(q.pl)&&HasSlow(q.pl)){static char*who;static DWORD wt;if(who!=q.pl||now-wt>8000){who=q.pl;wt=now;Log("slow-mo battery held by %p, %.1f s",q.pl,SlowLeft(q.pl));}
    V3 p=PosOf(q.pl);if(b->n%2&&Len(p-b->body.pos)>3000)return false;*goal=p;*radius=250;*urgent=0;return true;}
  std::vector<Ent*>v;if(!Collect(C_GEAR,v))return false;V3 p,my=b->body.pos;float bd=1e9f;for(Ent*e:v)if(EntPos(*e,&p)&&Len(p-my)<bd){bd=Len(p-my);*goal=p;}if(bd>1e8f)return false;*goal=*goal+mk(0,MAN,0);*radius=20;*urgent=0;return true;}
static bool Objective(Bot*b,V3*goal,float*radius,int*urgent){
  if(!b->player)return false;int g=GameState();if(g!=6&&g!=7&&g!=8)return false;
  std::vector<Ent*>v;if(Collect(C_BOMB,v))return Bomb(b,goal,radius,urgent);
  if(*(u8*)(((char*(__cdecl*)())S(0x1011b030))()+0x3a8))return SlowMo(b,goal,radius,urgent);
  if(Collect(C_FLAG,v))return Flags(b,goal,radius,urgent);
  if(Collect(C_CP,v))return Points(b,v,goal,radius,urgent);
  return false;}

static void Peers(Bot*me){g_peers.clear();bool team=TeamGame();for(Bot*q:g_bots)if(q!=me&&q->player&&Alive(q->player)&&q->body.live&&(!team||!Foe(me->cli,q->cli))){Peer p={q->n,q->body.pos,q->br.path.empty()?q->body.pos:q->br.goal,&q->br.path,q->br.pi,q->br.foe,q->br.goalKind};g_peers.push_back(p);}}
