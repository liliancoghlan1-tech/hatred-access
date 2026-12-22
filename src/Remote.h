namespace remote {
inline atomic<bool> enabled{false};
inline atomic<int> completed{0},restored{0},failed{0};
inline atomic<unsigned> generation{0};
struct History {
 P player=0;unsigned epoch=0;
 unordered_map<P,int> done;
 void begin(P me,unsigned g){
 if(player!=me||epoch!=g){player=me;epoch=g;done.clear();}
 }
 bool claim(P actor,int index){
 auto i=done.find(actor);
 if(i!=done.end()&&i->second==index)return false;
 done[actor]=index;return true;
 }
};
inline History history;
bool credited(P actor,P me,P pc,float now){
 P source=ptr(actor+1344);
 float age=now-get<float>(actor+1408);
 return source&&get<float>(actor+1384)>0&&age>=-.1f&&age<=8.f&&
 (source==me||source==pc||ptr(source+136)==me||ptr(source+328)==me||ptr(source+136)==pc);
}
bool validReward(float hp,float cap,float fraction){
 return hp>0&&hp<=cap&&cap<100000&&fraction>0&&fraction<=1;
}
struct Game {
 bool supported()const{
 return get<unsigned>(base+0xe4f7d0)==0x0fc98548&&get<unsigned>(base+0x146680)==0x91100ff3&&
 get<unsigned>(base+0x1f8700)==0x245c8948&&get<unsigned>(base+0x1f5cb0)==0x28ec8348;
 }
 bool resolve(P actor,int index,float hp,P pc,P pawn)const{
 P damageType=((P(*)())(base+0x1f5cb0))();
 if(!damageType)return false;
 ((void(*)(P,float,P,P,P))(base+0xe4f7d0))(actor,hp,pc,pawn,damageType);
 return at(objects,index)!=actor||get<float>(actor+1412)<=0;
 }
 void regen(P pawn,float fraction)const{((void(*)(P,float))(base+0x146680))(pawn,fraction);}
 void notify(P pawn,float delta)const{((void(*)(P,float,int))(base+0x1f8700))(pawn,delta,0);}
};
// Called on the game thread after the game's CanBeExecuted check.
template<class API=Game> bool finish(P actor,int index,P pawn,P pc,float now,API game={}){
 if(!enabled.load()||ptr(pawn+3824)||get<unsigned char>(pawn+4879)||
 get<unsigned char>(actor+3693)&16||!credited(actor,pawn,pc,now))return false;
 P instance=ptr(pawn+3816);
 if(!instance||get<unsigned char>(instance+368)>=5)return false;
 float before=get<float>(pawn+1412),cap=get<float>(pawn+2044);
 float fraction=get<float>(pawn+3880+4*get<unsigned char>(instance+368));
 if(!validReward(before,cap,fraction)||!history.claim(actor,index))return false;
 if(!game.supported()){
 failed++;enabled=false;return false;
 }
 float victimHP=get<float>(actor+1412);
 if(!isfinite(victimHP)||victimHP>100000)return false;
 // Set only the game's executed flag. Do not start a paired animation or relocate the player.
 auto& flags=*reinterpret_cast<volatile unsigned char*>(actor+3693);
 flags=flags|16;
 if(victimHP>0){
 if(!game.resolve(actor,index,victimHP,pc,pawn)){
 flags=flags&~16;failed++;return false;
 }
 }
 if(get<float>(pawn+1412)<=0)return true;
 game.regen(pawn,fraction);
 float delta=get<float>(pawn+1412)-before;
 if(delta>0){
 game.notify(pawn,delta);
 restored.fetch_add(int(round(delta)));
 }
 completed++;return true;
}
}
