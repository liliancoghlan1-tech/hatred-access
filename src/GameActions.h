namespace actions {
int keyCode(const wstring& s){
 if(s.size()==1&&s[0]>=L'A'&&s[0]<=L'Z')return s[0];
 static const pair<const wchar_t*,int> keys[]={
 {L"Comma",VK_OEM_COMMA},{L"Period",VK_OEM_PERIOD},{L"RightMouseButton",VK_RBUTTON},
 {L"LeftMouseButton",VK_LBUTTON},{L"MiddleMouseButton",VK_MBUTTON},{L"ThumbMouseButton",VK_XBUTTON1},
 {L"ThumbMouseButton2",VK_XBUTTON2},{L"SpaceBar",VK_SPACE},{L"Semicolon",VK_OEM_1},
 {L"Slash",VK_OEM_2},{L"LeftBracket",VK_OEM_4},{L"RightBracket",VK_OEM_6},
 {L"LeftShift",VK_LSHIFT},{L"RightShift",VK_RSHIFT},{L"LeftControl",VK_LCONTROL},
 {L"RightControl",VK_RCONTROL},{L"LeftAlt",VK_LMENU},{L"RightAlt",VK_RMENU},
 {L"Up",VK_UP},{L"Down",VK_DOWN},{L"Left",VK_LEFT},{L"Right",VK_RIGHT},
 {L"One",'1'},{L"Two",'2'},{L"Three",'3'},{L"Four",'4'},{L"Five",'5'},
 {L"Six",'6'},{L"Seven",'7'},{L"Eight",'8'},{L"Nine",'9'},{L"Zero",'0'}};
 for(auto& k:keys)if(s==k.first)return k.second;
 return 0;
}
struct Mapping{
 int aim=0,execute=0;bool xTaken=false,cTaken=false,zTaken=false,uTaken=false;
 void add(const wstring& action,const wstring& key,bool modified){
 if(key.starts_with(L"Gamepad_"))return;
 int vk=keyCode(key);
 if(vk=='X')xTaken=true;if(vk=='C')cTaken=true;if(vk=='Z')zTaken=true;if(vk=='U')uTaken=true;
 if(action==L"Aim")aim=modified?0:vk;
 if(action==L"Execute")execute=modified?0:vk;
 }
};
inline atomic<int> aimVK{0};
inline Mapping saved;
inline void load(const wstring& dir){
 wifstream file(dir+L"..\\..\\Saved\\Config\\WindowsNoEditor\\Input.ini");
 wstring line;
 while(getline(file,line)){
 auto start=line.find(L"ActionName=\"");auto key=line.find(L"Key=");
 if(start==wstring::npos||key==wstring::npos)continue;
 start+=12;key+=4;
 saved.add(line.substr(start,line.find(L'"',start)-start),line.substr(key,line.find_first_of(L",)",key)-key),
 line.find(L"=True")!=wstring::npos);
 }
 aimVK=saved.aim;
}
Mapping current(P pc){
 P input=ptr(pc+1096),list=ptr(input+320);int count=get<int>(input+328);
 Mapping live;
 if(!list||count<1||count>512)return saved;
 bool a=false,e=false;
 for(int i=0;i<count;i++){
 auto row=list+40*i;
 auto action=fromNameIndex(get<int>(row)),key=fromNameIndex(get<int>(row+8));
 if(key.starts_with(L"Gamepad_"))continue;
 if(action==L"Aim")a=true;
 if(action==L"Execute")e=true;
 live.add(action,key,(get<unsigned>(row+32)&15)!=0);
 }
 if(!a)live.aim=saved.aim;
 if(!e)live.execute=saved.execute;
 return live;
}
bool aimHeld(){
 int key=aimVK.load();
 return pad::aim()||GetAsyncKeyState('L')<0||(key&&GetAsyncKeyState(key)<0);
}
struct PromptEdge{
 ULONGLONG since=0,away=0;bool sent=false;
 bool ready(bool visible,ULONGLONG now){
 if(!visible){since=0;if(!away)away=now;if(now-away>=350)sent=false;return false;}
 away=0;if(!since)since=now;
 if(sent||now-since<80)return false;
 sent=true;return true;
 }
};
struct AutoAction {
 Mapping binding;bool enabled=false;PromptEdge prompt;
 ULONGLONG refresh=0;P lastPC=0;
 void read(P pc,ULONGLONG now,wofstream& log){
 if(pc==lastPC&&now<refresh)return;
 auto mapped=current(pc);
 if(lastPC!=pc||binding.aim!=mapped.aim||binding.execute!=mapped.execute){
 log<<L"Input bindings Aim "<<mapped.aim<<L" Execute "<<mapped.execute<<endl;
 if(binding.execute!=mapped.execute)enabled=false;
 }
 binding=mapped;aimVK=binding.aim;lastPC=pc;refresh=now+750;
 }
 wstring toggle(){
 if(binding.xTaken)return L"X already bound";
 if(binding.execute<'0'||binding.execute==binding.aim)return L"Execute needs a separate keyboard binding";
 enabled=!enabled;prompt={};
 return enabled?L"Auto execute on":L"Auto execute off";
 }
 bool sendIfReady(P world,P pawn,P hud,ULONGLONG now){
 if(!enabled)return false;
 bool visible=!ptr(world+56)&&get<float>(pawn+1412)>0&&get<unsigned char>(hud+1820)==1&&
 get<float>(hud+1688)>.1f&&!ptr(pawn+3824)&&!get<unsigned char>(pawn+4879);
 if(!prompt.ready(visible,now))return false;
 HWND h=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(h,&pid);
 int vk=binding.execute;
 if(pid!=GetCurrentProcessId()||vk<'0'||GetAsyncKeyState(vk)<0||GetAsyncKeyState(VK_CONTROL)<0||GetAsyncKeyState(VK_MENU)<0)return false;
 LPARAM code=1|(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC)<<16);
 if(!PostMessageW(h,WM_KEYDOWN,vk,code))return false;
 return PostMessageW(h,WM_KEYUP,vk,code|0xc0000000)!=0;
 }
};
}
