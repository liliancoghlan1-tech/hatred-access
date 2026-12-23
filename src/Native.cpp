#include <windows.h>
#include <atomic>
#include <xaudio2.h>
#pragma comment(lib,"xaudio2.lib")
#pragma comment(lib,"ole32.lib")
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cassert>
#include <cstring>
using namespace std;
using P=uintptr_t;
P base,names,objects;
template<class T> T get(P a){
 if(a<65536)return {};
 __try{return *(volatile T*)a;}__except(EXCEPTION_EXECUTE_HANDLER){return {};}
}
P ptr(P a){return get<P>(a);}
P at(P array,int i){return ptr(ptr(array+8*(i>>14))+8*(i&16383));}
wstring fromNameIndex(int i){
 if(i<=0||i>=2097152)return {};
 P v=at(names,i);
 if(!v)return {};
 bool wide=get<int>(v)&1;
 wstring s;
 for(int k=0;k<100;k++){
 wchar_t c=wide?get<wchar_t>(v+16+k*2):get<unsigned char>(v+16+k);
 if(!c)break;s+=c;
 }return s;
}
wstring name(P o){return fromNameIndex(get<int>(o+24));}
wstring kind(P o){return name(ptr(o+16));}
wstring label(P w,int depth=0){
 if(!w||depth>5)return {};
 auto type=kind(w);
 if(type==L"TextBlock"){
 P str=ptr(w+288);int n=get<int>(str+8);P data=ptr(str);
 if(n<2||n>250||!data)return {};
 wstring out;
 for(int i=0;i<n-1;i++){auto c=get<wchar_t>(data+i*2);if(!c)return {};out+=c;}
 return out;
 }
 if(type==L"Button"||type==L"Overlay"||type==L"HorizontalBox"||type==L"ScaleBox"||type==L"SizeBox"||type==L"Border"||type==L"CanvasPanel"||type==L"VerticalBox"){
 int n=get<int>(w+288);
 if(n>0&&n<=32)for(int j=0;j<n;j++){
 auto text=label(ptr(ptr(ptr(w+280)+8*j)+48),depth+1);
 if(!text.empty())return text;}
 }
 return {};
}
#include "Options.h"
#include "Bindings.h"
wstring specialButton(const wstring& screen,const wstring& id){
 if(screen==L"L07_Panel_C"){
 if(id.size()==5&&id.substr(1)==L"_key"&&id[0]>=L'1'&&id[0]<=L'9')return L"Keypad. "+id.substr(0,1);
 return L"Keypad";
 }
 if(screen!=L"MainPlayLevel_Scaled_C")return {};
 static const pair<const wchar_t*,const wchar_t*> levels[]={
 {L"btn_Home",L"Home"},{L"btn_ArmyBase",L"Military Base"},{L"btn_Downtown",L"Downtown"},
 {L"btn_Marina",L"Marina"},{L"btn_Sewers",L"Sewers"},{L"btn_PowerPlant",L"Power Plant"},
 {L"btn_Train",L"Train"},{L"btn_TrainStation",L"Train Station"},{L"btn_TruckStop",L"Truck Stop"},
 {L"btn_Back",L"Back"},{L"btn_None",L"Play level"}};
 for(auto& row:levels)if(id==row.first)return row.second;
 return {};
}
#include "ExtraMenus.h"
#include "MapKeys.h"
wstring selection(P w){ if(auto t=extraSelection(w);!t.empty())return t;
 if(kind(w)==L"dlg_ChangeKeyBindings_C"){
 auto text=widgetText(w,L"txt_DialogText");return text.empty()?L"Change key binding":text;
 }
 int n=get<int>(w+520),i=get<int>(w+544);
 if(n<=0||n>256||i<0||i>=n)return {};
 auto b=ptr(ptr(w+512)+i*8);
 if(!b)return {};
 if(auto text=specialButton(kind(w),name(b));!text.empty())return text;
 if(kind(b)==L"KeyBindingRow_C")return binding(b,i);
 auto text=label(b);if(!text.empty())return text;
 auto s=name(b);if(s.find(L"btn_")==0)s.erase(0,4);
 if(s==L"Mods")return L"User content";
 if(s==L"Survival")return L"Survival mode";
 wstring out;
 for(auto c:s){if(c==L'_')c=L' ';if(c>=L'A'&&c<=L'Z'&&!out.empty()&&out.back()!=L' ')out+=L' ';out+=c;}
 return out;
}
bool menu(P w){
 if(!w||(get<int>(w+8)&0x30))return false;
 
 auto k=kind(w);
 if(!extraTitle(k).empty())return displayed(w); if(k==L"dlg_ChangeKeyBindings_C")return true; if(k==L"L07_Panel_C"||k==L"MainPlayLevel_Scaled_C")return displayed(w); if(k.empty()||(k[0]!=L'M'&&k[0]!=L'P'))return false; auto v=get<unsigned char>(w+161);if(v==1||v==2)return false;return k==L"PauseMenu_Scaled_C"||k==L"MainMenu_Scaled_C"||k==L"MainDifficulty_Scaled_C"||k.find(L"MainOptions")==0;
}

