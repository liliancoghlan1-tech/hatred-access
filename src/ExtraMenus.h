wstring survivalButton(const wstring& k,const wstring& id,int number){
 if(k==L"Survival_CharacterSelection_C"&&id==L"Button"&&number==1234)return L"Back";
 if(k!=L"Survival_MapSelection_C")return {};
 if(id==L"BTN_Char_Right")return L"Next map";
 if(id!=L"Button")return {};
 switch(number){
 case 643:return L"Previous map";
 case 938:return L"Previous music type";
 case 961:return L"Next music type";
 case 144:case 163:return L"Safe executions only";
 default:return {};
 }
}
wstring extraTitle(const wstring& k){
 if(k==L"Survival_CharacterSelection_C")return L"Survival. Character selection";
 if(k==L"Survival_MapSelection_C")return L"Survival. Choose map";
 if(k==L"Mod_MainMenu_Scaled_C")return L"User content";
 if(k==L"Mod_MapBrowser_Scaled_C")return L"Map packs";
 if(k==L"Mod_TC_Scaled_C")return L"Total conversion";
 if(k==L"Mod_MutatorsBrowser_Scaled_C")return L"Mutators";
 return {};
}
wstring extraSelection(P w){
 auto k=kind(w);auto title=extraTitle(k);
 if(title.empty())return {};
 if(k==L"Survival_MapSelection_C"&&field(w,L"LevelName",L"StrProperty"))return title; int n=get<int>(w+520),i=get<int>(w+544);
 P b=i>=0&&i<n&&n<=256?ptr(ptr(w+512)+8*i):0;
 if(k==L"Mod_MainMenu_Scaled_C"&&n==1&&name(b)==L"btn_Back")return L"User content. Total conversion and map packs unavailable. Back"; auto id=name(b),text=label(b);
 if(kind(b)==L"ModMapRow_C")text=widgetText(b,L"ButtonText");
 if(id==L"btn_Map")text=L"Map packs";
 if(id==L"btn_TC")text=L"Total conversion";
 if(id==L"btn_Back")text=L"Back";
 if(id==L"BTN_Start")text=L"Start game";
 if(id==L"BTN_Char_Left")text=L"Previous character";
 if(id==L"BTN_Char_Right")text=L"Next character";
 if(id==L"btn_ResetTC")text=L"Reset total conversion";
 if(id==L"btn_Apply"&&text.empty())text=L"Apply";
 if(text.empty()&&b)text=L"Option "+to_wstring(i+1)+L" of "+to_wstring(n);
 if(auto action=survivalButton(k,id,get<int>(b+28));!action.empty()){
 text=action;
 if(action.find(L"music")!=wstring::npos){
 auto value=stringValue(field(w,L"MusicTypeName",L"StrProperty"));
 if(!value.empty())text+=L", "+value;
 }
 if(action==L"Safe executions only"){
 auto value=stringValue(ptr(field(w,L"SafeExecutionsText",L"TextProperty")));
 if(!value.empty())text+=L", "+value;
 }
 }
 auto character=stringValue(ptr(field(w,L"CharacterName",L"TextProperty")));
 auto map=stringValue(field(w,L"LevelName",L"StrProperty"));
 if(!character.empty())title+=L". "+character;
 if(!map.empty())title+=L". "+map;
 return text.empty()?title:title+L". "+text;
}
