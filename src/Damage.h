namespace damage {
struct Sample {
 P pawn=0;ULONGLONG ms=0;float hp=0,vest=0,hitTime=0,amount=0;
 int type=0;bool radial=false,bullet=false;
};
enum Kind{Unknown,Bullets,Fire,Blast,Impact,Other,Count};
const wchar_t* labels[]={L"Unclassified damage",L"Bullet damage",L"Fire damage",L"Blast damage",L"Impact damage",L"Other damage"};
Kind classify(const Sample& s,const wstring& type){
 if(s.bullet)return Bullets;
 if(type.find(L"Fire")!=wstring::npos||type.find(L"Burn")!=wstring::npos||type.find(L"Flame")!=wstring::npos)return Fire;
 if(type.find(L"Explos")!=wstring::npos||type.find(L"Blast")!=wstring::npos)return Blast;
 if(type.find(L"Collision")!=wstring::npos||type.find(L"Impact")!=wstring::npos)return Impact;
 return type.empty()?Unknown:Other;
}
// One producer on the game thread. Resolve names and format logs on the reader thread.
struct Queue {
 Sample samples[128]{};atomic<unsigned> head{0},tail{0},missed{0};
 Sample prev{};
 void push(Sample s){
 if(s.pawn==prev.pawn&&s.hp==prev.hp&&s.vest==prev.vest&&s.hitTime==prev.hitTime)return;
 unsigned h=head.load();
 if(h-tail.load()>=128){missed++;return;}
 samples[h%128]=s;prev=s;head=h+1;
 }
 bool pop(Sample& s){
 unsigned t=tail.load();if(t==head.load())return false;
 s=samples[t%128];tail=t+1;return true;
 }
};
inline Queue events;
void sample(P me,ULONGLONG now){
 Sample s{me,now,get<float>(me+1412),get<float>(me+1428),get<float>(me+1408),get<float>(me+1384)};
 if(!isfinite(s.hp)||!isfinite(s.vest)||!isfinite(s.hitTime))return;
 if(s.hitTime!=events.prev.hitTime||s.pawn!=events.prev.pawn){
 P cls=ptr(me+1392);s.type=get<int>(cls+24);s.radial=(get<unsigned char>(me+1403)&1)!=0;
 for(int i=0;cls&&i<12;i++,cls=ptr(cls+48))if(name(cls)==L"HatredBulletDamageType"){s.bullet=true;break;}
 }
 events.push(s);
}
struct Loss {ULONGLONG ms;float points;Kind kind;};
struct Monitor {
 Sample prev{};vector<Loss> recent;ULONGLONG warnAfter=0;
 float sum(ULONGLONG now,unsigned interval)const{
 float result=0;
 for(auto& x:recent)if(now-x.ms<=interval)result+=x.points;
 return result;
 }
 wstring summary()const{
 float totals[Count]={};int distinct=0,top=0;
 for(auto& x:recent)totals[x.kind]+=x.points;
 for(int i=0;i<Count;i++){if(totals[i]>0)distinct++;if(totals[i]>totals[top])top=i;}
 if(!distinct)return L"";
 if(totals[Unknown]>0){
 if(distinct==1)return L"Unclassified damage";
 if(distinct==2)for(int i=1;i<Count;i++)if(totals[i]>0)return wstring(labels[i])+L". Some damage unclassified";
 }
 if(distinct>1)return L"Mixed damage";
 return labels[top];
 }
 wstring accept(Sample s,float maximum,wostream& log){
 if(prev.pawn!=s.pawn||s.ms<prev.ms||(prev.hp<=0&&s.hp>0)){
 recent.clear();warnAfter=0;prev=s;return {};
 }
 recent.erase(remove_if(recent.begin(),recent.end(),[&](auto& x){return s.ms-x.ms>6000;}),recent.end());
 bool fresh=s.hitTime!=prev.hitTime;
 float loss=prev.hp-s.hp,armour=prev.vest-s.vest;
 wstring type=fresh&&s.type?fromNameIndex(s.type):L"";
 Kind kind=fresh?classify(s,type):Unknown;
 // A larger observed loss can contain several events. Do not assign all of it to the last one.
 if(loss>0){
 float known=fresh&&s.amount>0?(std::min)(s.amount,loss):0;
 if(known>0)recent.push_back({s.ms,known,kind});
 if(loss-known>.01f)recent.push_back({s.ms,loss-known,Unknown});
 }
 log<<s.ms<<L" Damage sample health "<<prev.hp<<L" to "<<s.hp<<L" armour "<<prev.vest<<L" to "<<s.vest
 <<L" fresh "<<fresh<<L" timestamp "<<s.hitTime<<L" last amount "<<(fresh?s.amount:0)<<L" type "<<type
 <<L" radial "<<s.radial<<L" loss over 6 seconds "<<sum(s.ms,6000)<<endl;
 bool died=prev.hp>0&&s.hp<=0;prev=s;
 if(died){
 auto report=summary();log<<s.ms<<L" Damage recap "<<report<<L" samples "<<recent.size()<<endl;
 return report.empty()?L"":L"Last six seconds. "+report;
 }
 if(armour>0&&s.vest<=0)return L"Armour gone";
 if(loss>0&&maximum>0&&s.ms>=warnAfter&&sum(s.ms,1500)>=maximum*.2f){
 warnAfter=s.ms+4000;return L"Rapid health loss. "+summary();
 }
 return {};
 }
 wstring read(P pawn,wofstream& log){
 Sample s;wstring message;
 unsigned dropped=events.missed.exchange(0);if(dropped)log<<L"Damage queue missed "<<dropped<<endl;
 while(events.pop(s))if(s.pawn==pawn){
 auto m=accept(s,get<float>(pawn+2044),log);
 if(!m.empty())message=m;
 }
 return message;
 }
};
}
