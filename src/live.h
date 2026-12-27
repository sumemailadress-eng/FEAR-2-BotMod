// Decisions, run about 30 times a second per bot.
static void Turn(Body&b,float ty,float tp,float dt,float rate){float dy=AngDiff(ty,b.yaw),dp=tp-b.pitch,m=rate*dt;float ky=dy*min(1.f,dt*11),kp=dp*min(1.f,dt*11);float e=min(1.f,dt*16);b.yv+=(max(-m,min(m,ky))/max(dt,0.001f)-b.yv)*e;b.pv+=(max(-m,min(m,kp))/max(dt,0.001f)-b.pv)*e;b.yaw+=b.yv*dt;b.pitch+=b.pv*dt;b.pitch=max(-1.4f,min(1.4f,b.pitch));}
static std::string AnimSet(char*pl){Wpn w=CurWpn(pl);return w.o?Info(w.rec()).anim:"mpAssaultRifle";}
static int FirstAnim(void*h,const std::string&p,const char*const*s){for(;*s;s++){int a=Anim(h,p+*s);if(a>=0)return a;}return -1;}
// What the server is really playing on one track. An animation is sent only when this differs from what we want, or when the track got
// paused (happens around spawning): sending the same one again would restart it and make the bot stutter.
static bool Wrong(void*h,int id,int want,bool loop){char*root=(char*)h+0xcc,*t=*(char**)root;for(int g=0;g<8&&t&&t!=root;g++,t=*(char**)t)if(*(u8*)(t+0x18)==id&&*(void**)(t+0x20)){
    if(*(unsigned short*)(t+0x24)!=(unsigned short)want)return true;bool playing=(*(u8*)(t+0x19)&1)!=0;return !playing&&(loop||*(u32*)(t+0x1c)==0);}return loop;}
