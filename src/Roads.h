namespace roads {
struct Vec {float x,y,z;};
struct Array {Vec* data=nullptr; int n=0,capacity=0;};
static_assert(sizeof(Vec)==12&&sizeof(Array)==16);
struct Request {unsigned token;P car;Vec goal;};
struct Reply {unsigned token=0;int result=-1;vector<Point> path;};
inline SRWLOCK lock=SRWLOCK_INIT;
inline Request pending{};
inline Reply reply;
inline unsigned serial=0;
unsigned submit(P car,Point end,float height){
 unsigned id=++serial;
 AcquireSRWLockExclusive(&lock);
 pending={id,car,{end.x,end.y,height}};
 ReleaseSRWLockExclusive(&lock);
 return id;
}
bool receive(unsigned token,Reply& out){
 AcquireSRWLockExclusive(&lock);
 bool ready=reply.token==token;
 if(ready)out=move(reply);
 ReleaseSRWLockExclusive(&lock);
 return ready;
}
bool decode(Array a,Vec goal,vector<Point>& points){
 if(!a.data||a.n<2||a.n>a.capacity||a.n>4096)return false;
 // FindPath appends the requested location after the actual navigation points.
 Vec tail=a.data[a.n-1];
 if(tail.x!=goal.x||tail.y!=goal.y||tail.z!=goal.z)return false;
 for(int i=0;i<a.n-1;i++){
 Vec v=a.data[i];Point p{v.x,v.y};
 if(!sane(p)||!isfinite(v.z))return false;
 if(points.empty()||distance(points.back(),p)>45)points.push_back(p);
 }
 return !points.empty();
}
void process(P world,P pc,P hero){
 if(!TryAcquireSRWLockExclusive(&lock))return;
 Request req=pending;pending={};ReleaseSRWLockExclusive(&lock);
 if(!req.token)return;
 Reply out;out.token=req.token;
 P mode=ptr(world+240),nav=ptr(mode+1104),car=req.car,controlled=ptr(pc+848);
 if((controlled==car||(controlled==hero&&ptr(hero+3400)==car))&&
 isa(car,L"HatredBaseVehicle")&&ptr(car+1392)==hero&&ptr(car+352)&&
 isa(mode,L"HatredGameMode")){
 if(!nav)out.result=4;
 else if(isa(nav,L"HatredVehicleNavigationSystem")&&
 get<unsigned>(base+0x1a2ee0)==0x245c8948&&get<unsigned>(base+0x359740)==0x83485340){
 out.result=3;
 if(get<unsigned char>(nav+841)==1&&get<int>(nav+944)>0){
 P root=ptr(car+352);
 Vec start{get<float>(root+288),get<float>(root+292),get<float>(root+296)};
 Array result;
 using Find=int(*)(P,const Vec&,const Vec&,Array&);
 out.result=((Find)(base+0x1a2ee0))(nav,start,req.goal,result);
 if(!out.result&&!decode(result,req.goal,out.path))out.result=2;
 if(result.data)((void(*)(void*))(base+0x359740))(result.data);
 }
 }
 }
 AcquireSRWLockExclusive(&lock);reply=move(out);ReleaseSRWLockExclusive(&lock);
}
float gap(Point p,Point a,Point b){
 float x=b.x-a.x,y=b.y-a.y;
 float t=clamp(((p.x-a.x)*x+(p.y-a.y)*y)/(x*x+y*y+.001f),0.f,1.f);
 return distance(p,{a.x+t*x,a.y+t*y});
}
struct Route {
 vector<Point> path;size_t index=0;Point origin{};
 void advance(Point pos,float reach=290.f){
 while(index+1<path.size()){
 Point a=path[index],b=path[index+1];
 float d=distance(pos,a);
 bool passed=(pos.x-a.x)*(b.x-a.x)+(pos.y-a.y)*(b.y-a.y)>0;
 if(d>reach&&!(passed&&gap(pos,a,b)<190&&d<850))break;
 index++;
 }
 }
 float bend(Point pos)const{
 if(index+1>=path.size())return 0;
 Point a=path[index],b=path[index+1];
 return fabs(remainderf(atan2f(b.y-a.y,b.x-a.x)-atan2f(a.y-pos.y,a.x-pos.x),6.2831853f));
 }
 bool off(Point pos)const{return gap(pos,index?path[index-1]:origin,path[index])>540;}
};
}
