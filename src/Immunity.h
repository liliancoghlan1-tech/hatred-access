namespace immunity {
inline atomic<bool> requested{false};
inline atomic<int> state{0},restores{0};
inline bool supported(P hero){
 for(P t=ptr(hero+16);t;t=ptr(t+48)){
 if(name(t)!=L"Actor")continue;
 P p=ptr(t+56);
 for(int i=0;p&&i<2048;i++,p=ptr(p+40)){
 if(name(p)==L"bCanBeDamaged")
 return kind(p)==L"BoolProperty"&&get<int>(p+76)==316&&get<unsigned char>(p+113)==0&&get<unsigned char>(p+114)==2;
 }
 return false;
 }
 return false;
}
struct Guard{
 P hero=0;int index=0;bool changed=false;float saved=0;
 void apply(P p,bool enable){
 auto& flags=*reinterpret_cast<volatile unsigned char*>(p+316);
 if(!enable){
 if(changed)flags=flags|2;
 changed=false;saved=0;return;
 }
 if(flags&2){flags=flags&~2;changed=true;}
 float hp=get<float>(p+1412),cap=get<float>(p+2044);
 if(hp>0&&hp<=cap&&cap<1e7f){
 if(hp<saved&&saved<=cap){*reinterpret_cast<volatile float*>(p+1412)=saved;restores++;}
 else saved=hp;
 }
 }
 void tick(P me){
 bool enable=requested.load();
 if(!enable&&!hero){state=0;return;}
 int id=get<int>(me+12);
 if(id<=0||id>=get<int>(objects+4096)||at(objects,id)!=me||!isa(me,L"HeroCharacterController"))return;
 if(me!=hero||id!=index){
 *this={};
 if(!enable){state=0;return;}
 if(!supported(me)){requested=false;state=-1;return;}
 hero=me;index=id;
 }
 apply(me,enable);
 if(!enable)*this={};
 state=enable?((get<unsigned char>(me+316)&2)?-1:1):0;
 }
};
inline Guard guard;
}
