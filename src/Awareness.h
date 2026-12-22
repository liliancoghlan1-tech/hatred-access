#include "Samples.h"
float angle(Point delta,float yaw){
 return atan2f(delta.y,delta.x)-yaw*.01745329252f;
}
float pan(Point delta,float yaw){
 if(!sane(delta)||!(fabs(yaw)<100000)||hypotf(delta.x,delta.y)<1)return 0;
 return sinf(angle(delta,yaw))*.92f;
}
wstring clockFace(Point delta,float yaw){
 if(!sane(delta)||!(fabs(yaw)<100000)||hypotf(delta.x,delta.y)<5)return L"Cursor direction unavailable";
 int h=((int)round(angle(delta,yaw)*6/3.14159265)%12+12)%12;
 return to_wstring(h?h:12)+L" o'clock";
}
struct Sound{
 IXAudio2* audio=nullptr;IXAudio2MasteringVoice* master=nullptr;
 IXAudio2SourceVoice* voices[5]={};bool tried=false;
 bool init(){
 if(tried)return voices[4]!=nullptr;tried=true;
 CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 if(FAILED(XAudio2Create(&audio))||FAILED(audio->CreateMasteringVoice(&master,2)))return false;
 WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,24000,48000,2,16,0};
 for(auto& v:voices)if(FAILED(audio->CreateSourceVoice(&v,&fmt)))return false;
 return true;
 }
 bool play(int clip,float side,float volume,float pitch=1.f){
 if(!init())return false;
 if(clip<0||clip>5)return false;
 auto v=voices[clip<2?0:clip==2?1:clip==5?3:2];v->Stop();v->FlushSourceBuffers();v->SetFrequencyRatio(pitch);
 float gains[]={volume*sqrtf(.5f-.5f*side),volume*sqrtf(.5f+.5f*side)};
 if(FAILED(v->SetOutputMatrix(master,1,2,gains)))return false;
 XAUDIO2_BUFFER buf={};buf.Flags=XAUDIO2_END_OF_STREAM;
 static const short* sounds[]={clip0,clip1,clip2,clip3,clip4,clip5};
 static const unsigned sizes[]={sizeof clip0,sizeof clip1,sizeof clip2,sizeof clip3,sizeof clip4,sizeof clip5};
 buf.pAudioData=(const BYTE*)sounds[clip];
 buf.AudioBytes=sizes[clip];
 return SUCCEEDED(v->SubmitSourceBuffer(&buf))&&SUCCEEDED(v->Start());
 }
};
struct Awareness{
 Sound sound;bool steps=true;float health=-1;ULONGLONG foot=0,hit=0,scan=0;
 int variant=0;bool loggedStep=false,loggedHit=false;
 unordered_map<P,Point> old;
 void clear(){old.clear();health=-1;scan=foot=hit=0;}
 void tick(P world,P pawn,Point pos,float yaw,ULONGLONG now,wofstream& log){
 float hp=get<float>(pawn+1412);
 if(health>=0&&hp<health&&now>=hit){
 Point p=point(pawn+1352),d={p.x-pos.x,p.y-pos.y};
 float side=distance(p,pos)<150?pan(d,yaw):0;
 bool ok=sound.play(2,side,.62f);hit=now+180;
 if(!loggedHit){log<<L"Damage audio "<<ok<<endl;loggedHit=true;}
 }
 health=hp;
 if(!steps||now<scan||hp<=0)return;
 scan=now+150;
 int count=get<int>(world+448);P list=ptr(world+440);
 if(count<1||count>4096||!list)return;
 unordered_map<P,Point> fresh;
 float best=1200;Point delta{};
 for(int i=0;i<count;i++){
 int id=get<int>(list+8*i);
 if(id<1||id>=get<int>(objects+4096))continue;
 P actor=at(objects,id);
 if(!actor||actor==pawn||get<int>(actor+12)!=id||!isa(actor,L"HatredBaseCharacter")||get<float>(actor+1412)<=0)continue;
 P root=ptr(actor+352);if(!root||fabs(get<float>(root+296)-get<float>(ptr(pawn+352)+296))>180)continue;
 Point p=point(root+288);float d=distance(pos,p);if(!sane(p)||d>1200)continue;
 fresh[actor]=p;auto last=old.find(actor);
 if(last==old.end()||d>=best)continue;
 float moved=distance(p,last->second);if(moved<7||moved>250)continue;
 best=d;delta={p.x-pos.x,p.y-pos.y};
 }
 old.swap(fresh);
 if(now>=foot&&best<1200){
 bool ok=sound.play(variant++%2,pan(delta,yaw),.55f-.00034f*best);foot=now+420;
 if(!loggedStep){log<<L"Movement audio "<<ok<<endl;loggedStep=true;}
 }
 }
};