#include "Controller.h"
#include "Gameplay.h"
#ifndef TEST
DWORD WINAPI run(void* module){
 wchar_t path[MAX_PATH]={};GetModuleFileNameW((HMODULE)module,path,MAX_PATH);
 wstring dir(path);dir.resize(dir.find_last_of(L"\\")+1);
 wofstream log(dir+L"NativeMenu.log",ios::app);
 base=(P)GetModuleHandleW(nullptr);
 auto voice=LoadLibraryW((dir+L"nvdaControllerClient64.dll").c_str());
 auto say=(int(WINAPI*)(const wchar_t*))GetProcAddress(voice,"nvdaController_speakText");
 if(!say||get<unsigned>(base+0x3cc900)!=0x28ec8348||get<unsigned>(base+0x46d6c0)!=0x28ec8348){log<<L"Unsupported build or missing NVDA client"<<endl;return 0;}
 log<<L"Controller input "<<(pad::install(base)?L"ready":L"unavailable")<<endl;
 objects=base+0x25258b0;
 vector<int> widgets;wstring last;ULONGLONG scan=0;bool held=false;wstring diagnostic;
 play::actions::load(dir);
 log<<L"Saved bindings Aim "<<play::actions::saved.aim<<L" Execute "<<play::actions::saved.execute<<endl;
 play::Reader gameplay;log<<L"Native viewport reader loaded with Survival key events"<<endl;
 for(;;){
 Sleep(35);DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
 bool active=pid==GetCurrentProcessId(); if(!active){pad::poll(pad::Outside,log);last.clear();if(GetTickCount64()<scan)continue;}
 names=ptr(base+0x2515208);int n=get<int>(objects+4096);
 if(!names||n<1||n>8388608)continue;
 bool down=active&&((GetAsyncKeyState('M')<0&&GetAsyncKeyState(VK_CONTROL)>=0&&GetAsyncKeyState(VK_MENU)>=0)||(GetAsyncKeyState(VK_CONTROL)<0&&GetAsyncKeyState(VK_SHIFT)<0&&GetAsyncKeyState('R')<0));
 bool repeat=down&&!held;held=down;
 if(GetTickCount64()>=scan||repeat){
 static int lastView=-1;
 P local=ptr(ptr(ptr(ptr(base+0x25f8b08)+368)+56));
 play::assist::Viewport v{ptr(ptr(local+88)+168)};
 if(v.view&&int(v.supported())!=lastView){lastView=v.supported();log<<L"Native viewport verified "<<lastView<<endl;}
 widgets.clear();wstring info=active?L"foreground ":L"background ";info+=name(at(objects,1))+L" ";
 for(int i=n-1;i>=0;i--){
 P o=at(objects,i);
 if(!o||get<int>(o+12)!=i)continue;
 if(menu(o)){
 int count=kind(o)==L"Survival_MapSelection_C"?0:get<int>(o+520);
 info+=kind(o)+(displayed(o)?L" mounted ":L" detached ")+to_wstring(count)+L" focus "+to_wstring(get<int>(o+544))+L" ";
 if(kind(o)==L"dlg_ChangeKeyBindings_C"||kind(o)==L"L07_Panel_C"||kind(o)==L"MainPlayLevel_Scaled_C"){widgets.insert(widgets.begin(),i);}else if(!extraTitle(kind(o)).empty()||(count>0&&count<=256)){
 widgets.push_back(i);
 for(int j=0;j<count&&count<=256;j++) info+=name(ptr(ptr(o+512)+8*j))+L"#"+to_wstring(get<int>(ptr(ptr(o+512)+8*j)+28))+L" ";
 }
 }
 }
 if(info!=diagnostic){log<<GetTickCount64()<<L" objects "<<n<<L" "<<info<<endl;diagnostic=info;}
 scan=GetTickCount64()+900;
 }
 wstring current;P chosen=0;static P lastChosen=0;
 for(auto i:widgets){
 auto w=at(objects,i);if(!menu(w)||!displayed(w))continue;
 auto s=selection(w);
 if(s.empty()&&kind(w)==L"L07_Panel_C")s=L"Keypad";
 if(s.empty()&&kind(w)==L"MainPlayLevel_Scaled_C")s=L"Play level";
 if(s.empty())continue;
 chosen=w;current=s;
 if(kind(w).find(L"MainOptions")==0){
 auto value=optionValue(w);if(!value.empty())current+=L", "+value;
 }
 if(kind(w)!=L"MainMenu_Scaled_C")break;
 }
 auto screen=!active?pad::Outside:!chosen?pad::Gameplay:kind(chosen)==L"Survival_MapSelection_C"?pad::Survival:pad::MenuScreen;
 auto controller=pad::poll(screen,log);
 if(controller.menu==pad::Repeat)repeat=true;
 int mapKey=0;
 switch(controller.menu){
 case pad::Up:mapKey=VK_UP;break;
 case pad::Down:mapKey=VK_DOWN;break;
 case pad::Left:mapKey=VK_LEFT;break;
 case pad::Right:mapKey=VK_RIGHT;break;
 case pad::Confirm:mapKey=VK_RETURN;break;
 case pad::Back:mapKey=VK_ESCAPE;break;
 default:break;
 }
 static MapKeys maps;if(auto t=maps.poll(chosen,active,mapKey);!t.empty())current=t;
 auto notice=rebinding::poll(chosen,active,scan,log,controller.menu==pad::Rebind);
 if(!notice.empty()){say(notice.c_str());log<<notice<<endl;}
 auto message=gameplay.update(active,chosen!=0,log,controller);
 if(active&&!message.empty()){auto result=say(message.c_str());log<<GetTickCount64()<<L" Gameplay NVDA "<<result<<L" "<<message<<endl;}
 if(!active){static wstring previous;if(previous!=current){log<<L"Background selection "<<current<<endl;previous=current;}continue;}
 if(!current.empty()&&(repeat||chosen!=lastChosen||current!=last)){
 auto rc=say(current.c_str());log<<GetTickCount64()<<L" NVDA "<<rc<<L" "<<current<<endl;
 }else if(repeat&&current.empty()&&!gameplay.previous)say(L"No supported menu selection");
 last=current;lastChosen=chosen;
 }
}
extern "C" __declspec(dllexport) void NativeMenu(){}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){auto t=CreateThread(nullptr,0,run,dll,0,nullptr);if(t)CloseHandle(t);}
 return TRUE;
}
#else
#include <iostream>
int main(){
 {
 pad::Pad controller;
 XINPUT_STATE input{};
 auto frame=[&](WORD buttons,pad::Screen screen=pad::Gameplay,BYTE lt=0,BYTE rt=0){
  static ULONGLONG time=0;
  input.Gamepad={buttons,lt,rt,0,0,0,0};
  return controller.filter(input,screen,time+=20);
 };
 assert(!frame(0).normal);
 frame(pad::cross);assert(input.Gamepad.wButtons==pad::cross);
 frame(0);frame(pad::l1);assert(!input.Gamepad.wButtons);
 frame(0);assert(input.Gamepad.wButtons==pad::l1);
 frame(0);assert(!input.Gamepad.wButtons);
 for(auto binding:pad::primary){
  frame(pad::l1);
  auto chord=frame(pad::l1|binding.button);
  assert((binding.alternate?chord.alternate:chord.normal)==binding.action);
  assert(!input.Gamepad.wButtons);
  auto held=frame(pad::l1|binding.button);
  assert(!(held.normal|held.alternate));
  frame(binding.button);assert(!input.Gamepad.wButtons);
  frame(0);frame(binding.button);assert(input.Gamepad.wButtons==binding.button);
  frame(0);
 }
 for(auto binding:pad::secondary){
  WORD button=binding.button&~pad::r2;
  BYTE rt=binding.button==pad::r2?255:0;
  frame(pad::l1,pad::Gameplay,255);
  auto chord=frame(pad::l1|button,pad::Gameplay,255,rt);
  assert((binding.alternate?chord.alternate:chord.normal)==binding.action);
  assert(!input.Gamepad.wButtons&&!input.Gamepad.bLeftTrigger&&!input.Gamepad.bRightTrigger);
  frame(button,pad::Gameplay,255,rt);
  assert(!input.Gamepad.wButtons&&!input.Gamepad.bLeftTrigger&&!input.Gamepad.bRightTrigger);
  frame(0);
 }
 assert(frame(pad::up,pad::Survival).menu==pad::Up&&!input.Gamepad.wButtons);
 assert(frame(pad::up,pad::Survival).menu==pad::None);
 frame(0,pad::Survival);
 assert(frame(pad::circle,pad::Survival).menu==pad::Back&&!input.Gamepad.wButtons);
 frame(0,pad::MenuScreen);frame(pad::l1,pad::MenuScreen);
 assert(frame(pad::l1|pad::triangle,pad::MenuScreen).menu==pad::Repeat);
 assert(frame(pad::l1|pad::cross,pad::MenuScreen).menu==pad::Rebind);
 frame(pad::l1|pad::cross,pad::Outside);assert(!input.Gamepad.wButtons);
 assert(!frame(pad::l1|pad::triangle).normal&&!input.Gamepad.wButtons);
 frame(pad::triangle);assert(!input.Gamepad.wButtons);
 frame(0);frame(pad::triangle);assert(input.Gamepad.wButtons==pad::triangle);
 cout<<"Passed controller bindings, modifier release, Survival navigation and focus tests\n";
 }
 P pool[16]={},chunk=(P)pool;names=(P)&chunk;
 struct Entry{P a,b;char s[48];} entries[]={{},{0,0,"btn_NewGame"},{0,0,"btn_Options"},{0,0,"Button"},{0,0,"TextBlock"},{0,0,"MainMenu_Scaled_C"},{0,0,"KeyBindingRow_C"},{0,0,"txt_ActionName2"},{0,0,"txt_KeyName"},{0,0,"HatredDoor"}};
 for(int i=1;i<=9;i++)pool[i]=(P)&entries[i];
 P w[72]={},a[140]={},b[140]={},buttons[]={(P)a,(P)b},cls[6]={},tc[6]={},mc[6]={};
 mc[3]=5;w[2]=(P)mc;w[64]=(P)buttons;w[65]=2;a[3]=1;b[3]=2;
 assert(menu((P)w));assert(selection((P)w)==L"New Game");
 w[68]=1;assert(selection((P)w)==L"Options");
 w[68]=2;assert(selection((P)w).empty());w[68]=0;
 P slot[7]={},sl=(P)slot,text[70]={},str[]={(P)L"Actual label",13};
 a[2]=(P)cls;cls[3]=3;a[35]=(P)&sl;a[36]=1;slot[6]=(P)text;text[2]=(P)tc;tc[3]=4;text[36]=(P)str;
 assert(selection((P)w)==L"Actual label");
 P row[80]={},rowClass[12]={},tree[8]={},key[70]={},keystr[]={(P)L"W",2},children[]={(P)text,(P)key};
 rowClass[3]=6;row[2]=(P)rowClass;row[48]=(P)tree;tree[6]=(P)children;tree[7]=2;
 text[3]=7;key[3]=8;key[2]=(P)tc;key[36]=(P)keystr;buttons[0]=(P)row;
 assert(selection((P)w)==L"Actual label, W");buttons[0]=(P)a;
 cout<<"Passed binding action and key test"<<endl;
 ((char*)w)[161]=2;assert(!menu((P)w));
 P ref[3]={};w[60]=(P)w;w[61]=(P)ref;ref[1]=1;assert(displayed((P)w));ref[1]=0;assert(!displayed((P)w));
 assert(MapKeys::next(0,VK_UP)==4&&MapKeys::next(4,VK_DOWN)==0&&MapKeys::next(3,VK_RIGHT)==3); Entry more[]={{0,0,"Survival_MapSelection_C"},{0,0,"Mod_MainMenu_Scaled_C"},{0,0,"btn_Map"},{0,0,"btn_TC"}};
 for(int j=0;j<4;j++)pool[10+j]=(P)&more[j];
 P extraClass[12]={};extraClass[3]=10;w[2]=(P)extraClass;
 assert(!menu((P)w));ref[1]=1;assert(menu((P)w));
 a[3]=3ull|(643ull<<32);b[3]=3ull|(938ull<<32);
 assert(selection((P)w)==L"Survival. Choose map. Previous map");
 w[68]=1;assert(selection((P)w)==L"Survival. Choose map. Previous music type");
 extraClass[3]=11;a[3]=12;b[3]=13;
 assert(selection((P)w)==L"User content. Total conversion");
 w[68]=0;assert(selection((P)w)==L"User content. Map packs");
 w[2]=(P)mc;a[3]=1;b[3]=2;ref[1]=0;
 cout<<"Passed Survival and User Content navigation tests"<<endl;
 P values[]={(P)L"No",3ull|(3ull<<32),(P)L"Yes",4ull|(4ull<<32)},arr[]={(P)values,2};
 assert(itemValue((P)arr,0,L"StrProperty")==L"No");assert(itemValue((P)arr,1,L"StrProperty")==L"Yes");assert(itemValue((P)arr,2,L"StrProperty").empty());
 float slide[72]={};slide[70]=0.625f;assert(sliderValue((P)slide)==L"63 percent");
 using namespace play;
 {
 for(int d=1;d<=9;d++)assert(specialButton(L"L07_Panel_C",to_wstring(d)+L"_key")==L"Keypad. "+to_wstring(d));
 assert(specialButton(L"MainPlayLevel_Scaled_C",L"btn_ArmyBase")==L"Military Base");
 assert(specialButton(L"MainPlayLevel_Scaled_C",L"btn_PowerPlant")==L"Power Plant");
 using namespace scan::plant;
 assert(controlGoal(false,0,true,{-200,4500})&&controlGoal(true,40,false,{-200,4500}));
 assert(!controlGoal(false,40,false,{-200,4500})&&!controlGoal(false,0,true,{-4000,2450}));
 for(Point p:vector<Point>{{-4012,2444},{-3846,2768},{-3572,2501}}){
 Trip t;t.begin(2,p,1);assert(t.room==1&&t.step==Back);
 }
 assert(extraTitle(L"Survival_CharacterSelection_C").size()&&extraTitle(L"Mod_MapBrowser_Scaled_C")==L"Map packs"&&extraTitle(L"MainMenu_Scaled_C").empty()); Control replay;assert(replay.target({-166,3954}).y>4100);
 assert(replay.retryFrom({-160,4140}));assert(replay.target({-160,4140}).x>-160);
 assert(replay.retryFrom({-123,4140}));assert(replay.retryFrom({-193,4140}));
 assert(replay.target({-165,3980}).x==-460);assert(!replay.retryFrom({-200,3980}));
 Control ctrl;ctrl.target({-165,3900});assert(ctrl.index==0);
 for(int i=0;i<4;i++){ctrl.target(ctrl.path[i]);assert(ctrl.index==i+1);}
 cout<<"Passed keypad, level selection and control room step tests"<<endl;
 }
 {
 using namespace scan::plant;
 Trip t;t.begin(0,{1090,4568},1);
 t.next({1216,4609},true,false,true,100);assert(t.step==Wait);
 t.next({1216,4609},true,false,true,3300);assert(t.step==Reenter);
 t.next({1487,4610},true,false,true,5500);assert(t.step==Centre);
 t.next({1244,4620},true,false,false,7500);assert(t.step==Wait);
 t.next({1244,4620},true,true,false,19500);assert(t.step==Lane);
 for(int j=0;j<=6;j++)t.next(rooms[0].lane(j),true,true,false,20000+j);
 assert(t.step==Done);
 t.begin(1,{489,4420},1);assert(t.room==0&&t.step==Back);
 for(int j=6;j>=0;j--)t.next(rooms[0].lane(j),true,true,false,100-j);
 assert(t.step==ReturnCentre);
 t.next(rooms[0].center,true,false,false,200);assert(t.step==ReturnWait);
 t.next(rooms[0].center,true,false,true,13000);assert(t.step==Leave);
 t.next({1495,4615},true,false,true,13500);assert(t.step==Panel&&t.room==1);
 t.begin(1,{-3394,2441},1);
 auto entry=t.next({-3394,2441},true,false,true,100);
 assert(t.step==scan::plant::Entry&&entry.x==-3010&&entry.y==2635);
 t.next({-3276,2480},true,false,true,200);assert(t.step==scan::plant::Entry);
 t.next(entry,true,false,true,300);assert(t.step==Centre);
 t.next({-3272,2635},true,false,false,400);assert(t.step==Wait);
 t.next({-3272,2635},true,true,false,12000);assert(t.step==Lane);
 t.begin(2,{-4012,2438},1);assert(t.room==1&&t.step==Back);
 for(int j=6;j>=0;j--)t.next(rooms[1].lane(j),true,true,false,100-j);
 t.next(rooms[1].center,true,false,false,200);assert(t.step==ReturnWait);
 t.next(rooms[1].center,true,false,true,13000);assert(t.step==Leave);
 t.next({-3010,2635},true,false,true,14000);assert(t.step==Done);
 assert(insideRoom({-3010,2635})==-1);
 alignas(8) unsigned char quest[160]={};quest[96]=39;quest[120]=1;quest[124]=1;
 assert(questName((P)quest)==L"Both reactors");
 cout<<"Passed control room return and completed reactor speech tests"<<endl;
 cout<<"Passed chamber entry, re-entry, waiting, arrival and return tests"<<endl;
 }
 {
 Point g{-1244,-696};float h=171;
 assert(army::approach({-1242,-566},g,h)==1&&g.y==-955&&h==102);
 g={-1244,-696};assert(army::approach({-1208,-955},g,h)==2&&g.y==-750);
 g={-1244,-696};assert(army::approach({-1208,-848},g,h)==2);
 g={-928,-7341};assert(!army::approach({-1208,-848},g,h));
 cout<<"Passed armoury outside, approach, doorway and unrelated marker tests"<<endl;
 }
 {
 army::Choice c;wstring arrow=L"t_hud_locationarrow_01_b";
 c.consider({930,-3595},280,true,L"t_hud_sidequest_statue_01");
 c.consider({-928,-7341},217,false,arrow);
 assert(!c.usable(33));
 c.consider({-1244,-696},171,true,arrow);
 assert(c.usable(33)&&!c.usable(35)&&!c.usable(34));
 c.consider({-928,-7341},217,true,arrow);assert(!c.usable(33)&&!c.usable(35));
 c={};c.consider({-928,-7341},217,true,arrow);assert(c.usable(35)&&!c.usable(33));
 assert(army::labelFor(L"t_hud_sidequest_gun_deal_01",{-2173,-2150})==L"Side mission. Shooting range");
 scan::Scanner s;assert(s.objective({1,33,{-1244,-696},171,true},true,10)==L"Walking to the C4 objective");
 s.objective({2,35,{-928,-7341},217,true},false,30);assert(!s.autoWalk);
 cout<<"Passed Military Base main and side marker tests"<<endl;
 }
 {
 alignas(16) unsigned char data[2100]={};P p=(P)data;
 immunity::Guard g;data[316]=58;
 auto& hp=*reinterpret_cast<float*>(data+1412);hp=800;
 *reinterpret_cast<float*>(data+2044)=1000;
 g.apply(p,true);assert(data[316]==56&&hp==800);
 hp=500;g.apply(p,true);assert(hp==800);
 hp=950;g.apply(p,true);hp=200;g.apply(p,true);assert(hp==950);
 data[316]|=64;g.apply(p,false);assert(data[316]==122);
 hp=150;g.apply(p,false);assert(hp==150);
 data[316]=56;g.apply(p,true);hp=0;g.apply(p,true);g.apply(p,false);assert(data[316]==56&&hp==0);
 actions::Mapping m;m.add(L"Test",L"U",false);assert(m.uTaken);
 cout<<"Passed invincibility flag, recovery, release and binding tests"<<endl;
 }
 {
 ground::Grid grid({-1063.416f,-10408.086f});
 assert(grid.plan({0,0},45).empty());
 ifstream input("base_ground.txt");
 if(input){
 Mesh::Poly poly;
 while(input>>poly.n>>poly.z){
 assert(poly.n>=3&&poly.n<=6);
 for(int j=0;j<poly.n;j++)input>>poly.v[j].x>>poly.v[j].y;
 grid.paint(poly,103);
 }
 for(Point target:vector<Point>{{-2164,-3692},{930,-3595},{-2173,-2150},{-1244,-696}}){
 auto path=grid.plan(target,45);
 assert(!path.empty()&&distance(path.back(),target)<distance(grid.origin,target)-2000);
 float initial=fabs(remainderf(angle({path.front().x-grid.origin.x,path.front().y-grid.origin.y},45),6.2831853f));
 assert(initial<.6f&&Driving::pedals(0,0,true,initial,distance(grid.origin,path.front()),false)==1);
 cout<<"ground start "<<int(grid.space[grid.start])<<" points "<<path.size()<<" gap "<<(path.empty()?-1:distance(path.back(),target));
 for(auto v:path)cout<<" ("<<int(v.x)<<","<<int(v.y)<<")";
 cout<<endl;
 }}
 }
 {
 damage::Queue queue;damage::Sample s{123,100,5000,100,0,0};queue.push(s);queue.push(s);
 damage::Sample copy;assert(queue.pop(copy)&&!queue.pop(copy));
 damage::Monitor monitor;wostringstream journal;
 assert(monitor.accept(s,5000,journal).empty());
 s.vest=0;s.ms=250;assert(monitor.accept(s,5000,journal)==L"Armour gone");
 s.bullet=true;s.amount=90;
 for(int i=1;i<=12;i++){
 s.hp-=90;s.hitTime+=.1f;s.ms+=95;
 auto alert=monitor.accept(s,5000,journal);
 assert(i==12?alert==L"Rapid health loss. Bullet damage":alert.empty());
 }
 s.hp=3000;s.ms+=100;s.hitTime+=.1f;
 assert(monitor.accept(s,5000,journal).empty()&&monitor.summary()==L"Bullet damage. Some damage unclassified");
 s.ms+=6500;s.hp=0;s.amount=3000;s.hitTime+=6.5f;
 assert(monitor.accept(s,5000,journal)==L"Last six seconds. Bullet damage");
 s.hp=5000;monitor.accept(s,5000,journal);assert(monitor.recent.empty());
 s.bullet=false;assert(damage::classify(s,L"Burning")==damage::Fire);
 cout<<"Passed damage sampling, armour loss, rapid hits, mixed sources, expiry and respawn tests"<<endl;
 }
 {
 struct FakeGame {
 bool accept;
 bool supported(){return true;}
 bool resolve(P,int,float,P,P){return accept;}
 void regen(P p,float f){auto& hp=*(float*)(p+1412);hp=(std::min)(100.f,hp+100*f);}
 void notify(P,float amount){assert(amount==10);}
 };
 alignas(8) unsigned char target[3800]{},heroState[5000]{},instance[400]{};
 P actor=(P)target,pawn=(P)heroState;
 *(P*)(actor+1344)=pawn;*(float*)(actor+1384)=1;*(float*)(actor+1408)=10;*(float*)(actor+1412)=20;
 *(P*)(pawn+3816)=(P)instance;*(float*)(pawn+3880)=.3f;*(float*)(pawn+1412)=90;*(float*)(pawn+2044)=100;
 assert(!remote::finish(actor,1,pawn,9,11,FakeGame{true}));
 remote::enabled=true;
 assert(!remote::finish(actor,1,pawn,9,11,FakeGame{false})&&target[3693]==0&&get<float>(pawn+1412)==90);
 assert(remote::finish(actor,2,pawn,9,11,FakeGame{true})&&get<float>(pawn+1412)==100);
 assert(!remote::finish(actor,2,pawn,9,11,FakeGame{true})&&remote::restored==10&&remote::completed==1);
 remote::enabled=false;
 cout<<"Passed simulated remote completion, rejected action and capped recovery tests"<<endl;
 remote::History history;history.begin(15,1);
 assert(history.claim(50,2)&&!history.claim(50,2)&&history.claim(50,3));
 history.begin(15,2);assert(history.claim(50,2));
 assert(remote::validReward(50,100,.25f)&&!remote::validReward(0,100,.2f)&&!remote::validReward(10,100,2));
 alignas(8) unsigned char person[1500]{},source[500]{};
 *(P*)(person+1344)=(P)source;*(float*)(person+1384)=10;*(float*)(person+1408)=88;
 assert(!remote::credited((P)person,10,20,89));*(P*)(source+136)=10;
 assert(remote::credited((P)person,10,20,89)&&!remote::credited((P)person,10,20,99));
 vector<shelter::Spot> spots;
 assert(shelter::consider(spots,{{200,0},0}, {0,0},0));
 assert(!shelter::consider(spots,{{202,0},0},{0,0},0)&&!shelter::consider(spots,{{400,0},100},{0,0},0));
 scan::Scanner sc;sc.toCover(spots.front(),false,5);assert(sc.cover&&sc.guiding&&!sc.autoWalk);
 sc.toCover(spots.front(),true,8);assert(sc.cover&&sc.autoWalk);sc.stop();assert(!sc.cover&&!sc.guiding);
 actions::Mapping bind;bind.add(L"Use",L"C",false);bind.add(L"Run",L"Z",false);assert(bind.cTaken&&bind.zTaken);
 cout<<"Passed remote credit, reward bounds, repeat prevention and cover controls"<<endl;
 }
 {
 roads::Vec raw[]={{0,0,0},{1500,0,0},{1500,1700,0},{2300,2100,10}};
 roads::Route r;
 assert(roads::decode({raw,4,4},raw[3],r.path)&&r.path.size()==3);
 assert(r.path.back().x==1500&&r.path.back().y==1700);
 assert(!roads::decode({raw,1,4},raw[0],r.path)&&!roads::decode({raw,4,3},raw[3],r.path));
 r.advance({0,0});assert(r.index==1&&r.bend({0,0})>1.5f);
 assert(!r.off({700,40})&&r.off({700,800}));
 r.advance({1410,35});assert(r.index==2&&r.bend({1410,35})==0);
 roads::Reply a;auto token=roads::submit(1,{2,3},4);
 assert(!roads::receive(token,a));roads::process(0,0,0);
 assert(roads::receive(token,a)&&a.result!=0);
 cout<<"Passed car route endpoints, turns, drift and unavailable map tests"<<endl;
 }
 {
 assert(traffic::desired(2,true,false)==1&&traffic::desired(1,false,true)==2);
 assert(traffic::desired(0,true,false)==0&&traffic::desired(1,false,false)==1);
 assert(traffic::desired(2,false,false)==2);
 cout<<"Passed vehicle channel change and restoration tests"<<endl;
 scan::Scanner testWalk;
 assert(!testWalk.circling({0,0},10)&&testWalk.circling({15,15},3500));
 assert(!testWalk.circling({300,0},3600));
 scan::LocalPath grid;grid.remember({0,0},{500,0},2);assert(grid.plan({0,0},{500,0}));
 assert(grid.path.front().x<=0&&grid.path.size()>9);
 assert(traffic::steering({0,0},{100,0},0,false)==0);
 assert(traffic::steering({0,0},{0,100},0,false)==2);
 assert(traffic::steering({0,0},{0,100},0,true)==8);
 assert(traffic::steering({0,0},{100,0},90,false)==8);
 alignas(8) unsigned char car[1600]={};car[1554]=1;*(float*)(car+968)=100;
 assert(traffic::available((P)car));car[1392]=1;assert(!traffic::available((P)car));
 *(float*)(car+280)=*(float*)(car+284)=.70710678f;assert(fabs(traffic::heading((P)car)-90)<.01f);
 cout<<"Passed circling, wider obstacle, vehicle availability, heading and steering tests"<<endl;
 }
 {
 scan::Scanner sc;scan::Objective o{123,4,{300,0},0,true};
 assert(!sc.objective({},true,1).empty()&&!sc.guiding);
 sc.objective(o,true,2);assert(sc.mission&&sc.autoWalk&&sc.guiding);
 assert(sc.objective(o,false,3).empty()&&sc.mission);
 sc.objective(o,true,4);assert(!sc.mission&&!sc.autoWalk);
 sc.objective(o,true,5);o.quest++;sc.objective(o,false,6);assert(!sc.guiding);
 sc.objective(o,true,7);o.available=false;sc.objective(o,false,8);assert(!sc.mission);
 cout<<"Passed objective walk toggle, mission change and missing marker tests"<<endl;
 }
 alignas(8) unsigned char hudTest[1856]{},qTest[192]{},gun[1240]{};
 P testList[]={(P)qTest};*(P*)(hudTest+1728)=(P)testList;*(int*)(hudTest+1736)=1;
 assert(sideMissions((P)hudTest).size()==1);qTest[124]=1;assert(sideMissions((P)hudTest).empty());
 *(int*)(hudTest+1736)=65;assert(sideMissions((P)hudTest).empty());
 gun[888]=1;gun[852]=5;assert(access::loose((P)gun));gun[864]=1;assert(!access::loose((P)gun));
 {
 alignas(8) unsigned char storage[1440]{},hero[2400]{};
 P box=(P)storage,player=(P)hero;
 storage[1225]=1;storage[1424]=20;storage[1412]=1;
 assert(!access::stocked(box));
 storage[1332]=20;
 assert(access::stocked(box));storage[1096]=1;assert(!access::stocked(box));
 storage[1096]=0;storage[1224]=1;assert(!access::stocked(box));storage[1224]=0;
 hero[2180]=30;hero[1432]=20;
 auto simulate=[](P b,P p){assert(get<int>(b+1332)==20);*(int*)(p+1432)=30;return true;};
 assert(access::takeBox(player,box,simulate)==10);
 assert(access::takeBox(player,box,simulate)==0);
 hero[1432]=0;assert(access::takeBox(player,box,[](P,P){return false;})==0);
 assert(access::takeBox(player,box,[](P,P){return true;})==0);
 cout<<"Passed box stock, full reserve, partial transfer and rejection tests"<<endl;
 }
 cout<<"Passed side mission and dropped item filters"<<endl;
 assert(clockFace({100,0},0)==L"12 o'clock"&&clockFace({0,100},0)==L"3 o'clock");
 assert(clockFace({100,0},90)==L"9 o'clock"&&clockFace({-100,0},0)==L"6 o'clock");
 assert(pan({0,100},0)>.9f&&pan({0,-100},0)<-.9f&&pan({0,0},0)==0);
 Sound probe;assert(probe.init());assert(probe.play(0,-.8f,0)&&probe.play(2,.8f,0));
 assist::AimPulse testPulse;
 assert(!assist::tracedPerson(1,0));
 assert(testPulse.update(probe,true,0)&&testPulse.update(probe,true,0)&&testPulse.starts==1);
 assert(probe.play(5,0,0));Sleep(365);
 XAUDIO2_VOICE_STATE audioState{};
 probe.voices[4]->GetState(&audioState);
 assert(audioState.BuffersQueued==1&&audioState.SamplesPlayed>7200);
 assert(testPulse.update(probe,false));Sleep(40);
 probe.voices[4]->GetState(&audioState);assert(audioState.BuffersQueued==0);
 assert(testPulse.update(probe,true,0)&&testPulse.starts==2&&testPulse.update(probe,false));
 cout<<"Passed silent aim loop, separate hit audio, stop and restart tests"<<endl;
 cout<<"Passed silent audio submission, pan and cursor tests"<<endl;
 assert(assist::tutorial::boardName(L"sm_en_arm_Target_01_02"));
 assert(assist::tutorial::boardName(L"sm_en_arm_Target_01"));
 assert(assist::tutorial::boardName(L"sm_en_arm_Target_01_03"));
 assert(assist::tutorial::boardName(L"sm_en_arm_Target_01_04"));
 assert(!assist::tutorial::boardName(L"TargetPoint")&&!assist::tutorial::boardName(L"sm_en_arm_Target_010"));
 assist::tutorial::Range rangeTest;rangeTest.last=77;assert(!rangeTest.progress(3));assert(rangeTest.progress(2));assert(!rangeTest.progress(2));assert(rangeTest.finished.size()==1);
 assert(!rangeTest.progress(3)&&rangeTest.finished.empty());
 P board[110]={},rootBoard[64]={};board[44]=(P)rootBoard;board[16]=0x4000;rootBoard[29]=32;
 assert(assist::tutorial::active((P)board));board[16]|=1;assert(!assist::tutorial::active((P)board));
 board[16]=0x4000;rootBoard[29]=96;assert(!assist::tutorial::active((P)board));
 cout<<"Passed tutorial prop filtering, hidden state and counter tests"<<endl;
 assist::CursorCheck ck;ck.begin(true);
 ck.verify(77,{300,400},{300,400},{0,0},10);assert(ck.result==assist::CursorResult::pressed);
 ck.verify(77,{300,400},{300,400},{0,0},500);assert(ck.result==assist::CursorResult::moved);
 ck.verify(77,{300,400},{300,400},{299,399},550);assert(ck.result==assist::CursorResult::matched);
 ck.verify(77,{300,400},{100,100},{300,400},600);assert(ck.result==assist::CursorResult::failed);
 ck.begin(false);assert(ck.result==assist::CursorResult::released);
 cout<<"Passed separate Windows and game cursor feedback checks"<<endl;
 actions::load(L"TestBuild/Hatred/Hatred/Binaries/Win64/");
 cout<<"Saved Aim "<<actions::saved.aim<<" Execute "<<actions::saved.execute<<endl;
 assert(!assist::gameConfirmed(false,true,0,0)&&!assist::gameConfirmed(false,true,5,7));
 assert(assist::gameConfirmed(false,false,5,5)&&assist::gameConfirmed(true,true,0,0));
 assert(!assist::gameConfirmed(true,false,5,5));
 actions::Mapping testMap;testMap.add(L"Aim",L"RightMouseButton",false);assert(testMap.aim==VK_RBUTTON);
 testMap.add(L"Aim",L"Gamepad_LeftTrigger",false);assert(testMap.aim==VK_RBUTTON);
 actions::PromptEdge prompt;assert(!prompt.ready(true,100)&&prompt.ready(true,190)&&!prompt.ready(true,900));
 assert(!prompt.ready(false,950)&&!prompt.ready(false,1400)&&!prompt.ready(true,1410)&&prompt.ready(true,1500));
 cout<<"Passed local Aim and Execute bindings and prompt debounce tests"<<endl;
 assist::LockSession cycle;cycle.acquired();assert(!cycle.searching(true,100));
 assert(cycle.searching(true,430));assert(!cycle.searching(true,500));cycle.acquired();
 assert(!cycle.searching(true,600));assert(!cycle.searching(false,1100)&&!cycle.held);
 assert(!assist::Viewport{}.supported());
 cout<<"Passed continuous selection, release and viewport guard tests"<<endl;
 assist::HoldGate gate;assert(gate.allow(true));gate.lost(true);assert(!gate.allow(true));assert(!gate.allow(false));assert(gate.allow(true));
 assert(assist::cue(false,true)==0&&assist::cue(true,false)==3&&assist::cue(true,true)==4);
 {
 scan::Scanner seated;
 seated.startGuide(false,true,50);assert(seated.guiding&&!seated.autoWalk);
 seated.reset();assert(!seated.guiding);
 seated.startGuide(false,false,55);assert(seated.autoWalk);
 seated.startGuide(true,false,60);assert(!seated.autoWalk);
 assert(assist::seatMatches(1,1,2,2,3));
 assert(!assist::seatMatches(4,1,2,2,3));
 assert(!assist::seatMatches(1,1,4,2,3));
 assert(!assist::seatMatches(1,1,2,2,0));
 cout<<"Passed seated guidance and driver ownership tests"<<endl;
 }
 {
 auto projection=+[](P,assist::Vec v,Point* p){*p={v.x,v.y};return v.x>=0;};
 RECT box{0,0,800,600};Point p{};
 assert(assist::panPoint(projection,0,{400,300,0},{1200,300,0},box,p)&&p.x>785&&p.x<792);
 assert(assist::panPoint(projection,0,{400,300,0},{-500,-500,0},box,p)&&p.y>=8&&p.y<12);
 assert(!assist::panPoint(projection,0,{-5,300,0},{1000,300,0},box,p));
 assert(!assist::panPoint(projection,0,{400,300,0},{400,300,0},box,p));
 cout<<"Passed offscreen camera search tests"<<endl;
 }
 assert(Driving::pedals(0,0,false,0,1800,false)==1);
 assert(Driving::pedals(620,620,true,.9f,700,false)==4);
 assert(Driving::pedals(640,640,false,0,2000,false)==0);
 assert(Driving::pedals(550,550,true,0,580,true)==4);
 assert(Driving::arrived(420,true,1300)&&Driving::arrived(900,false,520));
 assert(!Driving::arrived(420,false,1300));
 {Driving d;d.automatic=d.enabled=true;d.stop();assert(!d.enabled&&!d.automatic);
 scan::Scanner empty;assert(!empty.driveGoal(42).available);}
 cout<<"Passed scanner driving, braking, arrival and cancellation tests"<<endl;
 assert(assist::priorityEligible(9760,10000,false,false,true));
 assert(!assist::priorityEligible(0,10000,false,false,true));
 assert(!assist::priorityEligible(9760,10000,false,true,true));
 assert(!assist::priorityEligible(9760,10000,false,false,false));
 assert(!assist::priorityEligible(9760,10000,true,false,true));
 assert(assist::priorityScore(true,1000)<assist::priorityScore(false,0));
 assert(assist::priorityScore(false,5000)<-2.f);
 cout<<"Passed occupied vehicle priority tests"<<endl;
 assert(assist::confirmed({100,1},{75,2},true,25));
 assert(!assist::confirmed({100,1},{75,2},false,25));
 assert(!assist::confirmed({100,1},{100,2},true,25));
 assert(!assist::confirmed({100,1},{75,1},true,25));
 assert(probe.play(3,-.6f,0)&&probe.play(4,.6f,0)&&probe.play(5,0,0));
 cout<<"Passed blocked, melee, attribution and assist sound tests"<<endl;
 P world[40]={},level[24]={},door[128]={},dc[10]={},rc[64]={},actors[]={(P)door},levels[]={(P)level};
 P fakeObjects[514]={},fakeChunk[3]={};objects=(P)fakeObjects;fakeObjects[0]=(P)fakeChunk;fakeObjects[512]=3;fakeChunk[1]=(P)door;
 world[33]=(P)levels;world[34]=1;level[20]=(P)actors;level[21]=1;
 dc[3]=9;door[2]=(P)dc;door[44]=(P)rc;door[1]=1ull<<32;float x=450;memcpy(rc+36,&x,4);
 scan::Scanner sc;wofstream silent;sc.collect((P)world,0,{0,0},silent);
 assert(sc.items.size()==1&&sc.items[0].d==450&&sc.items[0].label==L"Closed door");
 fakeChunk[1]=0;assert(!scan::valid(sc.items[0]));
 cout<<"Passed level scanner, distance and removed object tests"<<endl;
 scan::Doorway portal;assert(portal.init({-50,0},{50,0},{200,0}));
 assert(portal.target({200,0}).x==95&&portal.target({98,0}).x==-145&&!portal.passed({95,0})&&portal.passed({-110,0}));
 scan::LocalPath trial;trial.blocked.push_back({58,0});assert(trial.plan({0,0},{232,0}));
 assert(trial.path.front().y!=0&&trial.path.back().x==232);
 assert(scan::cleanSign(L"one<br>two")==L"one. two");
 cout<<"Passed doorway crossing, local rerouting and sign tests"<<endl;
 assert(scan::wrap(-1,scan::Count)==scan::Count-1&&scan::wrap(scan::Count,scan::Count)==0);
 assert(scan::direction({0,0},{100,0},0)==1&&scan::direction({0,0},{0,100},0)==2);
 assert(scan::direction({0,0},{100,0},90)==8&&scan::direction({0,0},{-100,-100},0)==12);
 assert(scan::elevation(30).empty()&&scan::elevation(320)==L". 3 metres above you"&&scan::elevation(-410)==L". 4 metres below you");
 assert(scan::arrival(true,true,L"objective").find(L"still active")!=wstring::npos);
 assert(scan::arrival(false,true,L"marker")==L"At map marker");
 assert(scan::arrival(false,false,L"door")==L"Reached door");
 cout<<"Passed elevation and marker versus mission tests"<<endl;
 assert(!questCaption(41).empty()&&questCaption(255).empty());
 cout<<"Passed category wrap, walking directions and quest tests"<<endl;
 assert(station::exitId({-527.993f,2119.48f})==2&&station::exitId({-665,2798})==1&&station::exitId({-521,1498})==3);
 assert(station::exitId({0,0})==0);
 scan::Scanner exitWalk;scan::Objective stationGoal{20,22,{-665,2798},166,true};
 assert(exitWalk.objective(stationGoal,true,20)==L"Walking to station exit");
 exitWalk.escapeUntil=1000;exitWalk.attempts=3;stationGoal.goal={-528,2119};
 exitWalk.objective(stationGoal,false,100);assert(exitWalk.mission&&!exitWalk.escapeUntil&&!exitWalk.attempts);
 stationGoal.available=false;exitWalk.objective(stationGoal,false,200);assert(!exitWalk.guiding);
 cout<<"Passed station exit recognition, switch and deactivation tests"<<endl;
 testMesh();cout<<"Passed detour, disconnected, height, stale link and direct route tests"<<endl;
 assert(bearing({0,0},{1000,0},0)==L"12 o'clock, 10 metres");
 assert(bearing({0,0},{0,500},0)==L"3 o'clock, 5 metres");
 assert(bearing({0,0},{1000,0},90)==L"9 o'clock, 10 metres");
 assert(bearing({0,0},{-500,0},0)==L"6 o'clock, 5 metres");
 assert(percent(45,90)==50&&percent(10,0)==-1);
 Movement mv;assert(!mv.blocked({0,0},true,10));assert(mv.blocked({0,0},true,900));assert(!mv.blocked({0,0},true,2000));assert(!mv.blocked({50,0},true,3000));
 cout<<"Passed marker, movement and health tests"<<endl;
 cout<<"Passed viewport, list change and slider tests"<<endl;
 cout<<"Passed focus, fallback, bounds, text, hidden menu\n";
}
#endif






