// Ladders: riding them the way a player does. A player holds on 39 units in front of the ladder, facing it, climbs 148 units a second hand over hand,
// swings over the top in a second and a half, and slides down. (Recorded from a real player.)
static const float LAD_UP=148,LAD_DOWN=330,LAD_TOP=128;
static bool LadGeo(const Ent&e,LadBox*o){char*h=(char*)ObjOf(e.o);if(!h)return false;V3 p;if(!GetPos(h,&p))return false;Q4 q;memcpy(&q,h+0x20,16);V3 a,b;memcpy(&a,h+0x48,12);memcpy(&b,h+0x54,12);
  V3 f=mk(2*(q.x*q.z+q.w*q.y),0,1-2*(q.x*q.x+q.y*q.y));if(Len(f)<0.5f||b.y-a.y<100||b.y-a.y>6000||a.y>p.y+1||b.y<p.y-1)return false;o->p=p;o->f=Norm(f);o->lo=a.y;o->hi=b.y;return true;}
static void LadCollect(){g_box.clear();LadBox l;for(Ent&e:g_ents)if(e.cls==C_LADDER&&LadGeo(e,&l))g_box.push_back(l);}
static void*LadObj(const Lad&l){LadBox b;for(Ent&e:g_ents)if(e.cls==C_LADDER&&LadGeo(e,&b)&&Len(b.p-l.b.p)<5)return ObjOf(e.o);return 0;}
// "holding this ladder" (none = let go), and the weapon goes away while both hands are busy
static void LadSay(void*cli,void*obj){{Out o(118);o.v3(mk(0,0,0));Q4 q={0,0,0,1};o.crot(q);o.bits(2,8);o.obj(obj);o.v3(mk(0,0,0));o.bits(0,8);o.send(cli);}
  if(!obj){Out o(119);o.bits(6,8);o.bits(0,1);o.send(cli);}{Out o(119);o.bits(8,8);o.bits(obj?0:1,1);o.send(cli);}}
// is somebody in the way? going the same way is fine once they are well ahead
static bool LadBusy(const Lad&l,char*pl,V3 me,bool up){for(Person&q:g_people){if(q.pl==pl||!Alive(q.pl))continue;V3 p=PosOf(q.pl);if(Len2D(p-l.line)>60||p.y<l.b.lo-20||p.y>l.b.hi+60)continue;float d=up?p.y-me.y:me.y-p.y;if(Len2D(p-l.line)<25&&d>-60&&d<=30)return true;if(d>30&&(d<260||fabsf(p.y-(up?g_nav[l.foot].p.y:g_nav[l.top].p.y)-HALF)>120))return true;}return false;}
static float Ease(float u){u=max(0.f,min(1.f,u));return u*u*(3-2*u);}
static void LadEnd(void*cli,char*pl,Body&b,Brain&n,int id,DWORD now,const char*how){Lad&l=g_lad[n.lad-1];V3 s=PosOf(pl);LadSay(cli,0);Log("bot%d %s ladder %.0f %.0f %s, %.1f s, server has it %.0f away",id,how,l.b.p.x,l.b.p.z,n.ladUp?"up":"down",(now-n.ladT0)*0.001f,Len(s-b.pos));n.lad=0;n.ladAnim=0;b.ladder=false;b.vel=mk(0,0,0);n.vy=0;n.stuckT=now;n.stuckPos=b.pos;n.stuckN=0;n.syncT=0;}
static bool LadStart(void*cli,char*pl,Body&b,Brain&n,int id,DWORD now){int k=LadAhead(n.path,n.pi);if(k<0||(int)n.pi!=k||b.crouch||!b.ground||n.reloadT||n.grenStep||now<n.switchT)return false;int e=n.path[k],to=n.path[k+1];if(Len2D(g_nav[e].p-b.pos)>36||fabsf(g_nav[e].p.y+HALF-b.pos.y)>70)return false;
  int i=LadOf(e,to);if(i<0)return false;Lad&l=g_lad[i];bool up=to==l.top;
  if(LadBusy(l,pl,b.pos,up)){if(!n.ladWait)n.ladWait=now;if(now-n.ladWait>5000){n.ladWait=0;l.shun=now+15000;n.pathT=0;n.goalKind=0;n.path.clear();}else n.ladHold=now+200;return false;}
  void*o=LadObj(l);if(!o){l.shun=now+60000;n.path.clear();n.goalKind=0;Log("bot%d: ladder object is gone",id);return false;}
  n.ladWait=0;n.lad=i+1;n.ladUp=up;n.ladSt=0;n.ladT=n.ladT0=now;n.ladA=b.pos;n.ladR=false;n.ladStep=0;b.ladder=true;LadSay(cli,o);Log("bot%d takes ladder %.0f %.0f %s from %.0f %.0f %.0f",id,l.b.p.x,l.b.p.z,up?"up":"down",b.pos.x,b.pos.y,b.pos.z);return true;}
