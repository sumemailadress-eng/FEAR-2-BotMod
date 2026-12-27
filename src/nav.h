// Navigation: the multiplayer maps ship without bot data, so BotMod surveys them with ray tests, outwards from known ground, and saves the result.
#include <unordered_map>
#include <algorithm>
#include <queue>
static const float CELL=48,EYE=75,MAN=95.1f;static float HALF=95.1f;static bool g_wide;            // HALF: height of a player's origin above the floor
static const int DX[8]={1,1,0,-1,-1,-1,0,1},DZ[8]={0,1,1,1,0,-1,-1,-1};
struct Node{V3 p;int to[8];u8 low,high,duck,wall;u32 comp;};    // to: neighbours; low/high: cover walls per direction; duck: crouch only
static std::vector<Node>g_nav;static std::unordered_map<long long,std::vector<int>>g_cell;static std::vector<int>g_open;static size_t g_openAt;static bool g_navDone;static std::string g_navFile;static size_t g_savedN;
static long long Key(int x,int z){return ((long long)x<<32)^(u32)z;}
static int CellOf(float v){return (int)floorf(v/CELL+0.5f);}
static int FindNode(int cx,int cz,float y,float tol){auto it=g_cell.find(Key(cx,cz));if(it==g_cell.end())return -1;int b=-1;float bd=tol;for(int i:it->second){float d=fabsf(g_nav[i].p.y-y);if(d<bd){bd=d;b=i;}}return b;}
static int Nearest(V3 feet,int r=4,float tol=130){int cx=CellOf(feet.x),cz=CellOf(feet.z),b=-1;float bd=1e9f;for(int x=-r;x<=r;x++)for(int z=-r;z<=r;z++){int n=FindNode(cx+x,cz+z,feet.y,tol);if(n>=0){V3 d=g_nav[n].p-feet;float q=Len2D(d)+fabsf(d.y)*1.5f;if(q<bd){bd=q;b=n;}}}return b;}
static int AddNode(V3 p,int cx,int cz){Node n;n.p=p;for(int&t:n.to)t=-1;n.low=n.high=n.duck=n.wall=0;n.comp=0;RayI i;
  if(Ray(p+mk(0,12,0),p+mk(0,172,0),&i)){if(i.p.y-p.y<118)return -1;n.duck=1;}
  g_nav.push_back(n);int id=(int)g_nav.size()-1;g_cell[Key(cx,cz)].push_back(id);g_open.push_back(id);return id;}
static void Seed(V3 origin){float y;V3 n;if(!Floor(origin+mk(0,20,0),400,&y,&n))return;int cx=CellOf(origin.x),cz=CellOf(origin.z);for(int x=-1;x<=1;x++)for(int z=-1;z<=1;z++){V3 q=mk((cx+x)*CELL,origin.y,(cz+z)*CELL);if(FindNode(cx+x,cz+z,y,60)>=0)continue;if(Ray(mk(origin.x,y+60,origin.z),mk(q.x,y+60,q.z)))continue;float fy;if(Floor(mk(q.x,y+60,q.z),140,&fy,&n)&&n.y>0.6f)if(AddNode(mk(q.x,fy,q.z),cx+x,cz+z)>=0)g_navDone=false;}}
static bool Passable(V3 a,V3 b,bool duck){V3 d=Norm(mk(b.x-a.x,0,b.z-a.z)),s=mk(d.z*20,0,-d.x*20);float hi=duck?95.f:150.f;
  V3 lo=mk(0,46,0),up=mk(0,hi,0);return Clear(a+lo,b+lo+d*18)&&Clear(a+up,b+up+d*18)&&Clear(a+lo+s,b+lo+s)&&Clear(a+lo-s,b+lo-s)&&Clear(a+mk(0,95,0)+s,b+mk(0,95,0)-s);}
// a ledge too high to step on but low enough to jump on (a player clears about 100 units)
static const float JUMP_MIN=50,JUMP_MAX=90;
static int JumpUp(V3 p,V3 q,int cx,int cz){float y;V3 n;if(!Floor(mk(q.x,p.y+JUMP_MAX+4,q.z),JUMP_MAX+4-JUMP_MIN,&y,&n)||n.y<0.8f)return -1;float up=y-p.y;if(up<JUMP_MIN||up>JUMP_MAX)return -1;
  if(Ray(p+mk(0,60,0),p+mk(0,up+190,0)))return -1;V3 a=mk(p.x,y,p.z),b=mk(q.x,y,q.z);for(float h=12;h<=170;h+=52)if(Ray(a+mk(0,h,0),b+mk(0,h,0))||Ray(b+mk(0,h,0),a+mk(0,h,0)))return -1;if(Ray(b+mk(0,10,0),b+mk(0,178,0)))return -1;
  int t=FindNode(cx,cz,y,24);return t<0?AddNode(b,cx,cz):t;}