static bool Send(void*h,int id,int want,int&last,DWORD&at,bool loop,bool force,DWORD now){if(want<0)return false;if(!force&&want==last&&(now-at<300||!Wrong(h,id,want,loop)))return false;last=want;at=now;return true;}
static int Animate(char*pl,Body&b,Brain&n,DWORD now,Track*t){
  void*h=*(void**)(pl+4);
  if(b.mech){float s=Len2D(b.rv);const char*a="MP_PA_Idle";if(s>40){float d=AngDiff(atan2f(b.rv.x,b.rv.z),b.yaw),q=fabsf(d);bool run=s>330;a=q<0.8f?(run?"MP_PA_Run":"MP_PA_Walk"):q>2.35f?(run?"MP_PA_RunBack":"MP_PA_WalkBack"):d>0?(run?"MP_PA_SidestepRunR":"MP_PA_SidestepR"):(run?"MP_PA_SidestepRunL":"MP_PA_SidestepL");}
    int l=Anim(h,a);if(!Send(h,23,l,n.lastL,n.legT,true,false,now))return 0;n.lastU=-1;Track x={23,0,l,true,1.f,false};t[0]=x;return 1;}
  // Same rules a real player follows (recorded from the host): run 480, aimed walk 328 with its own walk cycle, sprinting is a faster run with the gun still held in both hands (mpSprint lets go of it),
  // jump is take-off / air / landing, and nothing changes faster than a person could.
  if(n.lad&&n.ladAnim){int a=Anim(h,n.ladAnim),k=0;if(a>=0&&Send(h,23,a,n.lastL,n.legT,true,false,now)){Track x={27,1,a,true,1.f,false},y={23,0,a,true,n.ladSt?1.f:1.09f,false};t[k++]=x;t[k++]=y;n.lastU=a;n.upT=now;}return k;}
  std::string w=AnimSet(pl);float sp=Len2D(b.rv);int act=now<n.actT?n.act:A_AIM;
  if(b.ground){if(n.airT&&now-n.airT>250)n.landT=now;n.airT=0;}else if(!n.airT)n.airT=now;
  bool air=n.airT&&(now-n.airT>130||now-n.jumpT<800),land=now-n.landT<300;
  int g=n.gait;if(b.crouch)g=sp>(g==4?30.f:55.f)?4:0;else if(sp<(g&&g!=4?35.f:60.f))g=0;else if(sp>(g==3?500.f:530.f))g=3;else if(sp>(g>=2&&g!=4?375.f:410.f))g=2;else g=1;
  bool mv=g!=0;if(mv){float a=AngDiff(atan2f(b.rv.x,b.rv.z),b.yaw);float off=fabsf(AngDiff(a,n.legDir*0.7853982f));if(!n.gait||(off>0.62f&&now-n.dirT>(off>1.4f?150u:350u))){int k=((int)floorf(a/0.7853982f+0.5f)+8)&7;if(k!=n.legDir)n.dirT=now;n.legDir=k;}}
  if(g==3&&(n.legDir>1&&n.legDir<7))g=2;if(g!=n.gait){if(!n.gait||!g||now-n.gaitT>300||(g==4)!=(n.gait==4)){n.gait=g;n.gaitT=now;}else g=n.gait;}
  static const char*const U[6][3][5]={{{"_aim","_Aim_site"},{"_aim_run","_run_aim","_aim"},{"_crouch_aim","_aim"}},{{"_fire","_aim"},{"_run_fire","_fire_run","_fire","_aim_run"},{"_crouch_fire","_fire"}},{{"_reload","_pump_reload_loop","_aim"},{"_run_reload","_reload_run","_reload","_pump_reload_loop"},{"_crouch_reload","_crouch_reload_loop","_reload"}},{{"_select","_aim"},{"_run_select","_select_run","_select","_aim_run"},{"_crouch_select","_select"}},{{"_genthrow","_aim"},{"_run_genthrow","_genthrow_run","_genthrow","_aim_run"},{"_crouch_genthrow","_genthrow","_crouch_aim"}},{{"_meleehigh","_aim"},{"_run_meleehigh","_meleehigh"},{"_crouch_meleehigh","_meleehigh"}}};
  static const char*const SITE[2][4]={{"_aim_site","_aim"},{"_fire_site","_fire","_aim"}};
  int u=g==1&&act<=A_FIRE?FirstAnim(h,w,SITE[act==A_FIRE]):FirstAnim(h,w,U[act][b.crouch?2:g>=2&&!air?1:0]);if(u<0)u=Anim(h,"mpAssaultRifle_Aim");
  static const char*const RUN[8]={"mpLRF2","mpLRFR2","mpLRR2","mpLRBR2","mpLRB2","mpLRBL2","mpLRL2","mpLRFL2"},*const CR[8]={"mpL_C_Forwards","mpLCFR","mpLCR","mpLCBR","mpL_C_Back","mpLCBL","mpLCL","mpLCFL"},*const WK[8]={"mpLWF","mpLWF","mpLWR","mpLWB","mpLWB","mpLWB","mpLWL","mpLWF"};
  int dir=n.legDir;const char*ln=air?now-n.jumpT<140?"mpLJJ":"mpLJT":land&&!mv?"mpLJL":b.crouch?(mv?CR[dir]:"mpL_C_Stand"):g==1?WK[dir]:g>=2?RUN[dir]:"mpLSt2";int l=Anim(h,ln);
  float rate=air||!mv?1.09f:g==1?max(0.75f,min(1.25f,sp/301.f)):g>=2&&g!=4?max(0.9f,min(1.35f,sp/440.f)):g==4?max(0.7f,min(1.25f,sp/175.f)):1.09f;
  if(n.useO){int a=Anim(h,n.useAnim);if(a>=0){int k=0;bool f=n.lastL!=a;if(Send(h,23,a,n.lastL,n.legT,false,false,now)){Track x={27,1,a,false,1.f,f},y={23,0,a,false,1.f,f};t[k++]=x;t[k++]=y;n.lastU=a;n.upT=now;}return k;}}
  int k=0;bool shot=act==A_FIRE&&n.nextShot>now&&n.burst!=n.side;n.side=n.burst;
  if(Send(h,27,u,n.lastU,n.upT,act==A_AIM,shot,now)){Track x={27,1,u,act==A_AIM,1.f,shot};t[k++]=x;}
  bool cyc=strncmp(ln,"mpLJ",4)!=0;if(Send(h,23,l,n.lastL,n.legT,cyc,false,now)){Track x={23,0,l,cyc,rate,false};t[k++]=x;}
  return k;}
