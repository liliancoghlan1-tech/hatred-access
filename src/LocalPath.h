wstring cleanSign(wstring s){
 for(auto tag:{L"<br>",L"<BR>",L"<br/>",L"<br />"}){
 size_t i;while((i=s.find(tag))!=wstring::npos)s.replace(i,wcslen(tag),L". ");
 }
 return s;
}
struct Doorway{
 Point nearSide{},farSide{},center{};int phase=0;
 bool init(Point a,Point b,Point pos){
 float d=distance(a,b);if(!sane(a)||!sane(b)||d<5||d>800)return false;
 if(distance(b,pos)<distance(a,pos))swap(a,b);
 center={(a.x+b.x)/2,(a.y+b.y)/2};
 Point unit={(b.x-a.x)/d,(b.y-a.y)/d};
 nearSide={center.x-unit.x*95,center.y-unit.y*95};
 farSide={center.x+unit.x*145,center.y+unit.y*145};phase=1;return true;
 }
 bool init(P door,Point pos){
 P front=ptr(door+896),back=ptr(door+904);
 return front&&back&&init(point(front+288),point(back+288),pos);
 }
 float across(Point pos)const{
 return ((pos.x-center.x)*(farSide.x-center.x)+(pos.y-center.y)*(farSide.y-center.y))/145;
 }
 Point target(Point p){
 if(phase==1&&(distance(p,nearSide)<58||distance(p,center)<75))phase=2;
 return phase==1?nearSide:farSide;
 }
 bool passed(Point p)const{return phase==2&&across(p)>65&&distance(p,farSide)<115;}
};
// Learn blocked cells from actual displacement. Replan on an eight-way local grid.
struct LocalPath{
 Point origin{};vector<Point> blocked;vector<Point> path;size_t cursor=0;
 static constexpr int radius=24,width=49;
 Point cell(int i)const{return {origin.x+float(i%width-radius)*58,origin.y+float(i/width-radius)*58};}
 bool wall(Point p)const{for(auto b:blocked)if(distance(p,b)<45)return true;return false;}
 void remember(Point pos,Point toward,int tries){
 float len=distance(pos,toward);if(len<1)return;
 Point u{(toward.x-pos.x)/len,(toward.y-pos.y)/len};
 for(int i=-(tries>1);i<=int(tries>1);i++){
 Point p{pos.x+64*u.x-i*52*u.y,pos.y+64*u.y+i*52*u.x};
 if(!wall(p))blocked.push_back(p);
 }
 if(blocked.size()>48)blocked.erase(blocked.begin(),blocked.begin()+3);
 }
 bool plan(Point start,Point end){
 origin=start;path.clear();cursor=0;
 constexpr int total=width*width,first=total/2;
 int parent[total];float cost[total];fill_n(parent,total,-1);fill_n(cost,total,1e9f);
 using Entry=pair<float,int>;priority_queue<Entry,vector<Entry>,greater<Entry>> queue;
 queue.push({0.f,first});cost[first]=0;
 float len=distance(start,end);
 if(len>1100){end={start.x+1100*(end.x-start.x)/len,start.y+1100*(end.y-start.y)/len};}
 while(!queue.empty()){
 int i=queue.top().second;queue.pop();Point p=cell(i);
 if(distance(p,end)<44){
 for(int at=i;at!=first;at=parent[at])path.push_back(cell(at));
 reverse(path.begin(),path.end());path.push_back(end);return true;}
 for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
 int j=i+dx+width*dy;if(j<0||j>=total||i%width+dx<0||i%width+dx>=width||j==i)continue;
 Point v=cell(j);if(wall(v))continue;
 if(dx&&dy&&(wall(cell(i+dx))||wall(cell(i+width*dy))))continue;
 float extra=0;
 for(auto b:blocked)if(distance(v,b)<96){extra=55;break;}
 float g=cost[i]+distance(p,v)+extra;if(g>=cost[j])continue;
 cost[j]=g;parent[j]=i;queue.push({g+distance(v,end),j});
 }}
 return false;
 }
 Point next(Point p,Point goal){
 if(path.empty())return goal;
 while(cursor+1<path.size()&&distance(p,path[cursor])<46)cursor++;
 return path[cursor];
 }
};