static void Expand(int id){V3 p=g_nav[id].p;int cx=CellOf(p.x),cz=CellOf(p.z);
  for(int k=0;k<8;k++){V3 q=mk((cx+DX[k])*CELL,p.y,(cz+DZ[k])*CELL);float y;V3 n;int t=-1;
    if(!Ray(p+mk(0,60,0),q+mk(0,60,0))){if(Floor(q+mk(0,60,0),440,&y,&n)&&n.y>0.6f&&y-p.y<50){V3 f=mk(q.x,y,q.z);V3 land=y<p.y-50?mk(q.x,p.y,q.z):f;
        if(Passable(p,land,g_nav[id].duck!=0)){t=FindNode(cx+DX[k],cz+DZ[k],y,24);if(t<0)t=AddNode(f,cx+DX[k],cz+DZ[k]);}}}
    if(t<0){g_nav[id].wall++;V3 d=mk((float)DX[k],0,(float)DZ[k]);d=Norm(d)*70;bool lo=Ray(p+mk(0,55,0),p+mk(0,55,0)+d),hi=Ray(p+mk(0,150,0),p+mk(0,150,0)+d);if(lo&&hi)g_nav[id].high|=1<<k;else if(lo)g_nav[id].low|=1<<k;}
    if(t<0)t=JumpUp(p,q,cx+DX[k],cz+DZ[k]);
    g_nav[id].to[k]=t;}}
// comp 1: can be walked to from a spawn point. Everything else (roofs, inside of platforms) is never a destination.
static std::vector<u8>g_clr;     // free cells between a node and the nearest obstacle; mechs need room
static void MarkClear(){g_clr.clear();bool any=false;for(Ent&e:g_ents)if(e.cls==C_MECH)any=true;if(!any)return;g_clr.assign(g_nav.size(),9);std::vector<int>q;
  for(size_t i=0;i<g_nav.size();i++){Node&n=g_nav[i];if(n.wall||n.duck||Ray(n.p+mk(0,60,0),n.p+mk(0,300,0))){g_clr[i]=0;q.push_back((int)i);}}
  for(size_t i=0;i<q.size();i++){int c=g_clr[q[i]]+1;if(c>=9)continue;for(int v:g_nav[q[i]].to)if(v>=0&&v<(int)g_clr.size()&&g_clr[v]>c){g_clr[v]=(u8)c;q.push_back(v);}}
  int h[4]={0};for(u8 c:g_clr)h[c>=3?3:c]++;Log("nav: clearance 0:%d 1:%d 2:%d 3+:%d",h[0],h[1],h[2],h[3]);}
static int Room(int i){return i>=0&&i<(int)g_clr.size()?g_clr[i]:9;}
// steps to the nearest wall or edge. People walk down the middle, so ground beside a wall costs more.
static std::vector<u8>g_mid;static bool g_midOn=true;
static void MarkMid(){g_mid.assign(g_nav.size(),4);std::vector<int>q;for(size_t i=0;i<g_nav.size();i++)if(g_nav[i].wall||g_nav[i].duck){g_mid[i]=0;q.push_back((int)i);}
  for(size_t i=0;i<q.size();i++){int c=g_mid[q[i]]+1;if(c>=4)continue;for(int v:g_nav[q[i]].to)if(v>=0&&v<(int)g_mid.size()&&g_mid[v]>c){g_mid[v]=(u8)c;q.push_back(v);}}}
