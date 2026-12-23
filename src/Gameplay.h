#include <cmath>
#include <queue>
#include <unordered_map>
namespace play {
bool isa(P o,const wchar_t* expected){
 P c=ptr(o+16);
 for(int i=0;c&&i<24;i++,c=ptr(c+48))if(name(c)==expected)return true;
 return false;
}
struct Point{float x,y;};
Point point(P a){return {get<float>(a),get<float>(a+4)};}
bool sane(Point p){return fabs(p.x)<1e7&&fabs(p.y)<1e7;}
float distance(Point a,Point b){return hypotf(a.x-b.x,a.y-b.y);}
wstring bearing(Point pos,Point target,float yaw){
 if(!sane(pos)||!sane(target)||!(fabs(yaw)<100000))return {};
 float d=distance(pos,target);
 if(d<85)return L"At marker";
 double degrees=atan2(target.y-pos.y,target.x-pos.x)*57.295779513-yaw;
 int hour=((int)round(degrees/30)%12+12)%12;
 return to_wstring(hour?hour:12)+L" o'clock, "+to_wstring((int)round(d/100))+L" metres";
}
int percent(float health,float maximum){
 if(!(maximum>0&&maximum<100000&&health>=-100000&&health<=maximum*2))return -1;
 return (int)round((health<0?0:health)*100/maximum);
}
wstring textValue(P s){
 P data=ptr(s);int count=get<int>(s+8);
 if(!data||count<2||count>600||get<int>(s+12)<count)return {};
 wstring out;
 for(int i=0;i<count-1;i++){wchar_t c=get<wchar_t>(data+i*2);if(!c)return {};out+=c<32?L' ':c;}
 return out;
}
#include "QuestText.h"
wstring questName(P q){
 if(!q)return {};
 if(get<unsigned char>(q+96)==39&&get<unsigned char>(q+124)==1)return L"Both reactors";
 auto s=textValue(ptr(q+56));if(s.empty())s=textValue(ptr(q+16));
 if(s.empty())s=questCaption(get<unsigned char>(q+96));
 auto token=s.find(L"{0}");if(token!=wstring::npos)s.replace(token,3,to_wstring(get<int>(q+120)));
 return s;
}
float footHeight(P pawn,P root){
 float half=get<float>(ptr(pawn+960)+1336);
 return get<float>(root+296)-(half>5&&half<150?half:26.f);
}
struct Movement{
 Point start{}; ULONGLONG since=0;bool warned=false;
 bool blocked(Point p,bool moving,ULONGLONG now){
 if(!moving||!since||distance(start,p)>25){start=p;since=moving?now:0;warned=false;return false;}
 if(!warned&&now-since>=850){warned=true;return true;}return false;
 }
};
#include "Route.h"
#include "Awareness.h"
#include "GameActions.h"
#include "Remote.h"
#include "Shelter.h"
#ifdef TEST
#include "RouteTests.h"
#endif
#include "FieldAccess.h"
#include "Traffic.h"
#include "Roads.h"
#include "Damage.h"
#include "Immunity.h"
#include "Assist.h"
#include "Army.h"
#include "Scanner.h"
#include "StationExit.h"
vector<P> sideMissions(P hud){
 vector<P> result;P list=ptr(hud+1728);int n=get<int>(hud+1736);
 for(int i=0;list&&i<n&&n<=64;i++){
 P q=ptr(list+8*i);if(q&&!get<unsigned char>(q+124)&&q!=ptr(hud+1744))result.push_back(q);
 }
 return result;
}
#include "Ground.h"
#include "Driving.h"
struct Reader{
 station::Exit stationExit;scan::ArmyMarkers armyMarkers;
 damage::Monitor losses;
 unsigned coverTicket=0;ULONGLONG coverTime=0;bool coverWalk=false;
 Driving driving;int lastResponse=-9;P nearbyCar=0;
 int collected=0;ULONGLONG diagnostics=0;
 P side=0,announcedTarget=0,selectedTarget=0;vector<P> known;
 ULONGLONG refreshField=0;
 wstring mainText;
 scan::Scanner scanner;
 Awareness cues;
 actions::AutoAction automatic;
 Guide guide;
 P previous=0;int lastHealth=-1;wstring lastQuest,lastPrompt;Movement move;
 bool tracking=false,hadMarker=false;ULONGLONG next=0;int held=0;wstring lastDirection;
 void reset(){stationExit={};armyMarkers={};losses={};coverTicket=0;remote::generation++;remote::completed=0;remote::restored=0;remote::failed=0;traffic::response=-1;tracking=false;driving.clear();nearbyCar=0;lastResponse=-9;collected=0;access::pinned=0;side=announcedTarget=selectedTarget=refreshField=0;known.clear();mainText.clear();access::nearest=0;access::rounds=0;access::boxRounds=0;access::boxes=0;scanner.reset();cues.clear();guide={};previous=0;move={};lastHealth=-1;lastQuest.clear();lastPrompt.clear();lastDirection.clear();hadMarker=false;next=0;}
 wstring update(bool active,bool menu,wofstream& log,pad::Commands controller={}){
 if(!active||menu){coverTicket=0;driving.stop();automatic.prompt={};automatic.refresh=0;scanner.stop();assist::state.player=0;cues.clear();move={};return {};}
 int buttons=0;
 if(GetAsyncKeyState(VK_CONTROL)>=0&&GetAsyncKeyState(VK_MENU)>=0){
 for(int i=0;i<12;i++)if(GetAsyncKeyState("HONPIJBXVZCU"[i])<0)buttons|=1<<i;
 }
 unsigned press=buttons&~held;held=buttons;
 unsigned shifted=GetAsyncKeyState(VK_SHIFT)<0?press:0;
 shifted|=controller.alternate;
 press|=(controller.normal|controller.alternate)&(pad::Previous-1);
 P world=ptr(base+0x25f8b08),gi=ptr(world+368),lp=ptr(ptr(gi+56)),pc=ptr(lp+48);
 P pawn=ptr(pc+848),hud=ptr(pc+976);
 P possessed=isa(pawn,L"HatredBaseVehicle")?pawn:0;
 if(possessed)pawn=ptr(possessed+1392);
 if(!isa(pawn,L"HeroCharacterController")||!isa(hud,L"HatredHUD")){
 assist::state.player=0;if(previous){log<<L"Gameplay ended"<<endl;reset();}
 if(press)log<<L"Waiting for player: "<<kind(pc)<<L" "<<kind(pawn)<<L" "<<kind(hud)<<endl;
 return press?L"Waiting for player":L"";
 }
 auto now=GetTickCount64();wstring out;
 auto add=[&](wstring s){if(s.empty())return;if(!out.empty())out+=L". ";out+=s;};
 bool first=previous!=pawn;
 if(first){reset();previous=pawn;add(L"Gameplay");log<<L"Player "<<kind(pawn)<<L" HUD "<<kind(hud)<<endl;}
 P car=possessed?possessed:ptr(pawn+3400);
 if(!isa(car,L"HatredBaseVehicle")||ptr(car+1392)!=pawn)car=0;
 if(car!=driving.car){scanner.reset();selectedTarget=0;access::pinned=0;assist::state.preferred=0;tracking=false;}
 if(!car&&driving.car){driving.clear();add(L"Left vehicle");}
 bool vehicleKey=press&256;
 if(vehicleKey&&(shifted&pad::Vehicle)){
 vehicleKey=false;traffic::protect=!traffic::protect.load();
 add(traffic::protect?L"Vehicle protection requested":L"Vehicle protection off");
 }
 int response=traffic::response.load();
 if(response!=lastResponse){
 lastResponse=response;log<<now<<L" Vehicle collision response "<<response<<L" changes "<<traffic::changes.load()<<endl;
 if(response==-2)add(L"Vehicle protection unavailable");
 else if(response>=0&&response<2&&traffic::protect.load())add(L"Vehicle collisions set to nonblocking");
 }
 if((press&1)&&(shifted&pad::Health)){
 press&=~1;
 add(access::ammoReport(pawn));
 int stock=access::boxes.load();
 add(stock==0?L"No stocked ammo boxes detected":to_wstring(stock)+(stock==1?L" stocked ammo box":L" stocked ammo boxes"));
 }
 automatic.read(pc,now,log);
 if(press&2048){
 if(automatic.binding.uTaken&&!immunity::requested)add(L"U already bound");
 else if(!assist::install(GetForegroundWindow()))add(L"Invincibility unavailable");
 else {immunity::requested=!immunity::requested.load();log<<now<<L" Invincibility requested "<<immunity::requested.load()<<endl;}
 }
 static int previousProtection=0,previousRestores=0;
 int protection=immunity::state.load();
 if(protection!=previousProtection||(press&1)||(first&&protection==1)){
 add(protection<0?L"Invincibility unavailable":protection?L"Invincibility on":L"Invincibility off");
 previousProtection=protection;
 }
 int restored=immunity::restores.load();
 if(restored!=previousRestores){log<<now<<L" Invincibility health restores "<<restored<<endl;previousRestores=restored;}
 if(press&512){
 if(automatic.binding.zTaken)add(L"Z already bound");
 else{
 remote::enabled=!remote::enabled.load();
 if(remote::enabled)automatic.enabled=false;
 add(remote::enabled?L"Remote execution on":L"Remote execution off");
 log<<now<<L" Remote execution enabled "<<remote::enabled.load()<<endl;
 }}
 int finished=remote::completed.exchange(0);
 if(finished){
 int amount=remote::restored.exchange(0);
 add(L"Remote execution. Health "+to_wstring(percent(get<float>(pawn+1412),get<float>(pawn+2044)))+L" percent");
 log<<now<<L" Remote executions "<<finished<<L" health gain "<<amount<<endl;
 }
 if(remote::failed.exchange(0)){log<<now<<L" Remote execution failed"<<endl;if(!remote::enabled)add(L"Remote execution unavailable");}
 bool findTarget=(press&128)&&(shifted&pad::Execute);
 if(!findTarget&&(press&128)){
 add(automatic.toggle());if(automatic.enabled&&remote::enabled.exchange(false))add(L"Remote execution off");
 }
 if(!car&&automatic.sendIfReady(world,pawn,hud,now))log<<now<<L" Execute prompt accepted, key sent"<<endl;
 auto& assistState=assist::state;
 if((press&64)&&(shifted&pad::AimMode)){
 bool enable=!assistState.pulseEnabled.load();
 assistState.pulseEnabled=enable;
 add(enable?L"Steady aim sound on":L"Steady aim sound off");
 log<<now<<L" Aim pulse enabled "<<enable<<endl;
 }else if(press&64){
 int mode=(assistState.mode.load()+1)%3;
 if(mode&&!assist::install(GetForegroundWindow())){mode=0;add(L"Assist unavailable in this window");}
 else add(mode==0?L"Assist off":mode==1?L"Directional sound":L"Lock on. Hold Aim or L");
 assistState.mode=mode;log<<L"Assist mode "<<mode<<endl;
 }
 assistState.pulse=now;assistState.player=pawn;
 static int prevBoards=-1,prevScreen=-1;
 int boards=assistState.boardCount.load(),screen=assistState.onScreen.load();
 if(boards!=prevBoards||screen!=prevScreen){
 log<<L"Tutorial boards "<<boards<<L" on screen "<<screen<<endl;
 prevBoards=boards;prevScreen=screen;
 }
 static auto oldCursor=assist::CursorResult::idle;
 static ULONGLONG pressedAt=0;static bool noted=false;
 bool boardMode=assistState.mode.load()==2&&assist::tutorial::stage(pc);
 bool lDown=assistState.mode.load()==2&&actions::aimHeld();
 if(lDown&&!pressedAt){pressedAt=now;noted=false;log<<L"Lock input pressed"<<endl;}
 if(!lDown)pressedAt=0;
 auto cursor=assistState.check.result.load();
 if(cursor!=oldCursor){
 log<<L"Cursor "<<assist::cursorLabel(cursor)<<L" Windows error px "<<assistState.check.systemError.load()<<L" game error px "<<assistState.check.gameError.load()<<endl;
 oldCursor=cursor;if(boardMode)noted=false;
 }
 if(lDown&&!noted&&(boardMode||cursor==assist::CursorResult::moved||cursor==assist::CursorResult::failed||cursor==assist::CursorResult::window)){
 bool pending=cursor==assist::CursorResult::idle||cursor==assist::CursorResult::pressed||cursor==assist::CursorResult::released;
 if(now-pressedAt>=(pending?950:160)){
 add(assist::cursorLabel(pending?assist::CursorResult::unknown:cursor));noted=true;
 }}
 static ULONGLONG reportAt=0;
 if(lDown&&now>=reportAt){
 log<<now<<L" viewport "<<assistState.viewportStatus.load()<<L" projected "<<assistState.projectedCount.load()
 <<L" outside "<<assistState.outside.load()<<L" available "<<assistState.available.load()<<L" acquisitions "<<assistState.acquisitions.load()
 <<L" switches "<<assistState.switches.load()<<L" cursor error "<<assistState.check.gameError.load()<<endl;
 reportAt=now+600;
 }
 static int reported=0;int events=assistState.status.exchange(0);
 if(events&~reported){reported|=events;log<<L"Assist events "<<reported<<endl;}
 if(!boardMode&&lDown&&!noted&&(events&64)&&now-pressedAt>700){add(L"Lock unconfirmed");noted=true;}
 if(lDown&&(events&49152)){
 wstring msg=events&32768?L"Seeking vehicle, ":L"Seeking, ";
 msg+=to_wstring(assistState.panHour.load())+L" o clock, "+to_wstring(assistState.panRange.load())+L" metres";
 add(msg);log<<now<<L" Camera pan "<<msg<<endl;
 }
 if(events&8192)log<<now<<L" Driver cursor matched"<<endl;
 if(events&4096){add(L"Armoured vehicle");log<<now<<L" Vehicle cursor matched"<<endl;}
 if(events&512)log<<now<<L" Aim pulse started"<<endl;
 if(events&1024)log<<now<<L" Aim pulse stopped"<<endl;
 if(events&2048)log<<now<<L" Aim pulse audio failed"<<endl;
 if(events&4)log<<now<<L" Confirmed game hit"<<endl;
 if(lDown&&!boardMode&&(events&384)){add(events&256?L"No target in view":L"Searching");}
 if(events&32){add(L"Lock lost");noted=true;}
 if(events&16)add(L"Assist stopped");
 if(press&1){
 int armour=percent(get<float>(pawn+1428),get<float>(pawn+2048));
 if(armour>=0)add(armour==0?L"No armour":L"Armour "+to_wstring(armour)+L" percent");
 int remaining=get<int>(gi+864);
 if(isa(gi,L"HatredGameInstance")&&remaining>=0&&remaining<=100&&remaining<=get<int>(gi+868))add(to_wstring(remaining)+(remaining==1?L" respawn left":L" respawns left"));
 }
 add(losses.read(pawn,log));
 int hp=percent(get<float>(pawn+1412),get<float>(pawn+2044));
 bool walkKey=(press&4)&&(shifted&pad::Guide);
 if(walkKey){press&=~4;tracking=false;}
 if(!car&&(press&4)){if(scanner.mission)scanner.stop();tracking=!tracking;add(tracking?L"Guidance on":L"Guidance off");next=0;lastDirection.clear();}
 if(first||(press&1)||(hp>=0&&lastHealth>=0&&((hp==0&&lastHealth>0)||hp/25!=lastHealth/25))){
 add(hp<0?L"Health unavailable":L"Health "+to_wstring(hp)+L" percent");
 lastHealth=hp;
 }
 P main=ptr(hud+1744);
 auto sides=sideMissions(hud);
 auto current=find(sides.begin(),sides.end(),side);
 if(side&&current==sides.end()){
 add(get<unsigned char>(side+124)?L"Side mission completed":L"Side mission ended");side=0;guide={};
 }
 for(P s:sides)if(find(known.begin(),known.end(),s)==known.end()){
 auto name=questName(s);add(L"Side mission. "+name);log<<L"Side mission "<<name<<endl;
 }
 known=sides;
 if((press&2)&&(shifted&pad::Objective)){
 if(sides.empty())add(L"No active side missions");
 side=!side?(sides.empty()?0:sides.front()):(current+1==sides.end()?0:*(current+1));
 guide={};lastDirection.clear();
 }
 auto mainNow=questName(main);
 if(side&&mainNow!=mainText&&!mainNow.empty())add(L"Main mission. "+mainNow);
 mainText=mainNow;
 int mainId=get<unsigned char>(main+96);
 bool baseStage=main&&army::stage(mainId)&&!get<unsigned char>(main+124);
 if((baseStage||mainId==39)&&walkKey&&side){
 side=0;guide={};lastDirection.clear();
 if(scanner.mission)scanner.stop();
 }
 P q=side?side:main;
 auto title=questName(q);if(side&&title.empty())title=L"Objective text unavailable";
 if(title.empty())title=textValue(ptr(field(hud,L"ObjectiveTextHUD",L"TextProperty")));
 if(title.empty())title=stringValue(field(hud,L"ObjectiveTextHUD",L"StrProperty"));
 if(title.empty())title=textValue(ptr(field(hud,L"ObjectiveText",L"TextProperty")));
 if(q&&get<unsigned char>(q+124)==1)title=L"Completed. "+title;
 if(!title.empty())title=(side?L"Side mission. ":L"Main mission. ")+title;
 else if(press&2)add(L"No main mission text");
 bool changed=title!=lastQuest;
 if(changed||(press&2)||(press&8))add(title);
 if(q&&!side&&!get<unsigned char>(q+124)&&(changed||(press&2))){
 int missionId=get<unsigned char>(q+96);
 if(missionId==2)add(L"Station still active. Check both the ground floor and upstairs");
 if(missionId==3)add(L"Exit at the open manhole");
 }
 if(q&&(first||changed||(press&2)))log<<L"Quest status "<<int(get<unsigned char>(q+96))<<L" complete "<<int(get<unsigned char>(q+124))<<L" counter "<<get<int>(q+120)<<L" locators "<<get<int>(q+112)<<endl;
 if(first||changed)log<<L"Quest "<<(int)get<unsigned char>(q+96)<<L" text "<<title<<endl;
 lastQuest=title;
 P root=ptr((car?car:pawn)+352),cam=ptr(pc+984);
 Point pos=point(root+288),goal=point(hud+1824);
 float ez=get<float>(hud+1832);
 bool marker=!side&&root&&cam&&get<unsigned char>(hud+1836)==1&&sane(goal);
 if(!marker&&q&&root&&cam&&!get<unsigned char>(q+124)){
 int count=get<int>(q+112);float best=1e8f;
 if(count>0&&count<=64)for(int i=0;i<count;i++){
 P locator=ptr(ptr(q+104)+8*i);
 if(!isa(locator,L"HatredMiniMapLocator")||!get<unsigned char>(locator+840))continue;
 P r=ptr(locator+352);if(!r)continue;Point p=point(r+288);
 if(sane(p)&&distance(pos,p)<best){best=distance(pos,p);goal=p;ez=get<float>(r+296);marker=true;}
 }}
 if(!side&&mainId==39&&root&&cam&&!get<unsigned char>(main+124)){
 scanner.plantMap.read(world,now);
 int id=scanner.plantMap.nearest(pos);
 if(id>=0){goal=scan::plant::rooms[id].marker;ez=55;marker=true;}
 if(changed||walkKey||(press&2))log<<now<<L" Reactor objective "<<id+1<<endl;
 }
 if(baseStage&&!side&&root&&cam&&(mainId==33||mainId==35)){
 if(!marker){
 auto choice=armyMarkers.read(world,now,walkKey||changed);
 if(choice.usable(mainId)){goal=choice.goal;ez=choice.z;marker=true;}
 if(walkKey||changed||(press&2))log<<now<<L" Military Base main "<<mainId<<L" arrows "<<choice.count<<L" usable "<<marker<<L" at "<<goal.x<<L" "<<goal.y<<endl;
 }
 }
 if(!side&&q&&get<unsigned char>(q+96)==22&&!get<unsigned char>(q+124)&&root&&cam){
 if(!marker){
 int id=stationExit.find(world,now,goal,ez);
 marker=id!=0;
 if(id!=stationExit.announced||changed||walkKey||(press&2)){
 log<<now<<L" Station exit locator "<<id<<L" candidates "<<stationExit.exits.size()<<L" at "<<goal.x<<L" "<<goal.y<<endl;
 if(id&&id!=stationExit.announced){guide={};add(L"Station exit located. Shift N to walk");}
 stationExit.announced=id;
 }
 }
 }else stationExit.announced=0;
 bool usable=marker&&sane(pos)&&isfinite(ez)&&isfinite(get<float>(cam+976))&&
 get<float>(pawn+1412)>0&&!get<unsigned char>(pawn+3955)&&(!q||!get<unsigned char>(q+124));
 if(car){
 coverTicket=0;if(press&1024)add(L"Cover is available on foot");
 if(walkKey&&!assist::install(GetForegroundWindow())){driving.stop();add(L"Vehicle navigation unavailable");return out;}
 bool entering=driving.car!=car;
 if(entering){nearbyCar=0;log<<L"Driver vehicle "<<kind(car)<<L" channel "<<int(get<unsigned char>(root+919))<<endl;}
 tracking=false;
 float heading=traffic::heading(root);
 if(entering||vehicleKey||(press&1)){
 int health=percent(get<float>(car+968),get<float>(car+972));
 if(health>=0)add(L"Vehicle health "+to_wstring(health)+L" percent");
 if(assist::driverView(car,pawn))add(L"Mounted aim available");
 }
 if(!root||!sane(pos)||!isfinite(heading)||hp==0||get<unsigned char>(car+1288)){
 scanner.stop();driving.stop();return out;
 }
 {
 auto report=scanner.tick(world,pawn,pos,get<float>(root+296),heading,now,log,car,controller);
 if(!report.empty()){log<<now<<L" Driver scanner "<<report<<endl;add(report);}
 }
 if(driving.automatic&&scanner.browsePress){driving.stop();add(L"Auto drive off");}
 bool home=scanner.drivePress;
 if(home&&!assist::install(GetForegroundWindow())){driving.stop();add(L"Vehicle navigation unavailable");return out;}
 scan::Objective driveTo{q,get<unsigned char>(q+96),goal,ez,usable};
 if(home||driving.scannerTrip)driveTo=scanner.driveGoal(car);
 if(home&&driveTo.available&&!driving.enabled)add(scanner.items[scanner.index].label);
 add(driving.tick(car,pos,heading,driveTo,walkKey||home,vehicleKey||(press&6),now,log,home,world,baseStage&&!side&&(mainId==33||mainId==35)));
 return out;
 }
 P potential=ptr(pawn+4344);
 if(potential&&potential!=nearbyCar&&isa(potential,L"HatredBaseVehicle")&&traffic::available(potential))add(L"Vehicle in reach. Use to enter");
 nearbyCar=potential;
 if(vehicleKey&&root&&cam&&sane(pos)){
 if(traffic::protect&&response<0)add(L"Vehicle protection unconfirmed");
 selectedTarget=0;access::pinned=0;tracking=false;
 add(scanner.vehicle(world,pawn,pos,get<float>(cam+976),log));
 }
 if(walkKey&&selectedTarget){scanner.reset();selectedTarget=0;access::pinned=0;}
 auto walkStatus=scanner.objective({q,get<unsigned char>(q+96),goal,ez,usable},walkKey,now);
 if(!walkStatus.empty()){add(walkStatus);log<<now<<L" "<<walkStatus<<L" goal "<<goal.x<<L" "<<goal.y<<endl;}
 if((press&32)&&assistState.mode.load())add(L"Movement sounds paused during assist");else if(press&32){cues.steps=!cues.steps;cues.old.clear();add(cues.steps?L"Movement sounds on":L"Movement sounds off");}
 if(root&&cam&&sane(pos)){
 float yaw=get<float>(cam+976);
 unsigned scannerButtons=controller.normal|controller.alternate;
 if(walkKey||vehicleKey||findTarget||(scannerButtons&(pad::Previous|pad::Next|pad::Travel))||GetAsyncKeyState(VK_HOME)<0||GetAsyncKeyState(VK_PRIOR)<0||GetAsyncKeyState(VK_NEXT)<0)coverTicket=0;
 if(press&1024){
 if(automatic.binding.cTaken&&!(scannerButtons&pad::Cover))add(L"C already bound");
 else if(scanner.cover||coverTicket){coverTicket=0;scanner.stop();add(L"Cover stopped");}
 else if(hp>0&&!get<unsigned char>(pawn+3955)&&assist::install(GetForegroundWindow())){
 scanner.stop();selectedTarget=0;access::pinned=0;tracking=false;
 coverWalk=!(shifted&pad::Cover);coverTime=now;refreshField=0;
 coverTicket=shelter::submit(world,pawn,pos,footHeight(pawn,root));
 if(!coverTicket)add(L"Cover map unavailable");
 }else add(L"Cover unavailable");
 }
 if(coverTicket){
 shelter::Result found;
 if(GetAsyncKeyState(VK_ESCAPE)<0||hp<=0||(coverWalk&&(pad::moving()||GetAsyncKeyState('W')<0||GetAsyncKeyState('A')<0||GetAsyncKeyState('S')<0||GetAsyncKeyState('D')<0))){
 coverTicket=0;add(L"Cover stopped");
 }else if(shelter::take(coverTicket,found)){
 coverTicket=0;P nav=ptr(ptr(world+232)+40);
 Mesh m(isa(nav,L"RecastNavMesh")?ptr(ptr(nav+1416)+8):0);shelter::Spot best;
 bool ok=shelter::choose(m,pos,footHeight(pawn,root),found.spots,best);
 log<<now<<L" Cover threats "<<found.threats<<L" candidates "<<found.spots.size()<<L" found "<<ok<<L" marked "<<best.marked<<endl;
 if(ok){scanner.toCover(best,coverWalk,now);add(best.marked?L"Cover point":L"Possible cover");}
 else add(L"No reachable cover found");
 }else if(now-coverTime>1800){coverTicket=0;add(L"Cover search timed out");}
 }
 auto sign=scanner.nearby(world,pawn,pos,now,(press&8)!=0,log);
 if(!sign.empty())add(sign);
 if(now>=refreshField&&assist::install(GetForegroundWindow())){
 access::gather(world,pawn);refreshField=now+350;
 }
 int taken=access::rounds.exchange(0);
 collected+=taken;
 int boxed=access::boxRounds.exchange(0);
 if(boxed){
 add(L"Ammo box. "+to_wstring(boxed)+L" rounds collected");
 log<<now<<L" Ammo box reserve increase "<<boxed<<endl;
 }
 if(press&1)add(to_wstring(collected)+L" rounds automatically collected this life");
 if(now>=diagnostics){
 log<<now<<L" Field scans "<<access::scans.load()<<L" stocked boxes "<<access::boxes.load()<<L" loose sources "<<access::sources.load()<<L" collected "<<collected<<endl;
 diagnostics=now+10000;
 }
 if(taken)log<<now<<L" Ammo collected "<<taken<<endl;
 P target=access::nearest.load();
 scan::Item item{target,get<int>(target+12),scan::People,L"Execution target",0};
 if(!scan::valid(item)||!isa(target,L"HatredAICharacter"))target=0;
 if(selectedTarget&&selectedTarget!=access::pinned.load()){
 scanner.reset();selectedTarget=0;if(!findTarget)add(L"Execution target no longer available");
 }
 if(findTarget||(!announcedTarget&&target)){
 auto msg=target?L"Execution target. "+bearing(pos,scan::location(target),yaw):wstring(L"No execution target");
 add(msg);log<<now<<L" "<<msg<<endl;
 }
 announcedTarget=target;
 if(findTarget&&target){
 scanner.stop();scanner.items={item};scanner.index=0;scanner.refreshed=now;access::pinned=target;selectedTarget=target;tracking=false;
 }
 if((scannerButtons&(pad::Previous|pad::Next))||GetAsyncKeyState(VK_PRIOR)<0||GetAsyncKeyState(VK_NEXT)<0){
 if(selectedTarget)scanner.reset();selectedTarget=0;access::pinned=0;
 }
 auto report=scanner.tick(world,pawn,pos,footHeight(pawn,root),yaw,now,log,0,controller);
 assistState.preferred=(scanner.category==scan::Boards&&scanner.index>=0&&scanner.index<int(scanner.items.size()))?scanner.items[scanner.index].actor:0;
 if(!report.empty()){tracking=false;add(report);}
 if(scanner.guiding)tracking=false;
 if(press&16){
 Point cursor=point(pawn+3756);
 add(cursor.x==0&&cursor.y==0?L"Cursor unavailable":clockFace({cursor.x-pos.x,cursor.y-pos.y},yaw));
 }
 bool savedSteps=cues.steps;
 if(assistState.mode.load())cues.steps=false;
 cues.tick(world,pawn,pos,yaw,now,log);cues.steps=savedSteps;
 }
 if(!root||!cam||!sane(pos))scanner.stop();
 wstring direction=marker?bearing(pos,goal,get<float>(cam+976)):L"";
 if(!marker)guide.refresh=0;
 if(marker&&(tracking||(press&2)||!hadMarker||changed)){
 if(press&2)guide.refresh=0;
 direction=guide.guide(world,pos,footHeight(pawn,root),goal,ez,get<float>(cam+976),now,log);
 }
 if(marker&&(press&2)){
 float dz=ez-(footHeight(pawn,root));
 log<<L"Mission marker horizontal "<<distance(pos,goal)<<L" height difference "<<dz<<endl;
 direction=L"Marker "+to_wstring(int(round(distance(pos,goal)/100)))+L" metres away"+scan::elevation(dz)+L". "+direction;
 }
 if((press&2)||((press&4)&&tracking)||(!hadMarker&&marker)||changed){
 if(!direction.empty())add(direction);else if(press&6)add(L"No objective marker");
 lastDirection=direction;next=now+1900;
 }else if(tracking&&marker&&now>=next&&out.empty()&&lastDirection!=direction){
 add(direction);lastDirection=direction;next=now+1900;
 }
 hadMarker=marker;
 auto prompt=textValue(ptr(hud+1648));
 int action=get<unsigned char>(hud+1820);
 if(get<float>(hud+1688)<=0.01f&&action==0)prompt.clear();
 if(prompt.empty()&&action>0&&action<=5){
 static const wchar_t* captions[]={L"",L"Execution prompt",L"Swap prompt",L"Door interaction",L"Enter vehicle",L"Use"};
 prompt=captions[action];}
 if(prompt.empty()&&(press&8)&&title.empty()&&out.empty())add(L"No active prompt or objective");
 if(((press&8)||prompt!=lastPrompt)&&!prompt.empty()&&prompt!=title)add(prompt);
 lastPrompt=prompt;
 Point input=point(pawn+3712);
 if(!scanner.autoWalk&&move.blocked(pos,root&&sane(pos)&&hypotf(input.x,input.y)>0.35f,now))add(L"Not moving");
 return out;
 }
};
}

