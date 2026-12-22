namespace assist {
struct Vec {float x,y,z;};
Vec position(P actor){
 P a=ptr(actor+352)+288;
 return {get<float>(a),get<float>(a+4),get<float>(a+8)};
}
bool alive(P o){return o&&get<float>(o+1412)>0&&ptr(o+352);}
bool seatMatches(P driver,P hero,P owner,P car,P view){
 return car&&hero&&driver==hero&&view&&owner==car;
}
P driverView(P car,P hero){
 if(!car||!isa(car,L"HatredBaseVehicle")||!ptr(car+352)||get<unsigned char>(car+1288))return 0;
 P view=ptr(car+1488);
 return view&&seatMatches(ptr(car+1392),hero,ptr(view+200),car,view)&&ptr(view+352)?view:0;
}
struct Record {float hp,time;};
bool confirmed(Record before,Record after,bool ours,float amount){
 return ours&&before.hp>0&&after.hp<before.hp&&amount>0&&after.time!=before.time;
}
int cue(bool available,bool close){return !available?0:close?4:3;}
using Project=bool(*)(P,Vec,Point*);
using Visible=bool(*)(P,const Vec*,const Vec*,int,void*,P);
bool priorityEligible(float hp,float cap,bool exploded,bool own,bool occupied){
 return hp>0&&hp<=cap&&cap<1e8f&&!exploded&&!own&&occupied;
}
float priorityScore(bool retained,float diff){return retained?-5.f:-4.f+diff/(diff+1000.f);}
struct Pick{P actor=0;Point pixel{},delta{};Vec where{};float score=1e20f;bool vehicle=false;};
// Find an in-window cursor position along the projected direction.
// A pan is never a cursor confirmation or a lock.
bool insideView(Point p,RECT box,float margin){
 return sane(p)&&p.x>=margin&&p.y>=margin&&p.x<box.right-margin&&p.y<box.bottom-margin;
}
bool panPoint(Project project,P pc,Vec here,Vec there,RECT box,Point& result){
 Point origin{};
 if(!project(pc,here,&origin)||!insideView(origin,box,8))return false;
 float low=0,high=1;
 for(int k=0;k<9;k++){
 float t=(low+high)*.5f;
 Vec v{here.x+t*(there.x-here.x),here.y+t*(there.y-here.y),here.z+t*(there.z-here.z)};
 Point p{};
 if(project(pc,v,&p)&&insideView(p,box,8)){result=p;low=t;}else high=t;
 }
 return low>0&&distance(origin,result)>16;
}
#include "Tutorial.h"
#include "CursorFeedback.h"
#include "Viewport.h"
bool gameConfirmed(bool board,bool cursorMatches,P helper,P selected){
 return board?cursorMatches:(helper!=0&&selected==helper);
}
struct HoldGate {
 bool wait=false;
 void lost(bool hadLock){if(hadLock)wait=true;}
 bool allow(bool down){if(!down)wait=false;return down&&!wait;}
};
#include "AimPulse.h"
struct State {
 AimPulse tone;atomic<bool> pulseEnabled{true};ULONGLONG audioFrame=0;
 void signal(bool on){
 bool before=tone.playing;
 if(!tone.update(sound,on)){status.fetch_or(2048);return;}
 if(before!=tone.playing)status.fetch_or(on?512:1024);
 }
 HoldGate key;
 LockSession session;
 atomic<int> outside{0},panRange{0},panHour{0};
 P panActor=0;ULONGLONG panNotice=0;
 atomic<int> available{0},projectedCount{0},viewportStatus{-1};
 atomic<unsigned> acquisitions{0},switches{0};
 size_t resume=0;

 CursorCheck check;atomic<P> preferred{0};
 tutorial::Range range;
 atomic<int> boardCount{-1},onScreen{-1};
 atomic<int> mode{0};
 atomic<P> player{0};
 atomic<ULONGLONG> pulse{0};
 atomic<int> status{0};
 HWND window=nullptr;
 int previousMode=0,lastCue=0;
 P previousCar=0,announcedVehicle=0,locked=0,previousPlayer=0,lastActor=0;
 ULONGLONG next=0,confirmAt=0;
 float lastTime=-1;
 unordered_map<P,Record> seen;
 Sound sound;
 void drop(){
 key.lost(range.current!=0&&locked!=0);announcedVehicle=locked=lastActor=0;lastCue=0;next=0;
 if(sound.voices[2]){sound.voices[2]->Stop();sound.voices[2]->FlushSourceBuffers();}
 }
 void frame(HWND h){
 int m=mode.load();P me=player.load();auto now=GetTickCount64();
 if(previousMode!=m||previousPlayer!=me){drop();session.release();key={};seen.clear();range={};previousMode=m;previousPlayer=me;}
 if(!me||GetForegroundWindow()!=h||now-pulse.load()>350||IsIconic(h)){signal(false);drop();return;}
 P world=ptr(base+0x25f8b08),gi=ptr(world+368),lp=ptr(ptr(gi+56)),pc=ptr(lp+48);
 if(ptr(pc+848)==me&&ptr(me+352))damage::sample(me,now);
 if(ptr(world+56)||!alive(me)||!ptr(pc+984)){signal(false);drop();return;}
 P controlled=ptr(pc+848),car=controlled==me?ptr(me+3400):controlled;
 if(controlled==me||(controlled&&isa(controlled,L"HatredBaseVehicle")&&ptr(controlled+1392)==me))immunity::guard.tick(me);
 if(previousCar!=car){previousCar=car;drop();session.release();seen.clear();signal(false);}
 P view=0;
 if(!controlled){drop();signal(false);return;}
 if(car){signal(false);
 if(!get<unsigned char>(me+3955))roads::process(world,pc,me);
 view=driverView(car,me);
 if(!view||get<unsigned char>(me+3955)){drop();return;}
 }
 float time=get<float>(world+1896);if(!(time>0)||time==lastTime){if(now-audioFrame>100)signal(false);return;}
 lastTime=time;audioFrame=now;
 bool aiming=(get<unsigned char>(me+3693)&2)!=0||actions::aimHeld();
 bool steady=!car&&pulseEnabled.load()&&aiming&&!get<unsigned char>(me+3955);
 signal(steady&&tracedPerson(me,ptr(me+4328)));
 if(steady&&lastCue&&!range.current){
 if(sound.voices[2]){sound.voices[2]->Stop();sound.voices[2]->FlushSourceBuffers();}
 lastCue=0;next=0;
 }
 if(!car&&!get<unsigned char>(me+3955)){traffic::update(me);access::process(me,pc,time);}
 if(!m){drop();return;}
 bool down=m==2&&actions::aimHeld();
 int stage=tutorial::stage(pc);
 check.begin(down);
 if(!down){session.release();resume=0;key.allow(false);}
 Viewport viewport{ptr(ptr(lp+88)+168)};
 RECT box{};POINT mouse{};
 if(!GetClientRect(h,&box)||!GetCursorPos(&mouse)||!ScreenToClient(h,&mouse)||!PtInRect(&box,mouse)){if(down)check.result=CursorResult::window;drop();return;}
 bool hold=down&&(!stage||key.allow(down))&&GetAsyncKeyState(VK_CONTROL)>=0&&GetAsyncKeyState(VK_MENU)>=0;
 if(!hold){announcedVehicle=locked=panActor=0;panNotice=0;}
 Vec here=position(view?view:me);
 P list=ptr(world+440);int n=get<int>(world+448);if(n<0||n>4096||(n&&!list)){drop();return;}
 auto project=(Project)(base+0xf2e7a0);
 auto visible=(Visible)(base+0x19b280);
 P helper=ptr(me+4328);
 vector<Pick> offscreen;
 auto remember=[&](P a,Vec v,bool vehicle){
 if(!hold||stage||!sane({v.x,v.y})||!isfinite(v.z))return;
 Point delta{v.x-here.x,v.y-here.y};float d=hypotf(delta.x,delta.y);
 if(!(d>0&&d<=3500))return;
 float score=d-(a==panActor?250.f:0.f)-(vehicle?400.f:0.f);
 offscreen.push_back({a,{},delta,v,score,vehicle});
 };
 vector<Pick> candidates;unordered_map<P,Record> fresh;
 if(stage!=range.current){
 if(range.current&&range.remaining==1&&range.last&&now<next+2000&&
 get<unsigned char>(ptr(ptr(pc+976)+1744)+96)==range.current+1){
 sound.play(5,0,.57f);status.fetch_or(4);}
 drop();range={};range.current=stage;boardCount=-1;onScreen=-1;}
 if(stage){
 if(now>=range.refresh){range.collect(world);range.refresh=now+1800;boardCount=int(range.boards.size());}
 P quest=ptr(ptr(pc+976)+1744);
 if(range.progress(get<int>(quest+120))){
 sound.play(5,0,.57f);status.fetch_or(4);drop();range.last=0;return;
 }
 if(down&&!hold){check.result=CursorResult::waiting;return;}
 int projected=0;
 for(auto [id,actor]:range.boards){
 if(!range.eligible(id,actor))continue;
 auto v=tutorial::center(actor);Point pixel{};
 if(!project(pc,v,&pixel)||!sane(pixel)||pixel.x<2||pixel.y<2||pixel.x>=box.right-2||pixel.y>=box.bottom-2)continue;
 projected++;
 if((locked&&actor!=locked)||(m==2&&!hold))continue;
 float diff=hypotf(pixel.x-mouse.x,pixel.y-mouse.y);
 if(!hold&&diff>box.bottom*.06f)continue;
 Point delta{v.x-here.x,v.y-here.y};
 candidates.push_back({actor,pixel,delta,v,preferred.load()==actor?-1.f:diff});
 }
 onScreen=projected;
 }else for(int j=0;j<n;j++){
 int index=get<int>(list+8*j);
 if(index<1||index>=get<int>(objects+4096))continue;
 P actor=at(objects,index);
 if(!actor||actor==me||(car&&(actor==car||ptr(actor+200)==car))||get<int>(actor+12)!=index)continue;
 if(!isa(actor,L"HatredBaseCharacter")){
 if(!hold||!isa(actor,L"bp_hummer_02_C")||!ptr(actor+352))continue;
 P occupant=ptr(actor+1408),mount=ptr(actor+1488);
 bool own=occupant==me||ptr(actor+1392)==me||ptr(actor+896)==pc||ptr(me+200)==actor;
 if(!priorityEligible(get<float>(actor+968),get<float>(actor+972),get<unsigned char>(actor+1288)!=0,own,
 occupant&&isa(occupant,L"HatredBaseCharacter")&&alive(occupant)&&ptr(occupant+200)==actor))continue;
 if(!mount||ptr(mount+200)!=actor||!ptr(mount+352))continue;
 Vec v=position(mount);Point pixel{};
 if(!sane({v.x,v.y})||!isfinite(v.z))continue;
 if(!project(pc,v,&pixel)||!insideView(pixel,box,2)){remember(actor,v,true);continue;}
 float diff=hypotf(pixel.x-mouse.x,pixel.y-mouse.y);
 candidates.push_back({actor,pixel,{v.x-here.x,v.y-here.y},v,priorityScore(actor==locked,diff),true});
 continue;
 }
 Record rec{get<float>(actor+1412),get<float>(actor+1408)};
 auto it=seen.find(actor);fresh[actor]=rec;
 if(it!=seen.end()&&it->second.hp>rec.hp&&now>=confirmAt){
 P source=ptr(actor+1344);
 bool ours=source&&(source==me||source==pc||ptr(source+136)==me||ptr(source+328)==me||ptr(source+136)==pc);
 if(confirmed(it->second,rec,ours,get<float>(actor+1384))){
 sound.play(5,0,.57f);confirmAt=now+95;status.fetch_or(4);
 }}
 if(!alive(actor)||(!hold&&m==2))continue;
 bool selected=helper&&ptr(actor+1336)==helper;
 if(!hold&&!selected)continue;
 Vec v=position(actor);Point pixel{};
 if(!sane({v.x,v.y})||!isfinite(v.z))continue;
 if(!project(pc,v,&pixel)||!insideView(pixel,box,2)){
 if(isa(actor,L"HatredAICharacter")&&!isa(ptr(actor+896),L"HatredAICivilianController"))remember(actor,v,false);
 continue;}
 float diff=hypotf(pixel.x-mouse.x,pixel.y-mouse.y);

 Point delta{v.x-here.x,v.y-here.y};
 candidates.push_back({actor,pixel,delta,v,actor==locked?-2.f:selected?-1.f:diff});
 }
 seen.swap(fresh);
 sort(candidates.begin(),candidates.end(),[](auto& a,auto& b){return a.score<b.score;});
 Pick chosen{};
 projectedCount=int(candidates.size());
 // Keep the current widget first, but rotate the remaining work across frames.
 const size_t total=candidates.size();
 if(locked||resume>=total||(total&&candidates.front().vehicle))resume=0;
 const size_t budget=total<16?total:16;
 for(size_t j=0;j<budget;j++){
 auto& c=candidates[(resume+j)%total];
 alignas(16) unsigned char hit[128]={};
 if(!visible(car?car:me,&here,&c.where,3,hit,c.actor)){
 if(!stage)continue;
 // A board's bounds include its support. Check the upper panel separately.
 auto panel=c.where;
 float extent=get<float>(ptr(c.actor+352)+264);
 if(!(extent>1&&extent<400))continue;
 panel.z+=extent*.5f;
 Point px{};alignas(16) unsigned char panelHit[128]={};
 if(!project(pc,panel,&px)||!sane(px)||px.x<2||px.y<2||px.x>=box.right-2||px.y>=box.bottom-2||
 !visible(me,&here,&panel,3,panelHit,c.actor))continue;
 c.pixel=px;c.where=panel;
 }
 chosen=c;break;
 }
 outside=int(offscreen.size());
 bool panning=false;
 if(!chosen.actor&&!offscreen.empty()){
 sort(offscreen.begin(),offscreen.end(),[](auto& a,auto& b){return a.score<b.score;});
 int tries=0;
 for(auto& c:offscreen){
 if(++tries>8)break;
 alignas(16) unsigned char hit[128]={};
 if(!visible(car?car:me,&here,&c.where,3,hit,c.actor))continue;
 if(!panPoint(project,pc,here,c.where,box,c.pixel))continue;
 chosen=c;panning=true;break;
 }
 }
 if(!chosen.actor){
 if(total)resume=(resume+budget)%total;
 available=0;
 if(stage&&hold)check.result=candidates.empty()?CursorResult::empty:CursorResult::blocked;
 if(stage&&locked)status.fetch_or(32);
 if(!stage&&session.searching(hold,now))status.fetch_or(total?128:256);
 drop();return;
 }
 available=!panning;resume=0;
 if(stage)range.last=chosen.actor;
 if(hold){
 POINT pt{LONG(lround(chosen.pixel.x)),LONG(lround(chosen.pixel.y))};
 POINT client=pt;
 if(!ClientToScreen(h,&pt)||GetForegroundWindow()!=h||!actions::aimHeld()){drop();return;}
 HWND under=WindowFromPoint(pt);
 if(under!=h&&!IsChild(h,under)){check.result=CursorResult::window;drop();return;}
 viewportStatus=viewport.supported()?1:0;
 if(GetForegroundWindow()!=h||player.load()!=me||mode.load()!=2||!viewport.place(client,pt)){check.result=CursorResult::failed;drop();return;}
 {
 if(panning){
 if(locked)drop();
 panActor=chosen.actor;
 if(now>=panNotice){
 float yaw=get<float>(ptr(pc+984)+976);
 if(isfinite(yaw)){
 int hour=int(round((atan2f(chosen.delta.y,chosen.delta.x)*57.29578f-yaw)/30.f))%12;
 panHour=hour<=0?hour+12:hour;
 panRange=int(round(hypotf(chosen.delta.x,chosen.delta.y)/100));
 status.fetch_or(chosen.vehicle?32768:16384);panNotice=now+2400;
 }}
 return;
 }
 panActor=0;
 POINT actual{};
 if(!GetCursorPos(&actual)||!ScreenToClient(h,&actual)){check.result=CursorResult::failed;drop();return;}
 Point game=viewport.supported()?viewport.read():point(me+3768);
 check.verify(chosen.actor,chosen.pixel,{float(actual.x),float(actual.y)},game,now);
 if(check.result==CursorResult::failed){drop();return;}
 if(!viewport.supported()&&check.result!=CursorResult::matched&&GetForegroundWindow()==h&&actions::aimHeld())
 PostMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(client.x,client.y));
 }
 if(locked!=chosen.actor){acquisitions++;if(session.held)switches++;}
 session.acquired();
 locked=chosen.actor;status.fetch_or(8);
 // A Windows cursor move is not proof the game accepted that selection.
 bool aligned=gameConfirmed(car||stage||chosen.vehicle,check.result==CursorResult::matched,helper,(car||stage||chosen.vehicle)?0:ptr(chosen.actor+1336));
 if(car&&aligned&&lastActor!=chosen.actor)status.fetch_or(8192);
 if(!chosen.vehicle)announcedVehicle=0;
 if(aligned&&chosen.vehicle&&announcedVehicle!=chosen.actor){announcedVehicle=chosen.actor;status.fetch_or(4096);}
 if(!aligned){
 if(lastCue&&sound.voices[2]){sound.voices[2]->Stop();sound.voices[2]->FlushSourceBuffers();}
 lastCue=0;next=0;
 if(now-check.since>350)status.fetch_or(64);
 return;
 }
 }
 if(steady&&!stage)return;
 float reach=get<float>(me+4068);
 bool close=!car&&!stage&&!get<unsigned char>(me+3954)&&reach>0&&reach<2000&&
 hypotf(hypotf(chosen.delta.x,chosen.delta.y),chosen.where.z-here.z)<=reach;
 int clip=cue(true,close);
 if(lastActor!=chosen.actor||lastCue!=clip||now>=next){
 float yaw=get<float>(ptr(pc+984)+976);
 float pitch=cosf(angle(chosen.delta,yaw))<0?.77f:1.f;
 if(sound.play(clip,pan(chosen.delta,yaw),close?.46f:.63f,pitch))status.fetch_or(close?2:1);
 lastActor=chosen.actor;lastCue=clip;next=now+(close?350:550);
 }
 }
};
inline State state;
inline void CALLBACK update(HWND h,UINT,UINT_PTR,DWORD){
 if(GetCurrentThreadId()!=get<DWORD>(base+0x24f9ebc))return;
 static bool running=false;if(running)return;running=true;
 try{state.frame(h);}catch(...){state.signal(false);state.mode=0;state.status.fetch_or(16);}
 running=false;
}
inline bool install(HWND h){
 if(!h||GetWindowThreadProcessId(h,nullptr)!=get<DWORD>(base+0x24f9ebc))return false;
 if(state.window==h)return true;
 if(!SetTimer(h,0x48415441,15,update))return false;
 state.window=h;return true;
}
}


