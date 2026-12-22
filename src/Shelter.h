namespace shelter {
struct Spot {Point p{};float z=0;bool marked=false;float cost=0;};
struct Request {unsigned id=0;P pawn=0;vector<Spot> spots;};
struct Result {unsigned id=0;int threats=0;vector<Spot> spots;};
inline SRWLOCK lock=SRWLOCK_INIT;
inline unsigned serial=0;
inline Request pending;
inline Result ready;
inline atomic<bool> requested{false};
bool available(P a){return get<unsigned char>(a+856)==1&&!ptr(a+864);}
bool consider(vector<Spot>& v,Spot s,Point pos,float z){
 float d=distance(pos,s.p);
 if(!sane(s.p)||!(fabs(s.z-z)<68)||d<100||d>1400)return false;
 for(auto& q:v)if(distance(q.p,s.p)<70)return false;
 v.push_back(s);return true;
}
unsigned submit(P world,P pawn,Point pos,float z){
 Request work{++serial,pawn};
 P nav=ptr(ptr(world+232)+40);
 Mesh m(isa(nav,L"RecastNavMesh")?ptr(ptr(nav+1416)+8):0);
 if(!m.valid())return 0;
 // Sample ordinary walkable polygons on the current floor.
 for(int i=0;i<m.count;i++){
 P t=m.tiles+176ULL*i,h=ptr(t+8);
 if(!h||-pos.x<get<float>(h+84)-1400||-pos.x>get<float>(h+96)+1400||
 -pos.y<get<float>(h+92)-1400||-pos.y>get<float>(h+104)+1400)continue;
 int n=get<int>(h+24);
 for(int j=0;j<n&&n<=65536;j++){
 Mesh::Poly poly;
 if(m.polygon(m.id(t,i,j),poly))consider(work.spots,{poly.mid,poly.z},pos,z);
 }}
 stable_sort(work.spots.begin(),work.spots.end(),[&](auto& a,auto& b){return distance(a.p,pos)<distance(b.p,pos);});
 AcquireSRWLockExclusive(&lock);pending=move(work);requested=true;ReleaseSRWLockExclusive(&lock);
 return serial;
}
struct Vec{float x,y,z;};
bool visible(P me,P who,Point p,float height){
 P r=ptr(who+352);Vec from{p.x,p.y,height+26},to{get<float>(r+288),get<float>(r+292),get<float>(r+296)};
 alignas(16) unsigned char hit[256]={};
 return ((bool(*)(P,const Vec*,const Vec*,int,void*,P))(base+0x19b280))(me,&from,&to,3,hit,who);
}
void resolve(P me,vector<P>& enemies,vector<P>& covers){
 if(!requested||!TryAcquireSRWLockExclusive(&lock))return;
 Request work=move(pending);pending={};requested=false;ReleaseSRWLockExclusive(&lock);
 if(!work.id||work.pawn!=me)return;
 Result result{work.id};
 P root=ptr(me+352);Point pos=point(root+288);float z=footHeight(me,root);
 auto dist=[&](P x){return distance(pos,point(ptr(x+352)+288));};
 auto closer=[&](P x,P y){return dist(x)<dist(y);};
 sort(enemies.begin(),enemies.end(),closer);sort(covers.begin(),covers.end(),closer);
 vector<P> threats;
 for(P x:enemies){
 if(dist(x)>3000||threats.size()>=4)break;
 if(get<float>(x+1412)>0&&ptr(x+896)&&!isa(ptr(x+896),L"HatredAICivilianController")&&visible(me,x,pos,z))threats.push_back(x);
 }
 result.threats=int(threats.size());
 vector<Spot> candidates;
 for(P x:covers){
 P r=ptr(x+352);
 if(available(x))consider(candidates,{point(r+288),get<float>(r+296),true},pos,z);
 if(candidates.size()>=10)break;
 }
 if(!threats.empty())for(auto s:work.spots){
 consider(candidates,s,pos,z);if(candidates.size()>=32)break;
 }
 for(auto s:candidates){
 int exposed=0;
 for(P x:threats)if(visible(me,x,s.p,s.z))exposed++;
 if(!threats.empty()&&exposed==int(threats.size()))continue;
 s.cost=exposed*2500.f+(s.marked?0.f:80.f);
 result.spots.push_back(s);
 }
 sort(result.spots.begin(),result.spots.end(),[&](auto& a,auto& b){return a.cost+distance(a.p,pos)<b.cost+distance(b.p,pos);});
 AcquireSRWLockExclusive(&lock);ready=move(result);ReleaseSRWLockExclusive(&lock);
}
bool take(unsigned id,Result& out){
 AcquireSRWLockExclusive(&lock);bool match=ready.id==id;
 if(match){out=move(ready);ready={};}
 ReleaseSRWLockExclusive(&lock);return match;
}
bool choose(Mesh& m,Point pos,float z,const vector<Spot>& spots,Spot& best){
 int tested=0;float low=1e9f;
 for(auto s:spots){
 if(++tested>8)break;
 auto path=m.route(pos,z,s.p,s.z);
 if(path.empty()||distance(path.back(),s.p)>35)continue;
 Point last=pos;float length=0;
 for(auto p:path){length+=distance(last,p);last=p;}
 if(length>1800||length+s.cost>=low)continue;
 low=length+s.cost;best=s;
 }
 return low<1e9f;
}
}
