namespace scan {
#include "LocalPath.h"
enum Category{Doors,Use,Pickups,Equipment,People,Civilians,Markers,Vehicles,Signs,Boards,Count};
const wchar_t* categories[]={L"Doors and possible exits",L"Interactions",L"Pickups",L"Weapons",L"Possible enemies",L"Civilians",L"Map markers",L"Vehicles",L"Signs",L"Tutorial targets"};
int wrap(int i,int n){return (i%n+n)%n;}
struct Item {P actor;int index;Category cat;wstring label;float d;};
bool valid(const Item& a){
 return a.actor&&a.index>0&&a.index<get<int>(objects+4096)&&at(objects,a.index)==a.actor&&get<int>(a.actor+12)==a.index&&ptr(a.actor+352);
}
Point location(P actor){return point(ptr(actor+352)+288);}
#include "Plant.h"
bool classify(P o,Category& cat,wstring& label){
 if(assist::tutorial::board(o)&&assist::tutorial::active(o)){cat=Boards;label=L"Tutorial target";return true;}
 if(isa(o,L"HatredDoor")){cat=Doors;auto state=get<unsigned char>(o+848);
 label=state==5?L"Doorway":state==3||get<unsigned char>(o+940)?L"Open door":get<unsigned char>(o+912)?L"Automatic door":L"Closed door";return true;}
 if(isa(o,L"HatredTriggerUsableWithText")){cat=Use;label=L"Interaction";
 for(int i=0;i<2;i++)if(distance(location(o),plant::rooms[i].panel)<12){
 label=L"Reactor "+to_wstring(i+1)+L" switch"+((get<unsigned char>(o+840)&1)?L", already used":L"");}
 return true;}
 if(isa(o,L"HatredWeapon")){
 if(ptr(o+136)||ptr(ptr(o+352)+200))return false;
 cat=Equipment;label=textValue(ptr(o+1072));if(label.empty())label=L"Weapon pickup";return true;
 }
 if(isa(o,L"HatredBasePickup")){
 cat=Pickups;label=textValue(ptr(o+1144));if(label.empty())label=L"Pickup";return true;
 }
 if(isa(o,L"HatredAICharacter")){
 if(get<float>(o+1412)<=0||!ptr(o+896))return false;
 bool civilian=isa(ptr(o+896),L"HatredAICivilianController");
 cat=civilian?Civilians:People;label=civilian?L"Civilian":L"Possible enemy";return true;
 }
 if(isa(o,L"HatredMiniMapLocator")&&get<unsigned char>(o+840)){cat=Markers;int id=plant::match(location(o));
 label=id<0?army::labelFor(name(ptr(o+864)),location(o)):L"Reactor "+to_wstring(id+1);return true;}
 if(isa(o,L"HatredBaseVehicle")){cat=Vehicles;label=traffic::available(o)?L"Available vehicle":L"Unavailable vehicle";return true;}
 if(isa(o,L"WheeledVehicle")||isa(o,L"HatredVehicle")){cat=Vehicles;label=L"Vehicle";return true;}
 if(isa(o,L"TextRenderActor")){
 cat=Signs;label=cleanSign(textValue(ptr(ptr(o+840)+1304)));return !label.empty();
 }
 return false;
}
int direction(Point from,Point to,float yaw){
 float a=angle({to.x-from.x,to.y-from.y},yaw);
 if(!isfinite(a))return 0;
 int oct=wrap((int)round(a*4/3.14159265),8);
 static const int masks[]={1,3,2,6,4,12,8,9};
 return masks[oct];
}
struct Walk {
 HWND window=nullptr;int keys=0;
 void set(int mask){
 if(!keys)window=GetForegroundWindow();
 DWORD pid=0;GetWindowThreadProcessId(window,&pid);
 if(pid!=GetCurrentProcessId()){keys=0;return;}
 if(window!=GetForegroundWindow())mask=0;
 for(int i=0;i<4;i++)if((mask^keys)&(1<<i)){
 UINT vk="WDSA"[i];bool down=(mask&(1<<i))!=0;
 LPARAM flags=1|(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC)<<16);
 PostMessageW(window,down?WM_KEYDOWN:WM_KEYUP,vk,flags|(down?0:0xc0000000));
 }
 keys=mask;
 }
};
struct Objective {
 P quest=0;int id=0;Point goal{};float height=0;bool available=false;
};
wstring elevation(float dz){
 if(!isfinite(dz)||fabs(dz)<75||fabs(dz)>100000)return {};
 int metres=int(round(fabs(dz)/100));
 return L". "+to_wstring(metres)+(metres==1?L" metre":L" metres")+(dz>0?L" above you":L" below you");
}
wstring arrival(bool mission,bool marker,const wstring& label){
 if(mission)return L"At mission marker. Mission still active";
 if(marker)return L"At map marker";
 return L"Reached "+label;
}
struct ArmyMarkers {
 P world=0;ULONGLONG refresh=0;vector<Item> items;
 army::Choice read(P w,ULONGLONG now,bool force){
 if(force||world!=w||now>=refresh){
 world=w;refresh=now+2500;items.clear();
 int levels=get<int>(w+272);P list=ptr(w+264);
 for(int i=0;list&&i<levels&&levels<=1024;i++){
 P level=ptr(list+8*i),actors=ptr(level+160);int count=get<int>(level+168);
 for(int j=0;actors&&j<count&&count<=250000;j++){
 P a=ptr(actors+j*8);if(!a||!ptr(a+352)||!isa(a,L"HatredMiniMapLocator"))continue;
 items.push_back({a,get<int>(a+12),Markers,L"",0});
 }}
 }
 army::Choice choice;
 for(auto& a:items)if(valid(a))choice.consider(location(a.actor),get<float>(ptr(a.actor+352)+296),get<unsigned char>(a.actor+840)!=0,name(ptr(a.actor+864)));
 return choice;
 }
};
struct Scanner {
 plant::Map plantMap;plant::Trip trip;plant::Control control;
 ULONGLONG progressAt=0,escapeUntil=0;Point progressPos{},escapePoint{};
 bool circling(Point p,ULONGLONG now){
 if(!progressAt||distance(p,progressPos)>195){progressAt=now;progressPos=p;attempts=0;}
 return now-progressAt>=3400;
 }
 bool cover=false,mission=false;Objective destination;
 void toCover(shelter::Spot spot,bool walkNow,ULONGLONG now){
 stop();cover=guiding=true;autoWalk=walkNow;started=now;speakAt=0;
 destination={0,0,spot.p,spot.z,true};
 }
 wstring objective(Objective o,bool toggle,ULONGLONG now){
 if(mission){
 if(toggle||!o.available||o.quest!=destination.quest||o.id!=destination.id){
 stop();return toggle?L"Objective walk stopped":L"Objective changed or unavailable. Stopped";
 }
 if(distance(o.goal,destination.goal)>100){route={};local={};fallback=false;retry=escapeUntil=progressAt=0;attempts=0;}
 destination=o;
 }else if(toggle){
 stop();
 if(!o.available)return L"No active objective marker";
 destination=o;mission=guiding=autoWalk=true;started=now;speakAt=0;
 if(o.id==33)return L"Walking to the C4 objective";
 if(o.id==35)return L"Walking to the base exit";
 return o.id==22?L"Walking to station exit":L"Walking to objective";
 }
 return {};
 }
 vector<Item> items;int category=Doors,index=-1,held=0;
 Doorway door;LocalPath local;bool fallback=false;int attempts=0;ULONGLONG retry=0;Point checkpoint{};int phase=0;
 vector<Item> signs;P announced=0;ULONGLONG signCheck=0;
 Guide route;Walk walk;bool guiding=false,autoWalk=false;Movement stalled;
 ULONGLONG speakAt=0,started=0,refreshed=0;wstring previous;
 void stop(){control={};trip={};cover=false;progressAt=escapeUntil=0;mission=false;walk.set(0);door={};local={};fallback=false;attempts=phase=0;retry=0;autoWalk=guiding=false;route={};stalled={};previous.clear();}
 void reset(){stop();signs.clear();announced=0;signCheck=0;items.clear();index=-1;refreshed=0;}
 void collect(P world,P player,Point pos,wofstream& log,P car=0){
 items.clear();signs.clear();index=-1;
 int levels=get<int>(world+272);P list=ptr(world+264);
 if(levels<=0||levels>1024||!list)return;
 int counts[Count]={};unordered_map<P,int> types;
 for(int i=0;i<levels;i++){
 P level=ptr(list+8*i);if(!level)continue;
 P actors=ptr(level+160);int n=get<int>(level+168);
 if(!actors||n<1||n>250000)continue;
 for(int j=0;j<n;j++){
 P o=ptr(actors+8*j);if(!o||o==player||(car&&(o==car||ptr(o+200)==car))||!ptr(o+352))continue;
 P cls=ptr(o+16);if(!cls||types[cls]<0)continue;
 Point p=location(o);if(!sane(p))continue;
 Category c;wstring text;
 if(!classify(o,c,text)){
 if(!types[cls]&&kind(o)!=L"StaticMeshActor"&&!isa(o,L"HatredBaseCharacter")&&!isa(o,L"HatredWeapon")&&!isa(o,L"HatredMiniMapLocator")&&!isa(o,L"TextRenderActor"))types[cls]=-1;
 continue;}
 types[cls]=1;Item a{o,get<int>(o+12),c,text,distance(p,pos)};
 if(!valid(a))continue;counts[c]++;if(c==Signs)signs.push_back(a);if(c==category)items.push_back(a);
 }}
 stable_sort(items.begin(),items.end(),[](auto& a,auto& b){return a.d<b.d;});
 log<<L"Scanner "<<levels<<L" levels";for(int i:counts)log<<L" "<<i;log<<endl;
 refreshed=GetTickCount64();
 }
 wstring vehicle(P world,P player,Point pos,float yaw,wofstream& log){
 stop();category=Vehicles;collect(world,player,pos,log);
 for(int i=0;i<int(items.size());i++){
 auto& a=items[i];if(!valid(a)||!isa(a.actor,L"HatredBaseVehicle"))continue;
 log<<L"Vehicle "<<kind(a.actor)<<L" channel "<<int(get<unsigned char>(ptr(a.actor+352)+919))<<L" available "<<traffic::available(a.actor)<<endl;
 if(!traffic::available(a.actor))continue;
 index=i;return L"Available vehicle. "+bearing(pos,location(a.actor),yaw)+L". Home to approach";
 }
 return L"No available vehicle found";
 }
 wstring nearby(P world,P player,Point pos,ULONGLONG now,bool repeat,wofstream& log){
 if(now<signCheck&&!repeat)return {};
 signCheck=now+350;
 if(!refreshed)collect(world,player,pos,log);
 float best=repeat?550.f:185.f;const Item* found=nullptr;
 for(auto& a:signs)if(valid(a)){
 float d=distance(pos,location(a.actor));
 if(d<best){best=d;found=&a;}
 }
 if(!found){announced=0;return {};}
 if(!repeat&&found->actor==announced)return {};
 announced=found->actor;return found->label;
 }
 bool drivePress=false,browsePress=false;
 Objective driveGoal(P car){
 if(index<0||index>=int(items.size()))return {};
 const auto& a=items[index];
 if(!valid(a)||a.actor==car||ptr(a.actor+200)==car)return {};
 if((a.cat==People||a.cat==Civilians)&&!assist::alive(a.actor))return {};
 if(a.cat==Markers&&!get<unsigned char>(a.actor+840))return {};
 if(a.cat==Boards&&!assist::tutorial::active(a.actor))return {};
 Point p=location(a.actor);float z=get<float>(ptr(a.actor+352)+296);
 return {a.actor,a.index,p,z,sane(p)&&isfinite(z)};
 }
 void startGuide(bool shift,bool seated,ULONGLONG now){
 guiding=true;autoWalk=!shift&&!seated;started=now;speakAt=0;
 }
 wstring tick(P world,P pawn,Point pos,float z,float yaw,ULONGLONG now,wofstream& log,P car=0,pad::Commands controller={}){
 int keys=(GetAsyncKeyState(VK_PRIOR)<0?1:0)|(GetAsyncKeyState(VK_NEXT)<0?2:0)|(GetAsyncKeyState(VK_HOME)<0?4:0);
 int press=keys&~held;held=keys;bool shift=GetAsyncKeyState(VK_SHIFT)<0;
 if(GetAsyncKeyState(VK_CONTROL)<0||GetAsyncKeyState(VK_MENU)<0)press=0;
 int padPress=((controller.normal|controller.alternate)>>pad::scannerShift)&7;
 if(!press&&padPress){press=padPress;shift=((controller.alternate>>pad::scannerShift)&padPress)!=0;}
 drivePress=car&&(press&4)&&!(press&3)&&!shift;
 browsePress=car&&((press&3)||((press&4)&&shift));
 if(drivePress){stop();return {};}
 if(press&3){
 stop();int step=press&2?1:-1;
 if(shift){category=wrap(category+step,Count);collect(world,pawn,pos,log,car);
 return wstring(categories[category])+L", "+to_wstring(items.size());}
 if(items.empty()||now-refreshed>20000)collect(world,pawn,pos,log,car);
 if(items.empty())return wstring(categories[category])+L", none";
 for(size_t tries=0;tries<items.size();tries++){
 index=index<0?(step>0?0:int(items.size())-1):wrap(index+step,int(items.size()));
 auto& a=items[index];if(!valid(a)||(a.cat==Boards&&!assist::tutorial::active(a.actor)))continue;
 float dz=get<float>(ptr(a.actor+352)+296)-(car||a.cat==Doors?z:get<float>(ptr(pawn+352)+296));
 if(a.cat==People||a.cat==Civilians)log<<L"Scanner height difference "<<dz<<L" distance "<<distance(pos,location(a.actor))<<endl;
 return a.label+L", "+to_wstring(index+1)+L" of "+to_wstring(items.size())+L". "+bearing(pos,location(a.actor),yaw)+elevation(dz);
 }
 return L"No objects remaining";
 }
 if(press&4){
 if(guiding){stop();return L"Stopped";}
 if(index<0||index>=int(items.size()))return L"Choose an object with Page Down";
 startGuide(shift,car!=0,now);
 }
 if(!guiding)return {};
 if(car){
 if(GetAsyncKeyState(VK_ESCAPE)<0||index<0||index>=int(items.size())||!valid(items[index])){
 stop();return L"Vehicle guidance stopped";}
 auto& a=items[index];Point p=location(a.actor);
 if(!sane(p)||((a.cat==People||a.cat==Civilians)&&!assist::alive(a.actor))){
 stop();return L"Object unavailable";}
 if(now<speakAt)return {};
 speakAt=now+2400;
 return a.label+L". "+bearing(pos,p,yaw);
 }
 if(GetAsyncKeyState(VK_ESCAPE)<0||pad::moving()||GetAsyncKeyState('W')<0||GetAsyncKeyState('A')<0||GetAsyncKeyState('S')<0||GetAsyncKeyState('D')<0){
 if(autoWalk||GetAsyncKeyState(VK_ESCAPE)<0){stop();return L"Stopped";}
 }
 Item marker{0,0,Markers,L"objective",0};
 auto& item=(mission||cover)?marker:items[index];
 if((!mission&&!cover&&!valid(item))||get<float>(pawn+1412)<=0||now-started>90000){stop();return L"Guidance stopped";}
 Point goal=(mission||cover)?destination.goal:location(item.actor);float ez=(mission||cover)?destination.height:get<float>(ptr(item.actor+352)+296);
 bool stationWalk=mission&&destination.id==22;
 int reactor=(mission&&destination.id==39)||(!mission&&!cover&&item.cat==Markers)?plant::match(goal):-1;
 bool finalRoom=autoWalk&&plant::controlGoal(mission,destination.id,!cover&&item.cat==Markers,goal);
 if(finalRoom&&(trip.dest==2||plant::insideRoom(pos)>=0))reactor=2;
 if(reactor>=0&&autoWalk){
 plantMap.read(world,now);
 if(reactor<2&&!plantMap.info[reactor].enabled()){stop();return L"Reactor marker changed. Check objective";}
 if(trip.dest<0)trip.begin(reactor,pos,now);
 if(trip.dest!=reactor){stop();return L"Reactor objective changed. Shift N to continue";}
 auto& info=plantMap.info[trip.room];
 if(!info.ready()){stop();return L"Chamber controls unavailable";}
 auto old=trip.step;int lane=trip.lane;
 goal=trip.next(pos,info.used(),info.open(true),info.open(false),now);ez=2;
 using namespace plant;
 auto s=trip.step;
 if(s!=old||lane!=trip.lane||(!retry&&s!=Wait&&s!=ReturnWait)){
 log<<now<<L" Chamber "<<trip.room<<L" step "<<int(s)<<L" lane "<<trip.lane<<L" goal "<<goal.x<<L" "<<goal.y<<endl;
 if(s!=old||lane!=trip.lane){walk.set(0);local={};route={};fallback=false;attempts=retry=escapeUntil=progressAt=0;}
 }
 if(s==Done&&reactor==2){
 trip={};walk.set(0);route={};local={};fallback=false;started=now;
 return L"Chamber cleared. Continuing to control room";
 }
 if(s==Blocked||s==Done){stop();return s==Done?L"At reactor marker. Check objective":L"Chamber door still closed";}
 if(s==Wait||s==ReturnWait){walk.set(0);return old==s?L"":L"Waiting for chamber door";}
 if(s==Panel&&distance(pos,goal)<34){stop();return L"At reactor switch. Press Use, then Shift N";}
 if(s!=Panel&&s!=Entry){
 if(!retry||distance(pos,checkpoint)>9){checkpoint=pos;retry=now+1800;}
 if(now>=retry){stop();return L"Chamber route blocked. Stopped";}
 walk.set(direction(pos,goal,yaw));
 if(s==Reenter&&s!=old)return L"Re-entering chamber";
 if(s==Lane&&s!=old)return L"Chamber open";
 if(s==Back&&lane==6&&now>=speakAt){speakAt=now+3000;return L"Returning to chamber";}
 return {};
 }
 }

 if(finalRoom){
 int before=control.index;goal=control.target(pos);ez=2;
 if(before!=control.index){
 walk.set(0);local={};route={};fallback=false;attempts=retry=escapeUntil=progressAt=0;
 log<<now<<L" Control room step "<<control.index<<L" at "<<pos.x<<L" "<<pos.y<<endl;
 }
 if(control.index>0||control.attempt>0){
 if(control.index==4&&distance(pos,goal)<18){stop();return L"At control room doorway";}
 if(!retry||distance(pos,checkpoint)>8){checkpoint=pos;retry=now+1700;}
 if(now>=retry){
 walk.set(0);
 log<<now<<L" Control room stalled at "<<pos.x<<L" "<<pos.y<<L" toward "<<goal.x<<L" "<<goal.y<<L" attempt "<<control.attempt<<endl;
 if(control.retryFrom(pos)){retry=0;return L"Trying another passage";}
 stop();return L"Control room path blocked. Movement stopped";}
 walk.set(direction(pos,goal,yaw));
 if(before!=control.index)return control.index==4?L"Entering control room":L"Control room approach. "+bearing(pos,goal,yaw);
 return {};
 }}
 int room=mission&&destination.id==33?army::approach(pos,goal,ez):0;
 if(room&&room!=phase){
 phase=room;route={};fallback=room==2;local={};retry=escapeUntil=progressAt=0;attempts=0;
 log<<now<<L" Armoury approach "<<room<<L" at "<<pos.x<<L" "<<pos.y<<endl;
 }
 if(room==2){
 if(distance(pos,goal)<24){stop();return L"Inside armoury. Check objective";}
 if(!retry||distance(pos,checkpoint)>10){checkpoint=pos;retry=now+1200;}
 if(now>=retry){stop();return L"Armoury doorway blocked. Check interaction prompt";}
 if(autoWalk)walk.set(direction(pos,goal,yaw));
 if(now>=speakAt){speakAt=now+2000;return L"Entering armoury. "+bearing(pos,goal,yaw);}
 return {};
 }
 if(room==1&&distance(pos,goal)<48){goal={-1208,-955};fallback=true;local.path.clear();}
 
 if(!sane(goal)||!isfinite(yaw)){stop();return L"Location unavailable";}
 if(item.cat==Vehicles&&isa(item.actor,L"HatredBaseVehicle")){
 if(!traffic::available(item.actor)){stop();return L"Vehicle unavailable";}
 if(ptr(pawn+4344)==item.actor){stop();return L"Vehicle in reach. Use to enter";}
 }
 if(item.cat==Doors){
 if(!door.phase&&door.init(item.actor,pos))log<<L"Door sensors: "<<door.nearSide.x<<L" "<<door.nearSide.y<<L" through "<<door.farSide.x<<L" "<<door.farSide.y<<endl;
 if(door.phase){
 goal=door.target(pos);
 if(door.passed(pos)){stop();return L"Through doorway";}
 if(door.phase!=phase){phase=door.phase;local={};route={};stalled={};retry=0;fallback=phase==2;}
 }
 }
 if(item.cat==Vehicles&&distance(pos,goal)<125&&fabs(ez-z)<210){stop();return L"Beside vehicle. Wait for the enter prompt";}
 bool person=item.cat==People||item.cat==Civilians;
 if(cover&&distance(pos,goal)<23&&fabs(ez-z)<65){stop();return L"Reached cover point";}
 if(!finalRoom&&reactor<0&&!room&&!cover&&!door.phase&&distance(pos,goal)<(stationWalk?18:(mission||item.cat==Markers?48:90))&&fabs(ez-(person?get<float>(ptr(pawn+352)+296):z))<85){
 auto message=arrival(mission,item.cat==Markers,item.label);stop();return message;
 }
 if(autoWalk&&escapeUntil>now&&distance(pos,escapePoint)>38){
 walk.set(direction(pos,escapePoint,yaw));return {};
 }
 if(escapeUntil){escapeUntil=0;retry=0;route.refresh=0;fallback=false;local.path.clear();}
 if(fallback&&!local.path.empty()&&distance(pos,local.path.back())<65&&door.phase!=2){
 fallback=false;route.refresh=0;local.path.clear();retry=0;
 }
 wstring msg;
 if(!fallback){
 msg=route.guide(world,pos,z,goal,ez,yaw,now,log,&local.blocked);
 if(cover&&(route.path.empty()||route.partial)){stop();return L"Cover route lost";}
 if(route.path.empty()&&autoWalk&&distance(pos,goal)>180){stop();return L"No walkable route. Stopped";}
 if(route.path.empty()){fallback=true;log<<L"Local routing from "<<pos.x<<L" "<<pos.y<<L" to "<<goal.x<<L" "<<goal.y<<endl;}
 }
 if(!fallback&&route.partial&&route.cursor+1==route.path.size()&&distance(pos,route.path.back())<35){
 auto report=L"End of mapped route. Marker "+bearing(pos,goal,yaw);stop();return report;
 }
 Point next=fallback?local.next(pos,goal):route.path[route.cursor];
 if(fallback){
 msg=(door.phase==2?L"Through doorway. ":L"Local route. ")+bearing(pos,next,yaw);
 if(local.cursor+1==local.path.size()&&distance(pos,next)<40&&distance(pos,goal)>90){local.path.clear();next=goal;}
 }
 if(autoWalk){
 if(!retry||distance(pos,checkpoint)>(stationWalk?12:24)){checkpoint=pos;retry=now+(stationWalk?420:670);}
 if(circling(pos,now)||now>=retry){
 walk.set(0);
 log<<L"Walk stalled "<<pos.x<<L" "<<pos.y<<L" phase "<<phase<<L" attempt "<<attempts<<endl;
 if(phase==2&&get<unsigned char>(item.actor+848)==0&&!get<unsigned char>(item.actor+912)){
 stop();return L"Closed door. Manual interaction required.";}
 
 if(cover&&attempts>=2){stop();return L"Cover blocked. Stopped";}
 if(++attempts>9){stop();return L"Blocked. Stopped.";}
 float len=distance(pos,next);
 if(len<1){stop();return L"End of route";}
 local.remember(pos,next,attempts);progressAt=now;retry=0;
 if(stationWalk&&attempts%3==1&&!route.path.empty()){
 // Penalise the obstructed passage and request a different connected route first.
 for(size_t k=route.cursor;k<route.path.size()&&k<route.cursor+4;k++)
 if(distance(pos,route.path[k])<140&&!local.wall(route.path[k]))local.blocked.push_back(route.path[k]);
 route.refresh=0;fallback=false;local.path.clear();
 log<<L"Station exit replan at "<<pos.x<<L" "<<pos.y<<endl;
 return L"Rerouting to exit";
 }
 Point join=goal;
 if(!route.path.empty()){
 size_t k=route.cursor;
 while(k+1<route.path.size()&&distance(pos,route.path[k])<65)k++;
 join=route.path[k];
 }
 bool planned=local.plan(pos,join);
 if(!planned||attempts%3==0){
 float x=(next.x-pos.x)/len,y=(next.y-pos.y)/len;
 float side=attempts%2?115.f:-115.f;
 escapePoint={pos.x-95*x-side*y,pos.y-95*y+side*x};
 escapeUntil=now+430;walk.set(direction(pos,escapePoint,yaw));
 log<<L"Backing away, blocked points "<<local.blocked.size()<<endl;
 return L"Backing up";
 }
 log<<L"Detour to "<<join.x<<L" "<<join.y<<L" steps "<<local.path.size()<<endl;
 fallback=true;return L"Trying another way";
 }
 if(!fallback&&distance(pos,next)<18&&route.cursor+1==route.path.size()){
 if(stationWalk&&distance(pos,goal)<85){walk.set(direction(pos,goal,yaw));return {};}
 stop();return L"End of mapped route. Check the floor and marker";
 }
 walk.set(direction(pos,next,yaw));
 }
 if(now>=speakAt&&previous!=msg){bool first=speakAt==0;speakAt=now+1600;previous=msg;return (first?(autoWalk?L"Walking. ":L"Guidance. "):L"")+msg;}
 return {};
 }
};
}

