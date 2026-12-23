wstring widgetText(P w,const wstring& id){
 P c=ptr(field(w,id,L"ObjectProperty"));
 if(c){auto s=label(c);if(!s.empty())return s;}
 P tree=ptr(w+384);int n=get<int>(tree+56);if(n<1||n>2048)return {};
 for(int j=0;j<n;j++){
 P child=ptr(ptr(tree+48)+8*j);
 if(child&&name(child)==id)return label(child);
 }
 return {};
}
wstring binding(P w,int i){
 auto action=widgetText(w,L"txt_ActionName2");
 auto key=widgetText(w,L"txt_KeyName");
 if(action.empty())action=widgetText(w,L"txt_DialogText");
 if(action.empty())action=stringValue(ptr(field(w,L"LocalizedActionName",L"TextProperty")));
 if(action.empty())action=L"Control "+to_wstring(i+1);
 return action+L", "+(key.empty()?L"key unavailable":key);
}
P bindingButton(P row){
 auto button=ptr(field(row,L"btn_binding",L"ObjectProperty"));
 if(kind(button)==L"Button")return button;
 auto tree=ptr(row+384);int n=get<int>(tree+56);
 if(n<0||n>2048)return 0;
 for(int i=0;i<n;i++){
 auto c=ptr(ptr(tree+48)+8*i);
 if(kind(c)==L"Button"&&name(c)==L"btn_binding")return c;
 }
 return 0;
}
P focusedRow(P menu){
 if(kind(menu)!=L"MainOptionsControls_Scaled_C"||!displayed(menu))return 0;
 int n=get<int>(menu+520),i=get<int>(menu+544);
 if(i<0||i>=n||n>128)return 0;
 auto w=ptr(ptr(menu+512)+8*i);return kind(w)==L"KeyBindingRow_C"?w:0;
}
#ifndef TEST
namespace rebinding {
atomic<P> target{0},parent{0};
atomic<int> result{0};
void CALLBACK click(HWND h,UINT,UINT_PTR timer,DWORD){
 KillTimer(h,timer);
 P row=target.exchange(0);
 if(!row||h!=GetForegroundWindow()||GetCurrentThreadId()!=get<DWORD>(base+0x24f9ebc)||focusedRow(parent.load())!=row){result=-1;return;}
 auto b=bindingButton(row);
 if(!b||get<unsigned>(base+0xb10c30)!=0x83485340){result=-2;return;}
 alignas(16) unsigned char reply[168]={};
 using Click=void*(*)(P,void*);
 ((Click)(base+0xb10c30))(b,reply);
 result=1;
}
wstring poll(P menu,bool active,ULONGLONG& scan,wofstream& log,bool controller=false){
 static P pressed=0,pending=0;static ULONGLONG due=0,timeout=0;
 int r=result.exchange(0);
 if(r){log<<L"Binding activation "<<r<<endl;scan=0;timeout=0;}
 if(!active||!menu){pressed=pending=0;target=0;return {};}
 if(kind(menu)==L"dlg_ChangeKeyBindings_C"){pressed=pending=0;return {};}
 auto row=focusedRow(menu);
 if(!row){pressed=pending=0;return {};}
 if(r<0)return L"Could not open the key dialog";
 auto now=GetTickCount64();
 if(timeout&&now>=timeout){timeout=0;target=0;return L"Key dialog did not respond";}
 if(controller||GetAsyncKeyState('U')<0||GetAsyncKeyState(VK_RETURN)<0){
 pressed=row;pending=0;
 }else if(pressed){pending=pressed;pressed=0;due=now+170;scan=0;}
 if(pending&&now>=due){
 auto request=pending;pending=0;
 if(request!=row)return {};
 log<<L"Binding request "<<binding(row,get<int>(menu+544))<<endl;
 parent=menu;target=row;
 HWND h=GetForegroundWindow();
 if(GetWindowThreadProcessId(h,nullptr)!=get<DWORD>(base+0x24f9ebc)||!SetTimer(h,0x48415442,16,click)){
 target=0;return L"Key dialog unavailable";}
 timeout=now+1500;
 }
 return {};
}
}
#endif
