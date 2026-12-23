#ifndef TEST
// Only observe initial navigation presses on the game's own UI thread while choosing a map.
static atomic<int> mapPress{0};
static LRESULT CALLBACK mapMessage(int code,WPARAM mode,LPARAM data){
 if(code==HC_ACTION&&mode==PM_REMOVE&&data){
 auto m=reinterpret_cast<MSG*>(data);
 if(m->message==WM_KEYDOWN&&!(m->lParam&(1LL<<30))&&m->hwnd==GetForegroundWindow()){
 switch(m->wParam){
 case VK_UP:case VK_DOWN:case VK_LEFT:case VK_RIGHT:case VK_RETURN:case VK_ESCAPE:
 mapPress.store(int(m->wParam));break;
 }
 }
 }
 return CallNextHookEx(nullptr,code,mode,data);
}
#endif
struct MapKeys{
 P screen=0;int row=0,held=0;
 static int next(int r,int key){return (r+(key==VK_DOWN?1:key==VK_UP?4:0))%5;}
 void click(P w,int item,bool right){
 HWND h=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(h,&pid);
 RECT r{};if(pid!=GetCurrentProcessId()||!GetClientRect(h,&r)||r.bottom<300||!displayed(w))return;
 double ratio=double(r.right)/r.bottom;
 if(ratio<1.75||ratio>1.8)return;
 const int x[]={right?634:34,right?970:878,right?967:878,890,85},y[]={281,377,424,530,530};
 POINT p={MulDiv(x[item],r.right,1024),MulDiv(y[item],r.bottom,576)};
 LPARAM xy=MAKELPARAM(p.x,p.y);
 if(!ClientToScreen(h,&p)||WindowFromPoint(p)!=h||!SetCursorPos(p.x,p.y))return;
 PostMessageW(h,WM_MOUSEMOVE,0,xy);Sleep(65);
 if(GetForegroundWindow()!=h||!displayed(w)||WindowFromPoint(p)!=h)return;
 PostMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,xy);Sleep(55);PostMessageW(h,WM_LBUTTONUP,0,xy);
 }
 wstring poll(P w,bool active,int controllerKey=0){
 bool enabled=active&&w&&kind(w)==L"Survival_MapSelection_C";
#ifndef TEST
 static HHOOK listener=nullptr;
 if(!enabled&&listener){UnhookWindowsHookEx(listener);listener=nullptr;mapPress=0;}
 if(enabled&&!listener){
 DWORD pid=0,tid=GetWindowThreadProcessId(GetForegroundWindow(),&pid);
 if(tid&&pid==GetCurrentProcessId()){mapPress=0;listener=SetWindowsHookExW(WH_GETMESSAGE,mapMessage,nullptr,tid);}
 }
#endif
 if(!enabled){screen=0;return {};}
 int key=0;for(int v:{VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_ESCAPE,VK_RETURN})if(GetAsyncKeyState(v)<0){key=v;break;}
 bool event=false;
#ifndef TEST
 if(listener){key=mapPress.exchange(0);event=key!=0;}
#endif
 if(controllerKey){key=controllerKey;event=true;}
 bool fresh=w!=screen;
 if(fresh){screen=w;row=0;held=key;}
 if(!fresh&&key&&(event||key!=held)){
 row=next(row,key);
 if(key==VK_ESCAPE)click(w,4,false);
 else if(key==VK_RETURN||(row<3&&(key==VK_LEFT||key==VK_RIGHT)))click(w,row,key!=VK_LEFT);
 }
 held=key;
 if(row==0)return L"Survival. Map, "+stringValue(field(w,L"LevelName",L"StrProperty"))+L". Up and down for options, left and right to change.";
 if(row==1)return L"Music type, "+stringValue(field(w,L"MusicTypeName",L"StrProperty"));
 if(row==2)return L"Safe executions only, "+stringValue(ptr(field(w,L"SafeExecutionsText",L"TextProperty")));
 return row==3?L"Start game":L"Back";
 }
};