// places where the server held a bot back although the survey saw nothing in the way (railings, glass, small props): learned while playing
static std::vector<u8>g_bump;static int Bump(int i){return i>=0&&i<(int)g_bump.size()?g_bump[i]:0;}
static int Mid(int i){return g_midOn&&i>=0&&i<(int)g_mid.size()?g_mid[i]:4;}
static bool g_reach,g_marked;
// Ladders link two spots that are far apart in height. They come from the live map each time and are not part of the saved survey.
struct LadBox{V3 p,f;float lo,hi;};struct Lad{LadBox b;V3 line;int foot,top;DWORD shun;};     // f: the side a player climbs on; line: where the body hangs; shun: leave it alone until then
static std::vector<LadBox>g_box;static std::vector<Lad>g_lad;static std::vector<u8>g_ladF,g_ladT;static bool g_ladTest;
static int To(int i,int k){if(k<8)return g_nav[i].to[k];const std::vector<u8>&m=k==8?g_ladF:g_ladT;if(i>=(int)m.size()||!m[i])return -1;const Lad&l=g_lad[m[i]-1];return k==8?l.top:l.foot;}
static int LadOf(int a,int b){for(int k=8;k<10;k++)if(a>=0&&To(a,k)==b&&b>=0)return (k==8?g_ladF:g_ladT)[a]-1;return -1;}
static int LadAhead(const std::vector<int>&p,size_t i){for(size_t e=i+16;i+1<p.size()&&i<e;i++)if(LadOf(p[i],p[i+1])>=0)return (int)i;return -1;}   // the next place on a route where a ladder starts
static void LinkLadders(){g_lad.clear();g_ladF.assign(g_nav.size(),0);g_ladT.assign(g_nav.size(),0);for(LadBox&b:g_box){Lad l;l.b=b;l.line=b.p+b.f*39;l.line.y=b.p.y;l.foot=l.top=-1;l.shun=0;float bf=1e9f,bt=1e9f;V3 beh=b.p-b.f*85;
    for(int pass=0;pass<2;pass++){V3 c=pass?beh:l.line;int cx=CellOf(c.x),cz=CellOf(c.z);for(int x=-3;x<=3;x++)for(int z=-3;z<=3;z++){auto it=g_cell.find(Key(cx+x,cz+z));if(it==g_cell.end())continue;for(int k:it->second){Node&n=g_nav[k];if(n.duck)continue;float d=Len2D(n.p-c),s=Dot(n.p-b.p,b.f);
        if(!pass){if(n.p.y<b.lo-60||n.p.y>b.lo+220||s<8||d>110)continue;float q=d+fabsf(n.p.y-b.lo-40)*0.3f;if(q<bf&&Clear(mk(l.line.x,n.p.y+100,l.line.z),n.p+mk(0,100,0))){bf=q;l.foot=k;}}
        else{if(l.foot<0||n.p.y<g_nav[l.foot].p.y+150||n.p.y<b.hi-330||n.p.y>b.hi+30||s>-20||d>130||g_ladT[k])continue;float q=d+n.wall*4.f+fabsf(n.p.y-b.hi+210)*0.4f;if(q<bt&&Clear(mk(l.line.x,n.p.y+130,l.line.z),n.p+mk(0,130,0))){bt=q;l.top=k;}}}}}
    bool ok=l.foot>=0&&l.top>=0&&!g_ladF[l.foot];Log("nav: ladder at %.0f %.0f (%.0f to %.0f): foot %d top %d%s",b.p.x,b.p.z,b.lo,b.hi,l.foot,l.top,ok?"":" - not usable");if(!ok||g_lad.size()>=250)continue;g_lad.push_back(l);g_ladF[l.foot]=g_ladT[l.top]=(u8)g_lad.size();}}
// Every step or jump up can also be taken down again; the survey misses some of those.
static int LinkDown(){int c=0;for(size_t i=0;i<g_nav.size();i++)for(int k=0;k<8;k++){int v=g_nav[i].to[k];if(v<0||v>=(int)g_nav.size()||g_nav[v].p.y<g_nav[i].p.y-1||g_nav[v].p.y>g_nav[i].p.y+JUMP_MAX+4)continue;int&r=g_nav[v].to[(k+4)&7];if(r<0){r=(int)i;c++;}}return c;}
// comp: 0 not reachable, 1 a hole you can drop into but not walk out of (players use a ladder), 2 the main area, 3 leads to the main area but not back (spawn rooms)
static void Flood(const std::vector<int>&from,const std::vector<std::vector<int>>*back,std::vector<u8>&m){m.assign(g_nav.size(),0);std::vector<int>q;for(int k:from)if(!m[k]){m[k]=1;q.push_back(k);}
  for(size_t i=0;i<q.size();i++){if(back){for(int v:(*back)[q[i]])if(!m[v]){m[v]=1;q.push_back(v);}}else for(int k=0;k<10;k++){int v=To(q[i],k);if(v>=0&&v<(int)g_nav.size()&&!m[v]){m[v]=1;q.push_back(v);}}}}