static bool RandomGoal(Body&b,Brain&n,DWORD now){if(g_nav.empty())return false;Avoid av={false};
  if(!g_noise.empty()&&rand()%3==0){Noise&q=g_noise[rand()%g_noise.size()];if(now-q.t<15000&&Len(q.p-b.pos)>400&&Heading(q.p,900)<2&&Route(b,n,q.p,av,now)&&n.path.size()>6)return true;}   // go and see what the shooting is about, but not all at once
  if(g_ladTest&&!g_lad.empty()&&rand()%4){Lad&l=g_lad[rand()%g_lad.size()];int k=fabsf(g_nav[l.top].p.y+HALF-b.pos.y)<150?l.foot:l.top;if(Route(b,n,g_nav[k].p+mk(0,HALF,0),av,now)&&n.path.size()>1)return true;}
  for(int t=0;t<4;t++){int k=PickSpot(b.pos,now,b.vel);if(k>=0&&Route(b,n,g_nav[k].p+mk(0,HALF,0),av,now)&&n.path.size()>6)return true;}return false;}
static void Peers(struct Bot*me);
static int BotId(struct Bot*b);static bool Objective(struct Bot*b,V3*goal,float*radius,int*urgent);static bool Using(struct Bot*b,char*pl,Body&m,Brain&n,DWORD now);static bool Driving(struct Bot*b,char*pl,Body&m,Brain&n,DWORD now);
static const float RUN_V=480,SPRINT_V=560,WALK_V=328,DUCK_V=190;
// Debug > Show=1: the first bot demonstrates every way of moving in front of the host, the others stand still
static int g_show;static float g_hostYaw;static void*g_hostCli;
static void Show(Body&b,Brain&n,int id,DWORD now,float dt){static DWORD t0;static V3 c;static int last=-1;static float side=1;V3 dir=mk(0,0,0);float sp=0;
  if(id==0){char*hp=0;for(Person&q:g_people)if(q.cli==g_hostCli)hp=q.pl;if(hp&&Alive(hp)){if(!t0)t0=now;int k=(now-t0)/4000%11;V3 h=PosOf(hp),fw=DirOf(g_hostYaw,0),rt=mk(fw.z,0,-fw.x);float face=g_hostYaw+3.14159f;
      if(k!=last){last=k;c=h+fw*360-rt*110;side=1;b.pos=c+mk(0,20,0);b.vel=mk(0,0,0);static const char*const N[]={"run circle","sprint circle","aimed strafe","aimed forward/back","run strafe","crouch walk","jump","idle","fire","reload","run diagonal"};Log("show: %s",N[k]);n.jumpT=0;}
      V3 r=b.pos-c;r.y=0;{V3 ax=k==3?fw:k==10?Norm(rt+fw):rt;float o=r.x*ax.x+r.z*ax.z;if(o>90)side=-1;else if(o<-90)side=1;}float s=side;V3 tan=Norm(mk(r.z,0,-r.x)+(Len(r)>1?r*(100-Len(r))*(1/Len(r)):rt)*0.02f*Len(r));b.crouch=false;
      if(k<2){dir=tan;sp=k?SPRINT_V:480.f;face=atan2f(b.vel.x,b.vel.z);}else if(k==2){dir=rt*s;sp=328;}else if(k==3){dir=fw*s;sp=328;}else if(k==4){dir=rt*s;sp=480;}else if(k==5){dir=rt*s;sp=190;b.crouch=true;}
      else if(k==6){dir=rt*s;sp=300;if(now-n.jumpT>1500)n.jump=true;}else if(k==8){if(now>n.actT){n.act=A_FIRE;n.actT=now+300;n.nextShot=now+100;n.burst++;}}else if(k==9){if(now>n.actT){n.act=A_RELOAD;n.actT=now+3500;}}else if(k==10){dir=Norm(rt*s+fw*s);sp=480;}
      Turn(b,face,0,dt,10);}}
  Move(b,n,dir,sp,dt);}