static void LadRide(void*cli,char*pl,Body&b,Brain&n,int id,DWORD now,float dt){
  if(n.lad>(int)g_lad.size()){n.lad=0;b.ladder=false;return;}Lad&l=g_lad[n.lad-1];V3 foot=g_nav[l.foot].p+mk(0,HALF,0),top=g_nav[l.top].p+mk(0,HALF,0);float t=(now-n.ladT)*0.001f,hi=top.y-LAD_TOP;V3 was=b.pos;
  b.ground=false;b.crouch=false;n.vy=0;Turn(b,atan2f(-l.b.f.x,-l.b.f.z),n.ladUp&&n.ladSt==1?0.35f:n.ladSt==1?-0.25f:0,dt,9);
  if(n.ladUp){
    if(n.ladSt==0){n.ladAnim="LadderGetOnBottom";float u=Ease(t/0.36f);b.pos=n.ladA+(mk(l.line.x,n.ladA.y+12,l.line.z)-n.ladA)*u;if(t>=0.36f){n.ladSt=1;n.ladT=now;}}
    else if(n.ladSt==1){if(now-n.ladStep>345){n.ladStep=now;n.ladR=!n.ladR;}n.ladAnim=n.ladR?"mpLadderUp_MoveR":"mpLadderUp_MoveL";b.pos=mk(l.line.x,min(hi,b.pos.y+LAD_UP*dt),l.line.z);if(b.pos.y>=hi-0.5f){n.ladSt=2;n.ladT=now;n.ladA=b.pos;}}
    else{n.ladAnim=n.ladR?"LadderGetOffTop_R":"LadderGetOffTop_L";float u=t/1.5f,v=Ease(u/0.75f),h=Ease((u-0.35f)/0.65f);b.pos=mk(n.ladA.x+(top.x-n.ladA.x)*h,n.ladA.y+(top.y+4-n.ladA.y)*v,n.ladA.z+(top.z-n.ladA.z)*h);if(u>=1){b.pos=top;b.ground=true;n.pi++;LadEnd(cli,pl,b,n,id,now,"climbed");}}}
  else{
    if(n.ladSt==0){n.ladAnim="LadderGetOnTop2";float u=t/1.2f,h=Ease(u/0.65f),v=Ease((u-0.35f)/0.65f);b.pos=mk(n.ladA.x+(l.line.x-n.ladA.x)*h,n.ladA.y+(hi-n.ladA.y)*v,n.ladA.z+(l.line.z-n.ladA.z)*h);if(u>=1){n.ladSt=1;n.ladT=now;}}
    else if(n.ladSt==1){n.ladAnim="LadderDown_Slide";float v=LAD_DOWN*min(1.f,0.35f+t*1.6f);b.pos=mk(l.line.x,max(foot.y+8,b.pos.y-v*dt),l.line.z);if(b.pos.y<=foot.y+8.5f){n.ladSt=2;n.ladT=now;n.ladA=b.pos;}}
    else{n.ladAnim="LadderGetOffBottom";float u=Ease(t/0.4f);b.pos=n.ladA+(foot-n.ladA)*u;if(t>=0.4f){b.pos=foot;b.ground=true;n.pi++;LadEnd(cli,pl,b,n,id,now,"slid");}}}
  b.vel=mk(0,(b.pos.y-was.y)/max(dt,0.001f),0);
  if(n.lad){V3 s=PosOf(pl);if(Len(s-b.pos)>160){if(!n.ladOff)n.ladOff=now;if(now-n.ladOff>900){l.shun=now+30000;b.pos=s;b.ground=false;LadEnd(cli,pl,b,n,id,now,"was thrown off");n.path.clear();n.goalKind=0;n.ladOff=0;}}else n.ladOff=0;}
  n.stuckT=now;n.stuckPos=b.pos;}
