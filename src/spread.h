// Keeping bots apart: each one knows where the others on its side are and where they are heading (in deathmatch, everybody), and picks other places and other corridors.
struct Peer{int n;V3 pos,goal;const std::vector<int>*path;size_t pi;char*foe;int kind;};
static std::vector<Peer>g_peers;                        // the others, filled in before each bot acts
static std::unordered_map<long long,DWORD>g_seen;       // when somebody last walked through each part of the map
static long long Part(V3 p){return Key((int)floorf(p.x/900),(int)floorf(p.z/900))*4+((int)floorf(p.y/400)&3);}
static void Visit(V3 p,DWORD now){g_seen[Part(p)]=now;}
// corridors the others are about to use cost more, so a group splits over the available ways
// the way a bot is already on stays cheaper, so asking again does not turn it around
static void MarkLanes(V3 from,const std::vector<int>*own=0,size_t pi=0){memset(g_lane,0,sizeof g_lane);g_own=own!=0;g_lanes=g_own||!g_peers.empty();for(Peer&q:g_peers){if(!q.path)continue;int last=-1;for(size_t i=q.pi;i<q.path->size()&&i<q.pi+120;i++){int k=(*q.path)[i];if(k<0||k>=(int)g_nav.size())continue;V3 p=g_nav[k].p;if(Len2D(p-from)<300)continue;int c=LaneOf(p);if(c!=last&&g_lane[c]<4)g_lane[c]++;last=c;}}
  if(own)for(size_t i=pi;i<own->size();i++){int k=(*own)[i];if(k>=0&&k<(int)g_nav.size())g_lane[LaneOf(g_nav[k].p)]|=128;}}
// a place to go when there is no order: far from where the others are or will be, not visited for a while
static int PickSpot(V3 me,DWORD now,V3 going=mk(0,0,0)){int best=-1;float bs=-1e9f;for(int t=0;t<48;t++){int k=(rand()*32768+rand())%(int)g_nav.size();if(g_reach&&g_nav[k].comp!=2)continue;V3 p=g_nav[k].p;float d=Len(p-me);if(d<700)continue;
    float near_=3000;for(Peer&q:g_peers){near_=min(near_,Len(p-q.pos));near_=min(near_,Len(p-q.goal));}auto it=g_seen.find(Part(p));float age=it==g_seen.end()?90000.f:(float)min(now-it->second,(DWORD)90000);
    float s=near_+age/90000*2200-d*0.12f+(rand()%400)+(Len2D(going)>100?Dot(Norm(mk(going.x,0,going.z)),Norm(p-me))*900:0);if(s>bs){bs=s;best=k;}}return best;}
static int Heading(V3 p,float r){int c=0;for(Peer&q:g_peers)if(Len(q.goal-p)<r||Len(q.pos-p)<r)c++;return c;}
// two are enough to hunt one enemy down
static bool ChaseFull(V3 me,char*foe,V3 at){int c=0;for(Peer&q:g_peers)if(q.foe==foe&&(q.kind==2||q.kind==3)&&Len(q.pos-at)<Len(me-at))c++;return c>=2;}
// holding a place: everybody gets a different side of it, reachable and with nothing solid in between
static bool Post(V3 c,float r,int n,V3*out){for(int t=0;t<4;t++){V3 q=c+DirOf(n*2.399963f+t*0.8f,0)*(r*(0.75f-t*0.12f));int k=NearestGoal(q-mk(0,HALF,0),2,130);if(k<0)continue;V3 p=g_nav[k].p+mk(0,HALF,0);if(Len2D(p-c)>r||!Clear(c,p))continue;*out=p;return true;}return false;}
// the nearest place in this hole with a rim of the main area right above it, and that rim
static bool WayOut(int s,int*foot,int*rim){std::vector<int>q(1,s);std::unordered_map<int,char>m;m[s]=1;for(size_t i=0;i<q.size()&&i<3000;i++){V3 p=g_nav[q[i]].p;int cx=CellOf(p.x),cz=CellOf(p.z);
    for(int k=0;k<8;k++){auto it=g_cell.find(Key(cx+DX[k],cz+DZ[k]));if(it!=g_cell.end())for(int v:it->second){float up=g_nav[v].p.y-p.y;if(g_nav[v].comp>=2&&up>-60&&up<340&&!Ray(p+mk(0,60,0),mk(p.x,max(g_nav[v].p.y,p.y)+170,p.z))&&!Ray(mk(p.x,g_nav[v].p.y+60,p.z),g_nav[v].p+mk(0,60,0))){*foot=q[i];*rim=v;return true;}}}
    for(int v:g_nav[q[i]].to)if(v>=0&&v<(int)g_nav.size()&&!m.count(v)){m[v]=1;q.push_back(v);}}return false;}