static void MarkFrom(const std::vector<int>&starts){int links=LinkDown();LinkLadders();size_t N=g_nav.size();std::vector<u8>R,F,B,bf,bb;Flood(starts,0,R);std::vector<int>in;for(size_t i=0;i<N;i++)if(R[i])in.push_back((int)i);for(Node&n:g_nav)n.comp=0;g_reach=in.size()>200;if(!g_reach)return;
  std::vector<std::vector<int>>back(N);for(size_t i=0;i<N;i++)for(int k=0;k<10;k++){int v=To((int)i,k);if(v>=0&&v<(int)N)back[v].push_back((int)i);}
  size_t best=0;for(int t=0;t<10&&best<in.size()*0.6;t++){std::vector<int>one(1,in[(in.size()-1)*((t*7)%10)/9]);Flood(one,0,F);Flood(one,&back,B);size_t c=0;for(int k:in)c+=F[k]&B[k];if(c>best){best=c;bf=F;bb=B;}}
  int h[4]={0};for(int k:in){g_nav[k].comp=!bb[k]?1:bf[k]?2:3;h[g_nav[k].comp]++;}Log("nav: %u starts reach %u of %u nodes: main area %d, holes %d, one-way starts %d, %d links added",(u32)starts.size(),(u32)in.size(),(u32)N,h[2],h[1],h[3],links);}
static bool Hole(int k){return g_reach&&k>=0&&g_nav[k].comp==1;}
static void LadCollect();
static void MarkReach(){g_marked=true;LadCollect();MarkClear();MarkMid();std::vector<int>q;for(Ent&e:g_ents)if(e.cls==C_START){V3 p;float y;if(!EntPos(e,&p)||!Floor(p+mk(0,20,0),400,&y))continue;int k=Nearest(mk(p.x,y,p.z),2,60);if(k>=0)q.push_back(k);}MarkFrom(q);}
static int NearestGoal(V3 f,int r,float tol){if(!g_reach)return Nearest(f,r,tol);int cx=CellOf(f.x),cz=CellOf(f.z),b=-1;float bd=1e9f;for(int x=-r;x<=r;x++)for(int z=-r;z<=r;z++){auto it=g_cell.find(Key(cx+x,cz+z));if(it==g_cell.end())continue;for(int k:it->second){if(!g_nav[k].comp)continue;V3 d=g_nav[k].p-f;if(fabsf(d.y)>tol)continue;float q=Len2D(d)+fabsf(d.y)*0.8f;if(q<bd){bd=q;b=k;}}}return b;}
static void NavSave(){FILE*f=fopen(g_navFile.c_str(),"wb");if(!f)return;u32 h[3]={0x4E563205,(u32)g_nav.size(),sizeof(Node)};fwrite(h,4,3,f);if(h[1])fwrite(&g_nav[0],sizeof(Node),h[1],f);fclose(f);}
static void NavLoad(const char*map){g_reach=g_marked=false;g_lad.clear();g_ladF.clear();g_ladT.clear();g_bump.clear();g_nav.clear();g_cell.clear();g_open.clear();g_openAt=0;g_navDone=false;g_savedN=0;CreateDirectoryA((std::string(g_dir)+"\\nav").c_str(),0);std::string m=map;for(char&c:m)if(c=='\\'||c=='/'||c==':'||c=='.')c='_';g_navFile=std::string(g_dir)+"\\nav\\"+m+".nav";
  FILE*f=fopen(g_navFile.c_str(),"rb");if(f){u32 h[3]={0};fread(h,4,3,f);if(h[0]==0x4E563205&&h[2]==sizeof(Node)&&h[1]<400000){g_nav.resize(h[1]);if(h[1])fread(&g_nav[0],sizeof(Node),h[1],f);for(u32 i=0;i<h[1];i++)g_cell[Key(CellOf(g_nav[i].p.x),CellOf(g_nav[i].p.z))].push_back(i);g_navDone=h[1]>0;g_savedN=h[1];}fclose(f);}Log("nav %s: %u nodes loaded",g_navFile.c_str(),(u32)g_nav.size());}
static void NavWork(double ms){if(g_openAt>=g_open.size()){if(!g_navDone&&!g_nav.empty()){g_navDone=true;g_open.clear();g_openAt=0;if(g_nav.size()!=g_savedN){g_savedN=g_nav.size();NavSave();Log("nav complete: %u nodes, %d rays",(u32)g_nav.size(),g_rays);}}return;}
  LARGE_INTEGER f,a,b;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);do{for(int i=0;i<8&&g_openAt<g_open.size()&&g_nav.size()<150000;i++)Expand(g_open[g_openAt++]);QueryPerformanceCounter(&b);}while((b.QuadPart-a.QuadPart)*1000.0/f.QuadPart<ms&&g_openAt<g_open.size()&&g_nav.size()<150000);
  if(g_nav.size()>=150000)g_openAt=g_open.size();}