#include "ladder.h"
static void Act(struct Bot*bot,void*cli,char*pl,Body&b,Brain&n,DWORD now,float dt){
  if(g_show){Show(b,n,BotId(bot),now,dt);return;}
  Peers(bot);Visit(b.pos,now);
  if(n.lad){LadRide(cli,pl,b,n,BotId(bot),now,dt);return;}
  // climbing out of a hole, at ladder speed: straight up, then over the edge
  if(n.climb){V3 d=n.climbTo-b.pos;float st=170*dt;if(d.y>2)b.pos.y+=min(d.y,st);else{d.y=0;float l=Len(d);b.pos=l<=st?n.climbTo:b.pos+d*(st/l);if(l<=st)n.climb=false;}b.vel=mk(0,0,0);n.vy=0;b.ground=!n.climb;b.crouch=false;n.stuckT=now;n.stuckPos=b.pos;if(now-n.climbT>6000)n.climb=false;if(!n.climb){n.path.clear();n.pathT=0;n.goalKind=0;}return;}
  if(Driving(bot,pl,b,n,now)){b.vel=mk(0,0,0);n.stuckT=now;n.stuckPos=b.pos;return;}
  struct Size{Size(Body&b){HALF=b.mech?b.half:MAN;g_wide=b.mech;}~Size(){HALF=MAN;g_wide=false;}}size(b);
  if(now-n.senseT>90){n.senseT=now+rand()%30;Sense(cli,pl,b,n,now);}
  float hp=Health(pl)+Armor(pl)*0.5f;if(hp<n.hp-1){n.hurtT=now;if(!n.foeVis){for(Noise&q:g_noise)if(now-q.t<400&&q.who!=pl&&Exists(q.who)){Person*w=PersonOf(q.who);if(w&&Foe(cli,w->cli)){n.foe=q.who;n.foePos=q.p;n.foeSeen=now-400;n.foeDist=Len(q.p-b.pos);break;}}}}n.hp=hp;
  if(Using(bot,pl,b,n,now)){b.crouch=false;Move(b,n,mk(0,0,0),0,dt);n.stuckT=now;n.stuckPos=b.pos;return;}
  FinishReload(cli,b,n,now);bool thr=Throwing(cli,pl,b,n,now);if(now-n.thinkT>150){n.thinkT=now;Arm(cli,pl,b,n,now);TryGrenade(pl,b,n,now);}
  Wpn w=CurWpn(pl);const WpnInfo&wi=Info(w.o?w.rec():0);DWORD lost=n.foe?now-n.foeSeen:~0u;
  V3 og;float orad=200;int urgent=0;bool obj=Objective(bot,&og,&orad,&urgent);if(obj&&orad>=300&&urgent<2){V3 q;if(Post(og,orad,BotId(bot)/2,&q)){og=q;orad*=0.35f;}}
  V3 dir=mk(0,0,0);float speed=RUN_V;n.wantCrouch=false;n.sprint=false;Avoid none={false};bool fight=n.foe&&lost<6000;
  if(fight&&urgent<2){
    bool weak=!b.mech&&(n.hp<110||n.reloadT||(!n.foeVis&&now-n.hurtT<1200));
    bool holdObj=obj&&urgent==1&&Near(b.pos,og,orad*1.5f);
    if(n.cover>=0){V3 cp=g_nav[n.cover].p+mk(0,HALF,0);bool there=Near(b.pos,cp,38);
      if(now-n.coverT>9000||(lost>4500&&!weak)||(there&&!n.peek&&!weak&&n.foeDist<350)){n.cover=-1;n.pathT=0;}
      else if(!there&&!n.peek){if(now-n.pathT>2500||n.goalKind!=1){if(!Route(b,n,cp,none,now))n.cover=-1;n.goalKind=1;}dir=Steer(b,n);speed=n.foeVis?RUN_V:SPRINT_V;n.sprint=!n.foeVis;}
      else{ // behind cover: stay down to reload or recover, lean out to shoot
        if(now>n.peekT){n.peek=!n.peek&&!n.reloadT&&n.hp>45;n.peekT=now+(n.peek?1300+rand()%1500:(weak?1600:600)+rand()%900);}
        if(n.reloadT&&n.peek){n.peek=false;n.peekT=now+800;}
        if(n.lowCover)n.wantCrouch=!n.peek;else{int to=n.peek&&n.peekNode>=0?n.peekNode:n.cover;V3 d=g_nav[to].p+mk(0,HALF,0)-b.pos;d.y=0;if(Len(d)>14)dir=Norm(d);speed=WALK_V;n.wantCrouch=!n.peek&&weak;}}}
    else if(weak&&now-n.coverT>2500&&FindCover(pl,b,n,n.foePos)){n.coverT=now;n.peek=false;n.peekT=now+900;n.pathT=0;n.goalKind=0;}
    else if(!n.foeVis){ // lost sight: go after them, swinging wide to come from the side
      if(holdObj){n.wantCrouch=true;}
      else if(n.goalKind!=2&&now-n.hurtT>2500&&ChaseFull(b.pos,n.foe,n.foePos)){n.foe=0;n.path.clear();n.goalKind=0;}
      else{if(now-n.coverT>7000&&n.role==1&&n.foeDist>500&&FindCover(pl,b,n,n.foePos)){n.coverT=now;n.peek=false;n.peekT=now+500;n.pathT=0;}
        if(now-n.pathT>2600||n.goalKind!=2){Avoid av={n.foeDist>450&&n.role!=2,b.pos,n.foePos,420};if(!Route(b,n,n.foePos,av,now))n.foe=0;n.goalKind=2;}dir=Steer(b,n);if(n.pi+1>=n.path.size()&&lost>2500)n.foe=0;}}
    else{ // in the open with a target: keep the weapon's range and keep moving sideways
      V3 to=Norm(mk(n.foePos.x-b.pos.x,0,n.foePos.z-b.pos.z)),side=mk(to.z,0,-to.x);if(now>n.strafeT){bool far_=n.foeDist>900;n.strafeT=now+(n.strafe==0?1800:1400)+rand()%1800;n.weave=R11()*0.55f;n.strafe=n.strafe!=0?(rand()%(far_?10:3)?0.f:-n.strafe):(rand()%(far_?3:2)?0.f:rand()%2?1.f:-1.f);}
      float push=n.foeDist>wi.best*1.25f?0.9f:n.foeDist<wi.best*0.45f&&wi.best>500?-0.7f:0.f;dir=side*n.strafe+to*(push+(n.strafe!=0?n.weave*sinf(now*0.0016f):0.f));if(Len(dir)>0.01f)dir=Norm(dir);speed=push>0?RUN_V:WALK_V;
      V3 feet=b.pos-mk(0,HALF,0);int here=Nearest(feet,1,80);if(here>=0&&Len(dir)>0.01f){V3 q=feet+dir*70;if(Nearest(q,1,80)<0||FindNode(CellOf(q.x),CellOf(q.z),feet.y,60)<0){n.strafe=0;dir=push?Norm(to*push):mk(0,0,0);}}
      if(n.foeDist>1100&&wi.best>900&&n.strafe==0)n.wantCrouch=true;
      if(n.goalKind!=3)n.goalKind=3;if(now-n.coverT>6000&&(n.role==1||now-n.hurtT<500)&&rand()%20==0&&FindCover(pl,b,n,n.foePos)){n.coverT=now;n.peek=false;n.peekT=now+500;n.pathT=0;}}}
  else{n.cover=-1;n.peek=false;
    int foot,rim,at=!b.mech&&b.ground?Nearest(b.pos-mk(0,HALF,0)):-1;bool out=Hole(at)&&!(obj&&Near(b.pos,og,orad))&&(!n.noOutT||now-n.noOutT>8000);
    if(out){V3 f=b.pos-mk(0,HALF,0);if(n.goalKind!=6||now-n.pathT>5000){if(WayOut(at,&foot,&rim)){n.climbTo=g_nav[rim].p+mk(0,HALF+4,0);Route(b,n,g_nav[foot].p+mk(0,HALF,0),none,now);n.goalKind=6;Log("bot%d is in a hole at %.0f %.0f %.0f, way out %.0f %.0f %.0f",BotId(bot),b.pos.x,b.pos.y,b.pos.z,n.climbTo.x,n.climbTo.y,n.climbTo.z);}else{out=false;n.noOutT=now;}}
      if(out){if(Len2D(n.goal-b.pos)<30){n.climb=true;n.climbT=now;}else{dir=Steer(b,n);if(Len(dir)<0.01f){V3 d=n.goal-b.pos;d.y=0;dir=Norm(d);}}}}
    if(out){}else if(obj){if(!Near(b.pos,og,orad)){if(now-n.pathT>3000||n.goalKind!=4||Len(n.goal-og)>150){Avoid av={urgent<2&&n.role==0&&n.foe!=0,b.pos,n.foePos,400};if(!Route(b,n,og,av,now)&&n.path.empty()){RandomGoal(b,n,now);n.goal=og;}n.goalKind=4;}dir=Steer(b,n);n.sprint=!n.foeVis;}
      else{ // hold the spot: small moves inside it
        if(now>n.strafeT){n.strafeT=now+1500+rand()%2500;n.strafe=R11()*3.14f;n.wantCrouch=false;}V3 q=og+DirOf(n.strafe,0)*(orad*0.5f);V3 d=q-b.pos;d.y=0;if(Len(d)>40&&urgent<2){dir=Norm(d);speed=WALK_V;V3 f=b.pos-mk(0,HALF,0)+dir*60;if(FindNode(CellOf(f.x),CellOf(f.z),f.y,60)<0)dir=mk(0,0,0);}}}
    else{if(n.goalKind!=5||n.path.empty()||n.pi+1>=n.path.size()||now-n.pathT>25000){if(now-n.pathT>600){RandomGoal(b,n,now);n.goalKind=5;}}dir=Steer(b,n);n.sprint=n.path.size()-n.pi>10&&!n.foe;}}
  if(obj&&orad<60&&Near(b.pos,og,110)&&!(fight&&urgent<2)){V3 d=og-b.pos;d.y=0;if(Len(d)>8)dir=Norm(d);}   // last steps: straight onto it
  if(b.mech)speed=min(speed,420.f);else if(n.sprint&&!n.reloadT&&now>n.switchT)speed=SPRINT_V;if(n.path.size()&&n.pi<n.path.size()&&g_nav[n.path[n.pi]].duck)n.wantCrouch=true;
  if(!n.wantCrouch&&b.crouch){V3 f=b.pos-mk(0,HALF,0);if(Ray(f+mk(0,40,0),f+mk(0,172,0)))n.wantCrouch=true;}if(b.mech)n.wantCrouch=false;{bool c=n.wantCrouch&&b.ground;if(c!=b.crouch&&(now-n.duckT>1000||!b.ground)){b.crouch=c;n.duckT=now;}}if(b.crouch)speed=min(speed,DUCK_V);
  // stuck: new route, then a random way out
  if(Len(dir)>0.1f){if(now-n.stuckT>900){if(Len2D(b.pos-n.stuckPos)<45){n.stuckN++;n.pathT=0;n.goalKind=0;n.cover=-1;if(n.stuckN>1){n.strafeT=now+700;RandomGoal(b,n,now);n.goalKind=n.stuckN>3?5:0;}}else n.stuckN=0;n.stuckT=now;n.stuckPos=b.pos;}}else{n.stuckT=now;n.stuckPos=b.pos;}
  if(!b.mech&&!g_lad.empty()&&!(n.foeVis&&n.foeDist<1500)&&!n.stuckN){if(LadStart(cli,pl,b,n,BotId(bot),now)){return;}if(now<n.ladHold){dir=mk(0,0,0);n.stuckT=now;n.stuckPos=b.pos;}}
  V3 away;if(Danger(b.pos,now,&away)){dir=away;speed=RUN_V;n.wantCrouch=false;}   // get out of a grenade's way
  else if(Len(dir)>0.1f&&!g_booms.empty()&&Danger(b.pos+dir*130,now,&away)){dir=mk(0,0,0);n.stuckT=now;n.stuckPos=b.pos;}
  // wedged in a corner: step straight back onto known ground, if nothing solid is between
  if(n.stuckN>=3&&now>n.freeT+1500){V3 f=b.pos-mk(0,HALF,0);float bd=1e9f;int R=n.stuckN>=6?5:2;for(int x=-R;x<=R;x++)for(int z=-R;z<=R;z++){int k=FindNode(CellOf(f.x)+x,CellOf(f.z)+z,f.y,90);if(k<0||g_nav[k].wall>5)continue;V3 q=g_nav[k].p;float l=Len2D(q-f)+g_nav[k].wall*12;if(l<bd&&Len2D(q-f)>12&&(n.stuckN>=10||Clear(f+mk(0,100,0),q+mk(0,100,0)))){bd=l;n.freeTo=q;}}if(bd<1e8f)n.freeT=now+1400;}
  if(now<n.freeT){V3 f=b.pos-mk(0,HALF,0),d=n.freeTo-f;float l=Len(d),st=200*dt;if(l<=st+2){b.pos=n.freeTo+mk(0,HALF,0);n.freeT=0;n.stuckN=0;n.pathT=0;n.goalKind=0;}else b.pos=b.pos+d*(st/l);b.vel=d*(200/max(l,1.f));b.ground=true;n.vy=0;}
  else{if(now<n.sideT&&Len(dir)>0.1f)dir=Norm(dir*0.3f+n.sideV);float back=Len(dir)>0.1f?fabsf(AngDiff(atan2f(dir.x,dir.z),b.yaw)):0;if(!b.mech&&n.foeVis&&back>1.9f)speed=min(speed,WALK_V);else if(!b.mech&&back>1.0f)speed=min(speed,RUN_V);Move(b,n,dir,speed,dt);}   // nobody sprints sideways or backwards
  // look and shoot
  V3 eye=b.pos+mk(0,EyeH(b),0);
  if(thr){Turn(b,atan2f(n.grenDir.x,n.grenDir.z),asinf(n.grenDir.y),dt,9);}
  else if(n.foe&&(n.foeVis||lost<600||(lost<4500&&(Len2D(b.vel)<150||fabsf(AngDiff(atan2f(n.foePos.x-b.pos.x,n.foePos.z-b.pos.z),atan2f(b.vel.x,b.vel.z)))<(n.sprint?0.5f:1.7f))))){V3 t=n.foePos+n.foeVel*(n.foeVis?0.06f:0.f)+mk(0,n.foeDist<900&&(n.role==2)?55.f:28.f,0);V3 d=t-eye;float l=max(Len(d),1.f);
    if(now>n.errT){n.errT=now+220+rand()%260;float on=min(1.f,(now-n.foeFirst)/1800.f),m=(1.15f-g_skill)*(0.055f-0.035f*on)*(Len2D(b.vel)>350?1.4f:1.f)*(now-n.hurtT<400?1.4f:1.f);n.errY=R11()*m;n.errP=R11()*m*0.7f;}
    Turn(b,atan2f(d.x,d.z)+n.errY,asinf(d.y/l)+n.errP,dt,5+7*g_skill);
    if(n.foeVis&&now-n.foeFirst>170+(DWORD)((1-g_skill)*420)&&!thr){float e=fabsf(AngDiff(atan2f(d.x,d.z),b.yaw))+fabsf(asinf(d.y/l)-b.pitch);if(e<0.035f+45/l&&l<wi.far_*1.4f)Shoot(cli,pl,b,n,now);}}
  else if(Len2D(b.vel)>60){ // the head leads the feet: look into the next turn, now and then into a side opening
    float mv=atan2f(b.vel.x,b.vel.z),lim=n.sprint?0.55f:1.25f,ty=mv,tp=0;V3 o;
    if(Ahead(b,n,n.sprint?520.f:400.f,&o)){V3 d=o+mk(0,150,0)-eye;float l=Len2D(d);if(l>120){ty=mv+max(-lim,min(lim,AngDiff(atan2f(d.x,d.z),mv)));tp=max(-0.45f,min(0.45f,atan2f(d.y,l)));}}
    if(now>n.lookT){n.lookT=now+1500+rand()%2200;if(!n.sprint){float open[2];for(int k=0;k<2;k++){RayI h;V3 q=DirOf(mv+(k?-1.1f:1.1f),0);open[k]=Ray(eye,eye+q*1000,&h)?Len(h.p-eye):1000;}
        int k=open[1]>open[0];if(open[k]>700&&open[1-k]<450){n.lookYaw=k?-1.1f:1.1f;n.glanceT=now+450+rand()%450;}}}
    if(now<n.glanceT&&!n.sprint){ty=mv+n.lookYaw;tp=0;}Turn(b,ty,tp,dt,5);}
  else{if(now>n.lookT){n.lookT=now+900+rand()%1600;n.lookYaw=R11()*1.6f;}Turn(b,b.yaw+n.lookYaw*dt,0,dt,3);}
}
