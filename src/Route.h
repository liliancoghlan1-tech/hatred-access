// Recast coordinates are (-X,Z,-Y). Only follow ordinary walkable polygons.
struct Mesh {
 using Id=unsigned long long;
 struct Poly { P t=0,h=0,p=0; Point v[6]{},mid{}; int n=0;float z=0; };
 P tiles;int count,tb,pb;
 Mesh(P m):tiles(ptr(m+144)),count(get<int>(m+48)),tb(get<int>(m+156)),pb(get<int>(m+160)){}
 bool valid()const{return tiles&&count>0&&count<=524288&&tb>=0&&tb<=32&&pb>0&&pb<=32&&tb+pb<64;}
 Id id(P t,int i,int j)const{return (Id(get<unsigned>(t))<<(tb+pb))|(Id(i)<<pb)|j;}
 bool polygon(Id key,Poly& a)const{
 auto i=(key>>pb)&((1ULL<<tb)-1),j=key&((1ULL<<pb)-1);
 if(i>=count)return false;
 P t=tiles+176*i,h=ptr(t+8),p=ptr(t+16),v=ptr(t+24);
 if(!h||!p||!v||id(t,int(i),int(j))!=key||j>=get<unsigned>(h+24))return false;
 p+=32*j;int n=get<unsigned char>(p+30);
 if(n<3||n>6||get<unsigned char>(p+31)>=64||!get<unsigned short>(p+28))return false;
 a={};a.t=t;a.h=h;a.p=p;a.n=n;
 for(int k=0;k<n;k++){
 unsigned vi=get<unsigned short>(p+4+2*k);if(vi>=get<unsigned>(h+28))return false;
 P xyz=v+12*vi;Point q={-get<float>(xyz),-get<float>(xyz+8)};
 if(!sane(q))return false;
 a.v[k]=q;a.mid.x+=q.x/n;a.mid.y+=q.y/n;a.z+=get<float>(xyz+4)/n;
 }
 return ptr(t+8)==h&&fabs(a.z)<1e7;
 }
 static float gap(const Poly& a,Point q,Point* closest=nullptr){
 bool plus=false,minus=false;float d=1e9f;
 for(int i=0;i<a.n;i++){
 Point u=a.v[i],v=a.v[(i+1)%a.n];
 float x=v.x-u.x,y=v.y-u.y,dx=q.x-u.x,dy=q.y-u.y,c=x*dy-y*dx;
 plus|=c>0;minus|=c<0;
 float f=(dx*x+dy*y)/(x*x+y*y+.00001f);f=f<0?0:f>1?1:f;
 float g=hypotf(dx-f*x,dy-f*y);if(g<d){d=g;if(closest)*closest={u.x+f*x,u.y+f*y};}
 }
 if(closest&&!(plus&&minus))*closest=q;
 return plus&&minus?d:0;
 }
 Id nearest(Point q,float z,float radius)const{
 float best=1e9f;Id chosen=0;
 for(int i=0;i<count;i++){
 P t=tiles+176ULL*i,h=ptr(t+8);if(!h)continue;
 if(-q.x<get<float>(h+84)-radius||-q.x>get<float>(h+96)+radius||
 -q.y<get<float>(h+92)-radius||-q.y>get<float>(h+104)+radius)continue;
 int n=get<int>(h+24);if(n>65536)continue;
 for(int j=0;j<n;j++){
 Poly a;auto k=id(t,i,j);if(!polygon(k,a))continue;
 float g=gap(a,q),dz=fabs(a.z-z);
 if(g>radius||dz>400)continue;
 float score=g+dz*.85f;
 if(score<best){best=score;chosen=k;}
 }}
 return chosen;
 }
 struct Step{float cost=1e20f;Id from=0;Point gate{};bool done=false;};
 vector<Point> route(Point start,float z,Point end,float ez,const vector<Point>* blocked=nullptr,bool* partial=nullptr,int* explored=nullptr)const{
 if(partial)*partial=false;if(explored)*explored=0;
 if(!valid())return {};
 Id s=nearest(start,z,160),goal=nearest(end,ez,550);
 Poly target;if(!s||!isfinite(ez))return {};
 if(!goal||!polygon(goal,target)){if(!partial)return {};goal=0;target.mid=end;}
 Id best=0;float bestGap=1e20f;Point endpoint{};
 using Entry=pair<float,Id>;
 priority_queue<Entry,vector<Entry>,greater<Entry>> open;
 unordered_map<Id,Step> steps;
 steps[s].cost=0;open.push({0.f,s});
 while(!open.empty()&&steps.size()<45000){
 auto k=open.top().second;open.pop();
 auto& here=steps[k];if(here.done)continue;here.done=true;
 Poly a;if(!polygon(k,a))continue;
 if(explored)(*explored)++;
 Point projected{};float offset=gap(a,end,&projected);
 float score=offset+.85f*fabs(a.z-ez);
 if(score<bestGap||k==goal){
 bestGap=score;best=k;endpoint=projected;
 float inset=distance(projected,a.mid);
 if(offset>2&&inset>1){
 float f=(std::min)(1.f,12.f/inset);
 endpoint={projected.x+f*(a.mid.x-projected.x),projected.y+f*(a.mid.y-projected.y)};
 }
 }
 if(k==goal)break;
 unsigned link=get<unsigned>(a.p),limit=get<unsigned>(a.h+32);
 P links=ptr(a.t+32);
 for(int j=0;j<64&&links&&link<limit&&link<1000000;j++){
 P l=links+16ULL*link;link=get<unsigned>(l+8);
 Id other=ptr(l);int edge=get<unsigned char>(l+12);Poly b;
 if(!other||edge>=a.n||!polygon(other,b))continue;
 float cost=here.cost+distance(a.mid,b.mid);auto& next=steps[other];
 if(next.done)continue;
 Point u=a.v[edge],v=a.v[(edge+1)%a.n];float f=.5f;
 if(get<unsigned char>(l+13)!=255&&get<unsigned char>(l+15)>get<unsigned char>(l+14))
 f=(get<unsigned char>(l+14)+get<unsigned char>(l+15))/510.f;
 Point gate{u.x+f*(v.x-u.x),u.y+f*(v.y-u.y)};
 if(blocked)for(auto obstacle:*blocked)if(distance(obstacle,gate)<155){cost+=1400;break;}
 if(cost>=next.cost)continue;
 next={cost,k,gate,false};
 open.push({cost+distance(b.mid,target.mid),other});
 }
 }
 if(!best||(!partial&&best!=goal))return {};
 if(partial)*partial=best!=goal||distance(endpoint,end)>75;
 vector<Point> path{endpoint};
 for(Id k=best;k!=s;k=steps.at(k).from)path.push_back(steps.at(k).gate);
 reverse(path.begin(),path.end());return path;
 }
};
struct Guide {
 bool partial=false;float destHeight=0;
 vector<Point> path;Point dest{};ULONGLONG refresh=0;size_t cursor=0;
 wstring guide(P world,Point pos,float z,Point end,float ez,float yaw,ULONGLONG now,wofstream& log,const vector<Point>* blocked=nullptr){
 if(now>=refresh||distance(dest,end)>75||fabs(destHeight-ez)>55){
 P nav=ptr(ptr(world+232)+40);
 Mesh m(isa(nav,L"RecastNavMesh")?ptr(ptr(nav+1416)+8):0);
 int explored=0;
 path=m.route(pos,z,end,ez,blocked,&partial,&explored);cursor=0;dest=end;destHeight=ez;refresh=now+(partial?6000:3500);
 log<<L"Route "<<kind(nav)<<L" tiles "<<m.count<<L" steps "<<path.size()<<L" explored "<<explored<<L" partial "<<partial<<L" from "<<pos.x<<L" "<<pos.y<<L" "<<z<<L" goal "<<end.x<<L" "<<end.y<<L" "<<ez<<L" gap "<<(path.empty()?-1:distance(path.back(),end))<<endl;
 }
 if(path.empty())return L"No route. Direct bearing only. "+bearing(pos,end,yaw);
 while(cursor+1<path.size()&&distance(pos,path[cursor])<18)cursor++;
 auto p=path[cursor];
 if(partial&&cursor+1==path.size()&&distance(pos,p)<35)return L"End of mapped route. Marker "+bearing(pos,end,yaw);
 if(cursor+1<path.size()&&distance(pos,p)<85){
 auto turn=bearing({0,0},{(p.x-pos.x)*6,(p.y-pos.y)*6},yaw);
 return L"Turn close by. "+turn.substr(0,turn.find(L","));
 }
 return (cursor+1<path.size()?L"Next turn. ":L"Destination. ")+bearing(pos,p,yaw);
 }
};

