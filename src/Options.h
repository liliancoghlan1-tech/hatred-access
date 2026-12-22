bool displayed(P w){
 P controller=ptr(w+488);
 return ptr(w+480)&&controller&&get<int>(controller+8)>0;
}
P property(P w,const wstring& key,const wstring& type){
 P cls=ptr(w+16);int size=get<int>(cls+64);
 if(size<40||size>1048576)return 0;
 for(int depth=0;cls&&depth<12;depth++,cls=ptr(cls+48)){
 int limit=512;
 for(P f=ptr(cls+56);f&&limit--;f=ptr(f+40)){
 if(name(f)!=key||kind(f)!=type)continue;
 int off=get<int>(f+76),bytes=get<int>(f+52);
 if(off>=40&&bytes>0&&off<=size-bytes)return f;
 }}
 return 0;
}
P field(P w,const wstring& key,const wstring& type){
 auto f=property(w,key,type);return f?w+get<int>(f+76):0;
}
wstring stringValue(P s){
 int n=get<int>(s+8);P data=ptr(s);
 if(!data||n<2||n>160||get<int>(s+12)<n||get<wchar_t>(data+2*(n-1)))return {};
 wstring result;
 for(int i=0;i<n-1;i++){auto c=get<wchar_t>(data+2*i);if(c<32)return {};result+=c;}
 return result;
}
wstring itemValue(P a,int i,const wstring& type){
 if(i<0||i>=get<int>(a+8)||get<int>(a+8)>4096||!ptr(a))return {};
 if(type==L"StrProperty")return stringValue(ptr(a)+16*i);
 if(type==L"TextProperty")return stringValue(ptr(ptr(a)+40*i));
 return {};
}
wstring sliderValue(P slider){
 if(!slider)return {};
 float x=get<float>(slider+280);
 if(!(x>=0&&x<=1))return {};
 return to_wstring(int(x*100+0.5f))+L" percent";
}
wstring optionValue(P w){
 auto key=name(ptr(ptr(w+512)+8*get<int>(w+544)));
 if(key.find(L"btn_")!=0)return {};
 key.erase(0,4);
 if(key==L"Apply"||key==L"Back"||key==L"Advanced")return {};
 if(key==L"Executions")key=L"SafeExec";
 if(key==L"PostProcess")key=L"PPQ";
 if(key==L"ScreenPerc")key=L"SCREENPERC";
 if(key==L"FrameRateCap")key=L"FPSCAP";
 if(key==L"ChromaticAb")key=L"Chromatic";
 if(key==L"CrosshairType"||key==L"CrosshairColor")key=L"Crosshair";
 if(key==L"CrossScale")key=L"CROSSSCALE";
 P tree=ptr(w+384);int count=get<int>(tree+56);
 if(count<1||count>2048)return {};
 for(int j=0;j<count;j++){
 P c=ptr(ptr(tree+48)+8*j);if(!c)continue;
 auto type=kind(c),id=name(c);
 if(type==L"HatredSlider_C"&&(id==key+L"Slider"||id==L"HatredSlider"+key)){
 P slider=ptr(field(c,L"TheSlider",L"ObjectProperty"));
 if(kind(slider)==L"Slider")return sliderValue(slider);
 }
 if(type.find(L"HatredScrollListButton")!=0)continue;
 if(key==L"Crosshair"&&((name(ptr(ptr(w+512)+8*get<int>(w+544)))==L"btn_CrosshairColor")!=(type.find(L"Colors")!=wstring::npos)))continue;
 if(!id.ends_with(L"_"+key)&&id!=L"HatredScrollListButton"+key&&
 !(key==L"Language"&&type.ends_with(L"Languages_C"))&&
 !(key==L"Resolution"&&type.ends_with(L"Resolutions_C"))&&
 !(key==L"Fullscreen"&&type.ends_with(L"FullscreenWindowed_C")))continue;
 P index=field(c,L"ItemIndex",L"IntProperty");
 if(!index)continue;
 int i=get<int>(index);
 P f=property(c,L"ItemsArray",L"ArrayProperty");
 if(f){
 auto s=itemValue(c+get<int>(f+76),i,kind(ptr(f+112)));
 if(!s.empty())return s;
 }
 if(i>=0&&i<4096)return L"Choice "+to_wstring(i+1);
 }
 return {};
}
