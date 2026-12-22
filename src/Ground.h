// Local road substitute on maps without a vehicle graph. Coordinates in centimetres.
namespace ground {
struct Grid{
 static constexpr int N=601,C=N/2,step=40,start=C*N+C;
 Point origin;
 vector<unsigned char> floor,space;
 Grid(Point p):origin(p),floor(N*N),space(N*N){}
 Point pointAt(int i)const{return {origin.x+(i%N-C)*step,origin.y+(i/N-C)*step};}
 void paint(const Mesh::Poly& a,float z){
 if(a.n<3||fabs(a.z-z)>110)return;
 int l=N,r=-1,t=N,b=-1;
 for(int k=0;k<a.n;k++){
 int x=C+int(round((a.v[k].x-origin.x)/step)),y=C+int(round((a.v[k].y-origin.y)/step));
 l=min(l,x);r=max(r,x);t=min(t,y);b=max(b,y);
 }
 for(int y=max(0,t);y<=min(N-1,b);y++)for(int x=max(0,l);x<=min(N-1,r);x++){
 int i=y*N+x;if(!floor[i]&&Mesh::gap(a,pointAt(i))<8)floor[i]=1;
 }
 }
 void collect(P world,float z){
 P nav=ptr(ptr(world+232)+40);
 Mesh m(isa(nav,L"RecastNavMesh")?ptr(ptr(nav+1416)+8):0);
 if(!m.valid())return;
 for(int i=0;i<m.count;i++){
 P t=m.tiles+176ULL*i,h=ptr(t+8);if(!h)continue;
 if(-origin.x<get<float>(h+84)-12100||-origin.x>get<float>(h+96)+12100||
 -origin.y<get<float>(h+92)-12100||-origin.y>get<float>(h+104)+12100)continue;
 int n=get<int>(h+24);if(n<1||n>65536)continue;
 for(int j=0;j<n;j++){Mesh::Poly a;if(m.polygon(m.id(t,i,j),a))paint(a,z);}
 }
 }
 bool line(int a,int b)const{
 int x=a%N,y=a/N,dx=b%N-x,dy=b/N-y;
 int n=2*max(abs(dx),abs(dy));
 for(int j=1;j<=n;j++){
 int k=(y+int(round(float(j*dy)/n)))*N+x+int(round(float(j*dx)/n));
 if(space[k]<3)return false;
 }
 return true;
 }
 vector<Point> plan(Point goal,float yaw){
 if(!sane(goal)||!isfinite(yaw))return {};
 space=floor;
 for(int pass=1;pass<=4;pass++){
 auto old=space;
 for(int i=N+1;i<N*N-N-1;i++)if(i%N&&i%N!=N-1&&old[i]>=pass){
 bool ok=true;
 for(int d:{-N-1,-N,-N+1,-1,1,N-1,N,N+1})if(old[i+d]<pass){ok=false;break;}
 if(ok)space[i]++;
 }}
 if(space[start]<3)return {};
 vector<float> cost(N*N,1e9f);vector<int> parent(N*N,-1);
 priority_queue<pair<float,int>> todo;cost[start]=0;todo.push({0.f,start});
 int best=start;float gap=distance(origin,goal);
 while(!todo.empty()){
 auto [neg,i]=todo.top();todo.pop();if(-neg>cost[i])continue;
 float g=distance(pointAt(i),goal);
 if(g<gap){gap=g;best=i;}
 if(g<200)break;
 for(int d:{-N-1,-N,-N+1,-1,1,N-1,N,N+1}){
 int k=i+d;if(space[k]<3)continue;
 bool diag=abs(d)!=1&&abs(d)!=N;
 if(diag&&(space[i+(d>0?N:-N)]<3||space[k-(d>0?N:-N)]<3))continue;
 Point p=pointAt(k);
 if(i==start&&fabs(remainderf(angle({p.x-origin.x,p.y-origin.y},yaw),6.2831853f))>1.7f)continue;
 float c=cost[i]+(diag?1.414f:1.f)*(space[k]==3?3.f:space[k]==4?1.4f:1.f);
 if(c<cost[k]){cost[k]=c;parent[k]=i;todo.push({-c,k});}
 }
 }
 if(distance(origin,goal)-gap<550)return {};
 vector<int> path;for(int i=best;i>=0;i=parent[i])path.push_back(i);
 reverse(path.begin(),path.end());vector<Point> out;
 for(size_t i=0;i+1<path.size();){
 size_t j=min(i+20,path.size()-1);
 while(j>i+1&&!line(path[i],path[j]))--j;
 out.push_back(pointAt(path[j]));i=j;
 }
 return out;
 }
};
}

