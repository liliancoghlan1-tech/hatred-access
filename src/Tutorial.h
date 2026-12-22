namespace tutorial {
int stage(P pc){
 P q=ptr(ptr(pc+976)+1744);
 int id=get<unsigned char>(q+96);
 return q&&!get<unsigned char>(q+124)&&(id==43||id==45)?id:0;
}
bool boardName(const wstring& s){
 return s==L"sm_en_arm_Target_01"||s==L"sm_en_arm_Target_01_02"||
 s==L"sm_en_arm_Target_01_03"||s==L"sm_en_arm_Target_01_04";
}
bool bound(P actor){
 int n=get<int>(actor+456);P list=ptr(actor+448);
 if(n<1||n>32||!list)return false;
 for(int i=0;i<n;i++){
 auto handler=fromNameIndex(get<int>(list+16*i+8));
 if(handler.find(L"BndEvt__sm_en_arm_Target_01")==0)return true;
 }
 return false;
}
bool board(P actor){
 if(!actor)return false;
 bool named=boardName(name(actor));if(!named&&kind(actor)!=L"StaticMeshActor")return false;
 P root=ptr(actor+352);
 if(!root||!isa(root,L"StaticMeshComponent"))return false;
 if(bound(actor))return true;
 if(!boardName(name(ptr(root+1344))))return false;
 int number=get<int>(actor+28);
 return !named||number==0||number==429||(number>=4&&number<=9);
}
bool active(P actor){
 P root=ptr(actor+352);
 unsigned af=get<unsigned>(actor+128),sf=get<unsigned>(root+232);
 return root&&!(af&1)&&(af&0x4000)&&(sf&32)&&!(sf&64);
}
Vec center(P actor){
 P bounds=ptr(actor+352)+244;
 Vec p={get<float>(bounds),get<float>(bounds+4),get<float>(bounds+8)};
 if(!sane({p.x,p.y})||!isfinite(p.z)||!(get<float>(bounds+24)>0))return position(actor);
 return p;
}
struct Range {
 int current=0,remaining=-1;
 P last=0;
 vector<pair<int,P>> boards;
 vector<P> finished;
 ULONGLONG refresh=0;
 void collect(P world){
 boards.clear();vector<pair<int,P>> linked;int levels=get<int>(world+272);P list=ptr(world+264);
 if(!list||levels<1||levels>256)return;
 for(int l=0;l<levels;l++){
 P level=ptr(list+8*l),actors=ptr(level+160);int n=get<int>(level+168);
 if(!actors||n<1||n>150000)continue;
 for(int j=0;j<n;j++){
 P o=ptr(actors+8*j);
 if(o&&board(o)){boards.emplace_back(get<int>(o+12),o);if(bound(o))linked.push_back(boards.back());}
 }}
 if(linked.size()>=size_t(current==43?3:4))boards.swap(linked);
 }
 bool progress(int left){
 bool changed=remaining>=0&&left>=0&&left<remaining;
 if(changed&&last)finished.push_back(last);
 if(left>remaining)finished.clear();
 remaining=left;return changed;
 }
 bool eligible(int index,P actor){
 return index>0&&index<get<int>(objects+4096)&&at(objects,index)==actor&&
 get<int>(actor+12)==index&&active(actor)&&find(finished.begin(),finished.end(),actor)==finished.end();
 }
};
}
