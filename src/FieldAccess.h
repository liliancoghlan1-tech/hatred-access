namespace access {
struct Ref {P actor; int index; int type;};
inline SRWLOCK lock=SRWLOCK_INIT;
inline vector<Ref> pending;
inline P owner;
inline atomic<P> nearest{},pinned{};
inline atomic<int> scans{},sources{};
inline atomic<int> rounds{},boxRounds{},boxes{};
bool stocked(P box){
 if(!box||get<unsigned char>(box+1224)||!get<unsigned char>(box+1225)||
 (get<unsigned char>(box+128)&1)||get<unsigned char>(box+1096)||
 get<int>(box+1424)<=0||ptr(box+136)||ptr(ptr(box+352)+200))return false;
 for(int i=0;i<20;i++)if(get<int>(box+1332+i*4)>0)return true;
 return false;
}
int reserve(P pawn,int slot){return get<int>(pawn+1432+4*slot);}
bool room(P pawn,P box){
 for(int i=0;i<20;i++)if(get<int>(box+1332+4*i)>0&&reserve(pawn,i)<get<int>(pawn+2180+8*i))return true;
 return false;
}
int takeBox(P pawn,P box,bool(*pick)(P,P)){
 if(!stocked(box)||!room(pawn,box))return 0;
 int before[20];
 for(int i=0;i<20;i++)before[i]=reserve(pawn,i);
 if(!pick(box,pawn))return 0;
 int total=0;
 for(int i=0;i<20;i++){
 int after=reserve(pawn,i);
 if(after>before[i]&&before[i]>=0&&after<=100000)total+=after-before[i];
 }
 return total;
}
wstring ammoReport(P pawn){
 P active=ptr(pawn+2336);
 if(!isa(active,L"HatredWeapon"))return L"Ammo unavailable";
 int slot=get<unsigned char>(active+896);
 if(slot>=20)return L"Ammo unavailable";
 return to_wstring(get<int>(active+852))+L" loaded, "+to_wstring(reserve(pawn,slot))+L" in reserve";
}
bool loose(P a){
 return !ptr(a+136)&&!ptr(a+864)&&!ptr(a+872)&&!ptr(ptr(a+352)+200)&&ptr(a+888)&&get<int>(a+852)>0;
}
void gather(P world,P pawn){
 vector<Ref> batch;
 unordered_map<P,int> types;
 P levels=ptr(world+264);int count=get<int>(world+272);
 for(int i=0;levels&&i<count&&count<=1024;i++){
 P level=ptr(levels+8*i),actors=ptr(level+160);int n=get<int>(level+168);
 for(int j=0;actors&&j<n&&n<=250000;j++){
 P a=ptr(actors+8*j),cls=ptr(a+16);if(!cls||a==pawn)continue;
 auto& type=types[cls];
 if(!type)type=isa(a,L"HatredWeapon")?1:isa(a,L"HatredAICharacter")?2:isa(a,L"HatredPickupAmmoBox")?3:isa(a,L"HatredCover")?4:-1;
 if(type<0||!ptr(a+352)||(type==1&&!loose(a))||(type==3&&!stocked(a)))continue;
 batch.push_back({a,get<int>(a+12),type});
 }}
 AcquireSRWLockExclusive(&lock);pending.swap(batch);owner=pawn;ReleaseSRWLockExclusive(&lock);
}
void process(P pawn,P pc,float now){
 if(!TryAcquireSRWLockExclusive(&lock))return;
 vector<Ref> batch;if(owner==pawn)pending.swap(batch);
 bool ready=owner==pawn;owner=0;ReleaseSRWLockExclusive(&lock);
 if(!ready)return;
 remote::history.begin(pawn,remote::generation.load());
 vector<P> enemies,covers;
 P pin=pinned.load();bool eligible=false;int drops=0,stock=0;P best=0;float range=1e8f;Point here=point(ptr(pawn+352)+288);
 for(auto r:batch){
 P a=r.actor;
 if(r.index<=0||r.index>=get<int>(objects+4096)||at(objects,r.index)!=a||get<int>(a+12)!=r.index||!ptr(a+352))continue;
 if(r.type==4){if(shelter::requested&&isa(a,L"HatredCover"))covers.push_back(a);continue;}
 if(r.type==3){
 if(!isa(a,L"HatredPickupAmmoBox")||!stocked(a))continue;
 stock++;
 if(get<unsigned>(base+0x1403f0)!=0x245c8948||ptr(ptr(a)+0x568)!=base+0x1c3fc0)continue;
 int amount=takeBox(pawn,a,(bool(*)(P,P))(base+0x1403f0));
 if(amount){rounds.fetch_add(amount);boxRounds.fetch_add(amount);}
 }else if(r.type==1){
 if(!isa(a,L"HatredWeapon")||!loose(a))continue;
 drops++;int before=get<int>(a+852);
 if(((bool(*)(P,P))(base+0x152da0))(pawn,a)){
 int delta=before-get<int>(a+852);if(delta>0&&delta<=before)rounds.fetch_add(delta);
 }
 }else if(isa(a,L"HatredAICharacter")){
 if(!((bool(*)(P))(base+0x128a60))(a)){
 if(shelter::requested&&get<float>(a+1412)>0)enemies.push_back(a);
 continue;
 }
 if(remote::finish(a,r.index,pawn,pc,now))continue;
 if(a==pin)eligible=true;
 float d=distance(here,point(ptr(a+352)+288));
 if(d<range){range=d;best=a;}
 }
 }
 if(shelter::requested)shelter::resolve(pawn,enemies,covers);
 if(!eligible)pinned.compare_exchange_strong(pin,0);
 boxes=stock;sources=drops;scans++;nearest=best;
}
}
