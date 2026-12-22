namespace plant {
// Final room. The mesh stops on the near side of a partition.
bool controlGoal(bool mission,int id,bool marker,Point goal){
 return mission?id==40:marker&&distance(goal,{-200,4500})<12;
}
struct Control{
 int index=-1,attempt=0;
 Point path[5]={{-165,3979},{-165,4120},{-165,4290},{-240,4290},{-240,4450}};
 bool retryFrom(Point p){
 if(index<1||index>2||attempt>=3)return false;
 ++attempt;
 if(attempt<=2){
 float x=attempt==1?-123.f:-193.f;
 path[1]={x,clamp(p.y,3980.f,4140.f)};path[2]={x,4290};
 index=1;
 }else{
 float y=3980.f;
 path[0]={-165,y};path[1]={-460,y};path[2]={-460,4290};
 index=p.x<-422?2:0;
 }
 return true;
 }
 Point target(Point p){
 if(index<0){
 index=0;
 if(p.x>-508&&p.x<-85&&p.y>3948&&p.y<4600){
 if(p.y>4385)index=4;
 else if(p.y>4240)index=3;
 else if(p.x<-427){index=2;path[2]={-460,4290};}
 else if(p.x<-220){index=1;path[1]={-460,3980};path[2]={-460,4290};}
 else index=p.y>=4110?2:1;
 }}
 if(index<4&&distance(p,path[index])<18)index++;
 return path[index];
 }
};
struct Room{
 Point marker,panel,center,outer,inner;
 Point lane(int i)const{
 // The two chambers use the same floor layout, translated in the level.
 static const Point offsets[]={{516,196},{370,196},{370,60},{210,-115},{160,-174},{0,-174},{0,0}};
 return {marker.x+offsets[i].x,marker.y+offsets[i].y};
 }
};
const Room rooms[]={
 {{500,4420},{1248,4479},{1230,4615},{1395,4680},{1070,4675}},
 {{-4000,2450},{-3276,2503},{-3272,2635},{-3110,2690},{-3435,2695}}
};
int match(Point p){
 for(int i=0;i<2;++i)if(distance(p,rooms[i].marker)<12)return i;
 return -1;
}
struct Info{
 Item arrow{},panel{},inner{},outer{};
 bool enabled()const{return valid(arrow)&&get<unsigned char>(arrow.actor+840);}
 bool ready()const{return valid(panel)&&valid(inner)&&valid(outer);}
 bool used()const{return get<unsigned char>(panel.actor+840)&1;}
 bool open(bool inside)const{return get<unsigned char>((inside?inner:outer).actor+1201)!=0;}
};
struct Map{
 Info info[2];ULONGLONG refresh=0;P world=0;
 void read(P w,ULONGLONG now){
 if(world==w&&now<refresh)return;
 world=w;refresh=now+3000;info[0]={};info[1]={};
 P list=ptr(w+264);int levels=get<int>(w+272);
 for(int i=0;list&&i<levels&&levels<=1024;i++){
 P level=ptr(list+8*i),actors=ptr(level+160);int count=get<int>(level+168);
 for(int j=0;actors&&j<count&&count<=250000;j++){
 P a=ptr(actors+j*8);if(!a||!ptr(a+352))continue;
 Point p=location(a);if(!sane(p))continue;
 for(int k=0;k<2;k++){
 auto& r=rooms[k];auto& u=info[k];
 if(fabs(p.y-r.marker.y)>300||fabs(p.x-r.marker.x)>930)continue;
 Item it{a,get<int>(a+12),Markers,L"",0};
 if(distance(p,r.marker)<12&&isa(a,L"HatredMiniMapLocator"))u.arrow=it;
 if(distance(p,r.panel)<12&&isa(a,L"HatredTriggerUsableWithText"))u.panel=it;
 if(distance(p,r.inner)<12&&kind(a)==L"bp_en_lv07_Doors_02_C")u.inner=it;
 if(distance(p,r.outer)<12&&kind(a)==L"bp_en_lv07_Doors_02_C")u.outer=it;
 }
 }}
 }
 int nearest(Point p)const{
 int best=-1;
 for(int i=0;i<2;i++)if(info[i].enabled()&&(best<0||distance(p,rooms[i].marker)<distance(p,rooms[best].marker)))best=i;
 return best;
 }
};
enum Step{Idle,Panel,Entry,Centre,Wait,Reenter,Lane,Back,ReturnCentre,ReturnWait,Leave,Done,Blocked};
int insideRoom(Point p){
 for(int i=0;i<2;i++){
 auto& r=rooms[i];
 if(p.x<r.inner.x-10&&p.x>=r.marker.x-300&&fabs(p.y-r.marker.y)<420)return i;
 }
 return -1;
}
struct Trip{
 int dest=-1,room=-1,lane=0;Step step=Idle;ULONGLONG since=0;bool retried=false;
 void set(Step s,ULONGLONG now){step=s;since=now;}
 void begin(int id,Point pos,ULONGLONG now){
 *this={};dest=room=id;
 for(int k=0;k<2;k++){
 auto& r=rooms[k];
 if(insideRoom(pos)==k){
 room=k;lane=0;
 for(int j=1;j<=6;j++)if(distance(pos,r.lane(j))<distance(pos,r.lane(lane)))lane=j;
 set(k==id?Lane:Back,now);return;
 }}
 set(Panel,now);
 }
 Point next(Point p,bool used,bool inside,bool outside,ULONGLONG now){
 auto& r=rooms[room];
 Point entry{r.outer.x+100,r.center.y},button{r.panel.x,r.panel.y-27};
 if(step==Panel&&used)set(Entry,now);
 if(step==Entry){
 bool inChamber=p.x>=r.inner.x-10&&p.x<r.outer.x&&fabs(p.y-r.center.y)<85;
 if(inside&&inChamber){lane=0;set(Lane,now);}
 else if(inChamber||distance(p,entry)<50)set(Centre,now);
 }
 if(step==Centre||step==ReturnCentre){
 if(distance(p,r.center)<32)set(step==Centre?Wait:ReturnWait,now);
 }
 if(step==Wait||step==ReturnWait){
 if(step==Wait&&inside){lane=0;set(Lane,now);}
 else if(step==ReturnWait&&outside)set(Leave,now);
 else if(step==Wait&&outside&&!retried&&now-since>3000){retried=true;set(Reenter,now);}
 else if(now-since>21000)set(Blocked,now);
 }
 if(step==Reenter&&distance(p,entry)<32)set(Centre,now);
 if(step==Leave&&distance(p,entry)<32){if(dest==2){set(Done,now);return p;}room=dest;retried=false;set(Panel,now);return {rooms[dest].panel.x,rooms[dest].panel.y-27};}
 if(step==Lane||step==Back){
 if(distance(p,r.lane(lane))<30){
 if(step==Back&&lane==0)set(ReturnCentre,now);
 else if(step==Lane&&lane==6)set(Done,now);
 else lane+=step==Lane?1:-1;
 }}
 switch(step){
 case Panel:return button;
 case Entry:case Reenter:case Leave:return entry;
 case Centre:case ReturnCentre:return r.center;
 case Lane:case Back:return r.lane(lane);
 default:return p;
 }
 }
};
}