// ---- shortest path; "avoid" makes routes that swing around an enemy's line of fire
struct Avoid{bool on;V3 from,to;float r;};
static u8 g_lane[8192];static bool g_lanes,g_own;             // how many others are using each stretch of corridor (see spread.h)
static int LaneOf(V3 p){return (int)(((u32)(int)floorf(p.x/200)*73856093u^(u32)(int)floorf(p.z/200)*19349663u^(u32)(int)floorf(p.y/220)*83492791u)&8191);}
static std::vector<float>g_g;static std::vector<int>g_from;static std::vector<u32>g_mark;static u32 g_gen;
static bool FindPath(int s,int t,std::vector<int>&out,const Avoid&av,int cap=60000){out.clear();int nearN=s;float nearH=1e9f;if(s<0||t<0)return false;size_t N=g_nav.size();if(g_g.size()<N){g_g.resize(N);g_from.resize(N);g_mark.resize(N,0);}g_gen++;bool dry=!Hole(s)&&!Hole(t);   // never through a hole
  typedef std::pair<float,int>P;std::priority_queue<P,std::vector<P>,std::greater<P>>q;V3 T=g_nav[t].p;g_g[s]=0;g_from[s]=-1;g_mark[s]=g_gen;q.push(P(Len(T-g_nav[s].p),s));int n=0;DWORD now=GetTickCount();V3 ln=av.to-av.from;float ll=Dot(ln,ln)+1;
  while(!q.empty()&&n++<cap){int u=q.top().second;float fu=q.top().first;q.pop();if(u==t)break;if(g_wide){float h=Len(T-g_nav[u].p);if(h<nearH){nearH=h;nearN=u;}}if(fu>g_g[u]+Len(T-g_nav[u].p)+0.5f)continue;
    for(int k=0;k<(g_wide?8:10);k++){int v=To(u,k);if(v<0||v>=(int)N||(dry&&Hole(v)))continue;V3 d=g_nav[v].p-g_nav[u].p;if(g_wide&&(d.y>JUMP_MIN||(Room(v)<1&&Room(u)>0)))continue;static const float SIDE[5]={55,22,7,0,0};float c=Len(d);c+=g_wide?(Room(v)<2?700.f:max(0,4-Room(v))*60.f):g_nav[v].wall*5.f+SIDE[Mid(v)]+min(Bump(v),4)*160.f+(g_nav[v].duck?70.f:0)+(d.y<-60?60.f:0)+(d.y>JUMP_MIN?160.f:0);
      if(k>7){if(now<g_lad[LadOf(u,v)].shun)continue;c=Len(d)+(g_ladTest?0:350+fabsf(d.y)*(d.y>0?1.6f:0.5f));}   // time on the ladder, counted as running distance
      if(g_lanes){u8 q=g_lane[LaneOf(g_nav[v].p)];c*=(1+0.45f*(q&7))*(g_own&&!(q&128)?1.3f:1.f);}
      if(av.on){V3 w=g_nav[v].p-av.from;float h=Dot(w,ln)/ll;if(h>0.1f&&h<1.0f){float dd=Len2D(w-ln*h);if(dd<av.r)c+=(av.r-dd)*0.25f;}}
      float g=g_g[u]+c;if(g_mark[v]!=g_gen||g<g_g[v]-0.01f){g_mark[v]=g_gen;g_g[v]=g;g_from[v]=u;q.push(P(g+Len(T-g_nav[v].p),v));}}}
  if(g_mark[t]!=g_gen){if(!g_wide||nearN==s)return false;t=nearN;}for(int v=t;v>=0;v=g_from[v])out.push_back(v);std::reverse(out.begin(),out.end());return true;}
static bool LineWalk(V3 a,int b,int*mid=0){V3 d=g_nav[b].p-a;float l=Len2D(d);int n=(int)(l/24)+1;int cur=Nearest(a,1,70);if(cur<0)return false;for(int i=1;i<=n;i++){V3 p=a+d*((float)i/n);int c=FindNode(CellOf(p.x),CellOf(p.z),g_nav[cur].p.y,55);if(c<0)return false;if(c!=cur){bool ok=false;if(g_wide&&Room(c)<2)return false;for(int k=0;k<8;k++)if(g_nav[cur].to[k]==c)ok=true;if(!ok||Bump(c))return false;cur=c;if(mid)*mid=min(*mid,Mid(c));}}return cur==b;}
